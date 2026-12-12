#include "angle_part.h"
#include "complex-math.h"
#include "doppler_power_pool.h"
#include "hls_stream.h"
#include <cstdint>

/* Drain every packet the Doppler stage produces until the rank=0xFFFF
 * end-of-frame marker.  The real angle stage (thresh + anglefft) is not wired
 * into kernel() yet, so this keeps the 64-bit stream legal. */
void dummy(hls::stream<ap_uint<64>> &mask_stream) {
  for (;;) {
    const ap_uint<64> header = mask_stream.read();
    if (header.range(15, 0) == 0xFFFF)
      break;

    for (int i = 1; i < kDopplerPacketWords; i++) {
#pragma HLS PIPELINE II = 1
      mask_stream.read();
    }
  }
}

/* ==========================================================================
 * angle_part.cpp -- boilerplate only.
 *
 * Architecture encoded by angle_part.h:
 *
 *   doppler stage
 *        |  64-bit packed DopplerMaskPacket beats (header + 128 payload)
 *        v
 *   thresh()  -- DATAFLOW ------------------------------------------------
 *        |            |                                      ^
 *        | thr_tx_00/01 (16x256 |x|^2 patch, even/odd)       | thr_rx_00/01
 *        v            v                                      | (mask words)
 *      +------------------ AIE threshold tile --------------------------+
 *        |                                                   ^
 *        | ThreshRxMsg (tx -> rx, small control struct)      |
 *   thresh_tx -------------------------------------------> thresh_rx
 *                                                            |
 *                                                            | ToAngleFFTMsg
 *                                                            | (array, routed)
 *                                                            v
 *   anglefft() -- DATAFLOW ----------------------------------------------
 *        |  ToAngleFFTMsg                                     ^
 *        |  fft_tx_00/01 (128-seq vectors, even/odd)          | fft_rx_00/01
 *        v                                                   |
 *      +------------------ AIE 128-pt angle FFT -------------+
 *        |
 *        | AngleFFTRxMsg (tx -> rx, small control struct)
 *   anglefft_tx -----------------------------------------> anglefft_rx
 *        |                                                   |
 *        +------------------ mm (angle cube) ----------------+
 *
 * The tx and rx halves are separate DATAFLOW processes.  They share NO C++
 * scope, so everything rx needs from tx travels through the tiny *_RxMsg
 * structs, never through a shared buffer.  Keeping that rule is what makes the
 * split concurrency-safe (and legal for HLS DATAFLOW).
 *
 * The leaf bodies below are intentionally empty skeletons.  Each one lists the
 * phases it is meant to own so the intended code can be dropped in without
 * moving data across the process boundary.
 * ========================================================================== */

/* --------------------------------------------------------------------------
 * Threshold stage
 * ------------------------------------------------------------------------ */

/* DATAFLOW wrapper: runs thresh_tx and thresh_rx concurrently. */
void thresh(hls::stream<ap_uint<64>> &dop_mask_stream,
            hls::stream<ap_uint<32>> &thr_tx_00,
            hls::stream<ap_uint<32>> &thr_tx_01,
            hls::stream<ap_uint<32>> &thr_rx_00,
            hls::stream<ap_uint<32>> &thr_rx_01,
            hls::stream<ToAngleFFTMsg> *msg_to_anglefft,
            uint8_t num_angle_ffts) {
#pragma HLS DATAFLOW

  /* tx -> rx control channel.  Lives only inside this region. */
  hls::stream<ThreshRxMsg> msg;
#pragma HLS STREAM variable = msg depth = 8

  thresh_tx(dop_mask_stream, thr_tx_00, thr_tx_01, msg);
  thresh_rx(thr_rx_00, thr_rx_01, msg, msg_to_anglefft, num_angle_ffts);
}

/* Produce one 16 x 256 patch for the AIE threshold tile.
 *
 * Expected phases:
 *   1. Read the packed 64-bit DopplerMaskPacket beats (header + 128 payload
 *      beats, two |x|^2 cells per beat).
 *   2. Fold the packets into the sparse per-range-bin pool
 *      (doppler_power_pool.h).
 *   3. Choose the 16 range rows that make up the next patch.
 *   4. Stream 4096 |x|^2 cells: linear cell c -> thr_tx_00 when c is even,
 *      thr_tx_01 when odd (threshold_kernel_2d interleaves them back).
 *   5. Publish a ThreshRxMsg so thresh_rx knows the absolute base row and any
 *      per-patch flags it needs to rebuild absolute coordinates.
 */
