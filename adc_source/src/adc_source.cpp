#include "adc_source.h"

// Range-only bring-up producer for kernel_1.in_adc0.
//
// The VEK280 platform has no AXI-Stream source (no DMA in the shell), so
// cfgen refuses to link a dangling `in_adc0`.  This kernel is the producer: it
// reads the ADC frame the host staged in its DDR buffer and replays it as the
// same 64-bit beats the HLS testbench pushed, including the per-chirp TLAST.
//
// The m_axi port is 64 bits wide so one DDR read supplies exactly one stream
// beat.  The inner loop therefore sustains II=1 (1 beat/cycle), which is what
// adc_forward() consumes downstream.
void adc_source(ap_uint<64> *mm, hls::stream<pkt_adc> &out_adc,
                unsigned int num_chirps) {
#pragma HLS INTERFACE m_axi port = mm offset = slave bundle = gmem depth =    \
    262144
#pragma HLS INTERFACE s_axilite port = mm bundle = control
#pragma HLS INTERFACE axis port = out_adc
#pragma HLS INTERFACE s_axilite port = num_chirps bundle = control
#pragma HLS INTERFACE s_axilite port = return bundle = control

  for (unsigned int c = 0; c < num_chirps; c++) {
#pragma HLS LOOP_TRIPCOUNT min = 256 max = 256
    // Each chirp starts on a 1024-beat (8 KiB) boundary, so the inner loop is
    // a long linear read that the m_axi master can burst.
    const ap_uint<64> *chirp = mm + (unsigned int)c * kAdcBeatsPerChirp;

    for (int b = 0; b < kAdcBeatsPerChirp; b++) {
#pragma HLS PIPELINE II = 1
#pragma HLS LOOP_TRIPCOUNT min = 1024 max = 1024
      pkt_adc p;
      p.data = chirp[b];
      // Mark the end of the chirp, matching the testbench's push_adc().
      p.last = (b == kAdcBeatsPerChirp - 1) ? 1 : 0;
      out_adc.write(p);
    }
  }
}