void thresh_tx(hls::stream<ap_uint<64>> &dop_mask_stream,
               hls::stream<ap_uint<32>> &thr_tx_00,
               hls::stream<ap_uint<32>> &thr_tx_01,
               hls::stream<ThreshRxMsg> &msg_tx) {
  // One sparse Doppler power pool for the whole frame.  Static so it lives in
  // its own memory instead of the stack and is built exactly once.
  static FreeList pool;
  FreeList_initialize(&pool);

  bool stop = false;

  for (;;) {
    // Header beat: rank | mask<<16 | seq<<32 | index<<48.
    const ap_uint<64> header = dop_mask_stream.read();
    const ap_uint<16> rank = header.range(15, 0);
    if (rank == 0xFFFF)
      break; // end-of-frame marker, no payload follows

    DopplerMaskPacket dmask;
    dmask.rank  = rank;
    dmask.mask  = header.range(31, 16);
    dmask.seq   = header.range(47, 32);
    dmask.index = header.range(63, 48);

    // 128 payload beats, two 32-bit powers per beat.  The 256th (final) element
    // of the row lands on the last beat.
    for (int i = 0; i < DOPPLER_LEN / 2; i++) {
#pragma HLS PIPELINE II = 1
      const ap_uint<64> beat = dop_mask_stream.read();
      dmask.data[2 * i]     = (uint32_t)beat.range(31, 0);
      dmask.data[2 * i + 1] = (uint32_t)beat.range(63, 32);
    }

    // Fold the Doppler mask/powers into the pool using the library function.
    // thresh_index is set to the ready 16-bin block base, or IDX_NIL.
    uint16_t thresh_index;
    switch (FreeList_manage(&pool, &dmask, &thresh_index)) {
    case FL_OK:
      break; // accepted: hand it off below
    case FL_BAD_INPUT:         // bad index
    case FL_THIS_SEQ_COMPLETE: // nothing left for this packet
      continue;                // drop this packet and keep going
    case FL_END_DATA:          // stream finished
    case FL_ERR_SEQ:           // pool sequence broken
    case FL_ALREADY_ALLOCATED: // inconsistent allocation
    case FL_MASK_UPDATE_OUT_OF_ORDER: // mask arrived out of order
    default:                   // anything else is unrecoverable
      stop = true;
      break;
    }
    if (stop)
      break; // stop the whole stage

    // Only a complete 16-range-bin block is worth thresholding.  When this
    // packet was the last sequence of a block, FreeList_manage() hands us the
    // block base; otherwise thresh_index is IDX_NIL and we send nothing.
    //
    // The threshold tile takes the whole 16x256 patch at once: 4096 pooled
    // powers, linear cell c = row*256 + i.  Even cells go on 00, odd cells on
    // 01 (256 is even, so this is just i & 1), matching the even/odd
    // interleave threshold_kernel_2d reverses.
    if (!index_is_nil(thresh_index)) {
      // Tell thresh_rx which patch is in flight before the data lands, so it
      // can start draining the AIE outputs immediately.
      ThreshRxMsg msg;
      msg.index = thresh_index;
      msg_tx.write(msg);

      for (int r = 0; r < 16; r++) {
        const uint16_t slot = pool.heads[(uint32_t)thresh_index + (uint32_t)r];

        for (int i = 0; i < DOPPLER_LEN; i++) {
#pragma HLS PIPELINE II = 1
          const ap_uint<32> v = index_is_nil(slot)
                                    ? (ap_uint<32>)0
                                    : (ap_uint<32>)pool.pool.powers[slot][i];
          if (i & 1)
            thr_tx_01.write(v);
          else
            thr_tx_00.write(v);
        }
      }
    }
  }

  // No more patches: let thresh_rx finish so the DATAFLOW region can retire.
  ThreshRxMsg done;
  done.index = IDX_NIL;
  msg_tx.write(done);
}

/* Consume the detector mask and emit angle-FFT work items.
 *
 * Expected phases:
 *   1. Read ThreshRxMsg for the patch that produced the mask.
 *   2. Read kMaskWords from thr_rx_00, drain the matching words from thr_rx_01.
 *   3. For every set bit, decode (range, Doppler) and emit
 *          ToAngleFFTMsg{posr = base + row, posd = doppler, fb = neighbour flags},
 *      where fb[0] says the previous range row exists and fb[1] says the next
 *      range row exists (both used by the angle-FFT stage for interpolation).
 *   4. Route each message to one of the num_angle_ffts elements, cycling
 *      through the array as processing continues.
 */
void thresh_rx(hls::stream<ap_uint<32>> &thr_rx_00,
               hls::stream<ap_uint<32>> &thr_rx_01,
               hls::stream<ThreshRxMsg> &msg_rx,
               hls::stream<ToAngleFFTMsg> *msg_to_anglefft,
               uint8_t num_angle_ffts) {
  // 16 rows x 256 Doppler cells = 4096 cells; the tile returns one 32-bit
  // mask word per 32 cells.
  constexpr int kMaskWords = (16 * DOPPLER_LEN) / 32; // 128
  static uint canglefft = 0;

  for (;;) {
    // Nothing to pull until thresh_tx says a patch is in flight.
    const ThreshRxMsg th_msg = msg_rx.read();
    if (index_is_nil(th_msg.index))
      break; // end sentinel: no more patches, let DATAFLOW retire

    // Now drain the threshold tile: one mask word on 00 per 32 cells and the
    // matching (unused) word on 01.  Reading both keeps neither AIE output
    // stream stalled.
    for (int i = 0; i < kMaskWords; i++) {
#pragma HLS PIPELINE II = 1
      const ap_uint<32> mask_word = thr_rx_00.read();
      const ap_uint<32> zero_word = thr_rx_01.read();

      int rbase = (i / (DOPPLER_LEN / 32));
      int dbase = (i % (DOPPLER_LEN / 32)) * 32;      
      
      for (int j = 0; j < 32; j++) {
#pragma HLS UNROLL
        if (mask_word.get_bit(j)) {
          hls::stream<ToAngleFFTMsg> *currentstream =
	    msg_to_anglefft + canglefft;
	  canglefft++;
	  if (canglefft >= num_angle_ffts) canglefft = 0;
          
          ToAngleFFTMsg msg;
	  // the place to put it
          msg.posr = rbase + th_msg.index;

          msg.posd = dbase + j;
          
          // Range-neighbour availability, same fb convention as ToAngleFFTMsg:
          //   bit 0 = previous row (rbase > 0) exists
          //   bit 1 = next row (rbase < 15) exists
          msg.fb[1] = (rbase == 15) ? 0 : 1;
          msg.fb[0] = (rbase == 0) ? 0 : 1;
          // send the message in round robin way
	  currentstream->write(msg);
	}
      }
    }
  }
}

/* --------------------------------------------------------------------------
 * Angle FFT stage
 * ------------------------------------------------------------------------ */

/* DATAFLOW wrapper: runs anglefft_tx and anglefft_rx concurrently. */
void anglefft(ap_uint<32> *mm,
              hls::stream<ap_uint<32>> &fft_tx_00,
              hls::stream<ap_uint<32>> &fft_tx_01,
              hls::stream<ap_uint<32>> &fft_rx_00,
              hls::stream<ap_uint<32>> &fft_rx_01,
              hls::stream<ToAngleFFTMsg> &msg_from_thresh) {
#pragma HLS DATAFLOW

  /* tx -> rx control channel.  Lives only inside this region. */
  hls::stream<AngleFFTRxMsg> msg;
#pragma HLS STREAM variable = msg depth = 8

  anglefft_tx(mm, fft_tx_00, fft_tx_01, msg, msg_from_thresh);
  anglefft_rx(mm, fft_rx_00, fft_rx_01, msg);
}

/* Stream one (range, Doppler) cell's 128 sequence samples to the 128-point
 * FFT, two sequences per iteration (never a 16-word burst: angle traffic is
 * sparse).  Even sequence -> 00, odd -> 01. */
static void angle_stream_cell(ap_uint<32> *mm, ap_uint<16> posr,
                              ap_uint<16> posd,
                              hls::stream<ap_uint<32>> &tx0,
                              hls::stream<ap_uint<32>> &tx1) {
  for (int s = 0; s < kSeqs; s += 2) {
#pragma HLS PIPELINE II = 1
    tx0.write(*doppler_bin_ptr(mm, (ap_uint<16>)s, posd, posr));
    tx1.write(*doppler_bin_ptr(mm, (ap_uint<16>)(s + 1), posd, posr));
  }
}

/* Feed the 128-point angle FFT for each detection handed over by thresh.
 *
 * The samples live in the Doppler cube (where aie_consume_doppler() wrote the
 * kept bins): for a detection at (posr, posd) the 128 sequence values are
 *   doppler_bin_ptr(mm, seq, posd, posr),  seq = 0 .. 127.
 *
 * The detection's own cell is always sent first.  Then, for the rx-side
 * parabolic interpolation, the range neighbours are sent when fb says they
 * exist: fb[0] = previous row, fb[1] = next row (fb = 11 sends both, 01 sends
 * only the previous, 10 only the next, 00 none).
 */
void anglefft_tx(ap_uint<32> *mm,
                 hls::stream<ap_uint<32>> &fft_tx_00,
                 hls::stream<ap_uint<32>> &fft_tx_01,
                 hls::stream<AngleFFTRxMsg> &msg_tx,
                 hls::stream<ToAngleFFTMsg> &msg_from_thresh) {
  for (;;) {
    const ToAngleFFTMsg hit = msg_from_thresh.read();

    // Label the results rx is about to receive: peak first, then the
    // neighbours enabled by fb.
    AngleFFTRxMsg label;
    label.posr = hit.posr;
    label.posd = hit.posd;
    label.fb   = hit.fb;
    msg_tx.write(label);

    angle_stream_cell(mm, hit.posr, hit.posd, fft_tx_00, fft_tx_01);

    if (hit.fb[0])
      angle_stream_cell(mm, (ap_uint<16>)(hit.posr - 1), hit.posd, fft_tx_00,
                        fft_tx_01);

    if (hit.fb[1])
      angle_stream_cell(mm, (ap_uint<16>)(hit.posr + 1), hit.posd, fft_tx_00,
                        fft_tx_01);
  }
}

/* Read one 128-point angle FFT frame: even bins on 00, odd bins on 01. */
static void angle_read_frame(hls::stream<ap_uint<32>> &rx0,
                             hls::stream<ap_uint<32>> &rx1,
                             int32_t mag[128]) {
  for (int i = 0; i < 128; i += 2) {
#pragma HLS PIPELINE II = 1
    const cint16 e = bits_to_cint16(rx0.read());
    const cint16 o = bits_to_cint16(rx1.read());

    const int64_t pe = (int64_t)e.real * e.real + (int64_t)e.imag * e.imag;
    const int64_t po = (int64_t)o.real * o.real + (int64_t)o.imag * o.imag;

    mag[i]     = (pe > (int64_t)INT32_MAX) ? INT32_MAX : (int32_t)pe;
    mag[i + 1] = (po > (int64_t)INT32_MAX) ? INT32_MAX : (int32_t)po;
  }
}

/* Histogram / median / 6.9 dB threshold on 128 magnitudes, using the same
 * fixed-point recipe as the Doppler stage (mean, Q24 bin scale, 64-bin
 * histogram, median bin, integer threshold multiply). */
static int32_t angle_threshold(const int32_t mag[128]) {
  int64_t sum = 0;
  for (int i = 0; i < 128; i++) {
#pragma HLS PIPELINE II = 1
    sum += mag[i];
  }

  const int32_t mean = (int32_t)(sum >> 7); // /128
  const uint32_t mean_u = (mean > 0) ? (uint32_t)mean : 1u;

  // scale_q24 = (16 << 24) / mean, restoring division (same as Doppler).
  uint32_t scale_q24 = 0;
  uint32_t div_rem = 0;
  for (int i = 0; i < 29; i++) {
#pragma HLS PIPELINE II = 2
    div_rem = (div_rem << 1) | ((i == 0) ? 1u : 0u);
    scale_q24 <<= 1;
    if (div_rem >= mean_u) {
      div_rem -= mean_u;
      scale_q24 |= 1u;
    }
  }

  uint32_t histogram[64];
  for (int i = 0; i < 64; i++)
    histogram[i] = 0;

  for (int i = 0; i < 128; i++) {
#pragma HLS PIPELINE II = 2
    const uint64_t bin64 = ((uint64_t)(uint32_t)mag[i] * scale_q24) >> 24;
    const uint32_t bin = (bin64 > 63u) ? 63u : (uint32_t)bin64;
    histogram[bin] += 1;
  }

  int sumh = 0;
  int median_bin = 0;
  for (int i = 0; i < 64; i++) {
    sumh += (int)histogram[i];
    if (sumh > 64) { // 128 / 2
      median_bin = i;
      break;
    }
  }

  const uint32_t thr_q12 = 884u; // round(6.9072 / 32 * 4096)
  const uint32_t a = (uint32_t)(median_bin * 2 + 1);
  const uint64_t thr64 = ((uint64_t)a * mean_u * thr_q12) >> 12;
  return (thr64 > (uint64_t)INT32_MAX) ? INT32_MAX : (int32_t)thr64;
}

/* Parabola vertex offset through (-1,yl), (0,y0), (1,yr), clamped to +-0.5. */
static float parab_delta(float yl, float y0, float yr) {
  const float den = yl - 2.0f * y0 + yr;
  if (den == 0.0f)
    return 0.0f;
  float d = 0.5f * (yl - yr) / den;
  if (d > 0.5f)
    d = 0.5f;
  if (d < -0.5f)
    d = -0.5f;
  return d;
}

/* Collect the 128-point angle FFT result, threshold it like the Doppler
 * stage, pick the target bins, and store one interpolated tuple per target.
 *
 * anglefft_tx sends the centre frame first, then the previous row if fb[0]
 * and the next row if fb[1].  The centre frame is thresholded; the neighbours
 * are only used for the range parabola.  Each detection is appended to DRAM
 * as an AngleDetection (4 words): word 0 of kAngleBase holds the count. */
void anglefft_rx(ap_uint<32> *mm,
                 hls::stream<ap_uint<32>> &fft_rx_00,
                 hls::stream<ap_uint<32>> &fft_rx_01,
                 hls::stream<AngleFFTRxMsg> &msg_rx) {
  static_assert(sizeof(AngleDetection) == 16,
                "AngleDetection must be four 32-bit words");

  unsigned int out_word = 1; // word 0 reserved for the running count
  unsigned int det_count = 0;
  mm[kAngleBase] = (ap_uint<32>)0u;

  for (;;) {
    const AngleFFTRxMsg lab = msg_rx.read();

    int32_t magc[128];
    angle_read_frame(fft_rx_00, fft_rx_01, magc);

    int32_t magp[128];
    int32_t magn[128];
    if (lab.fb[0])
      angle_read_frame(fft_rx_00, fft_rx_01, magp);
    if (lab.fb[1])
      angle_read_frame(fft_rx_00, fft_rx_01, magn);

    const int32_t thr = angle_threshold(magc);

    for (int k = 1; k < 127; k++) {
      if (magc[k] <= thr)
        continue;
      // Keep one bin per target: the local maximum.
      if (magc[k] <= magc[k - 1] || magc[k] < magc[k + 1])
        continue;

      const float yl = (float)magc[k - 1];
      const float y0 = (float)magc[k];
      const float yr = (float)magc[k + 1];

      // Angle: parabola across the three FFT bins.
      const float da = parab_delta(yl, y0, yr);

      // Range: parabola across the previous/centre/next range rows, only
      // when both neighbours were actually sent.
      float dr = 0.0f;
      if (lab.fb[0] && lab.fb[1])
        dr = parab_delta((float)magp[k], y0, (float)magn[k]);

      AngleDetection det;
      det.range = (float)lab.posr + dr;
      det.doppler = (uint16_t)lab.posd;
      det.pad = 0;
      det.angle = (float)k + da;
      det.amplitude = y0 - 0.25f * (yl - yr) * da; // parabola vertex value

      const ap_uint<32> *w = reinterpret_cast<const ap_uint<32> *>(&det);
      for (int j = 0; j < 4; j++) {
#pragma HLS UNROLL
        mm[kAngleBase + out_word + (unsigned int)j] = w[j];
      }
      out_word += 4;
      det_count++;
    }

    // Count is refreshed after every label so the PS can poll it.
    mm[kAngleBase] = (ap_uint<32>)det_count;
  }
}
