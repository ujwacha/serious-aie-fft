#include <adf.h>
#include <aie_api/aie.hpp>

#include "adf/window/types.h"
#include "adf/x86sim/streamApi.h"
#include "threshold_kernel_2d.h"

namespace {

constexpr int kBins = threshold_kernel_2d::kHistBins; // 64

// Convert the n averaged powers into bin indices 0..63, same idea as the 1D
// kernel's build_bidx(): one scale for the whole array, applied 16 values at a
// time, written out as an int8 array.  The mapping is
//     (value - lo) / (hi - lo) * kBins
// which splits into
//     value * (kBins / (hi - lo))  -  lo * (kBins / (hi - lo))
// so we precompute the reciprocal once and only do a vector multiply plus a
// constant subtract per group.  `s` guard bits make the reciprocal exact
// enough; the multiply goes to a 64-bit accumulator and the shift extracts the
// integer bin.  Pure integer, no per-value divide.  n must be a multiple of 16.
__aie_inline void build_bidx(const int32 *vals, int64 lo, int64 hi,
                             int8 *bidx, int n) {
  int64 range = hi - lo;
  if (range <= 0) {
    lo = 0;
    range = 1;
  }

  unsigned s = 1;
  while (s < 40 && ((int64)1 << s) < range)
    ++s;
  s += 8;

  const int32 scale = (int32)(((int64)kBins << s) / range); // kBins / range, Qs
  const int32 bias = (int32)((lo * (int64)scale) >> s);     // lo * kBins/range

  for (int i = 0; i < n; i += 16) {
    const auto v = aie::load_v<16>(&vals[i]);

    // value * (1/range) - lo/range, all in the same fixed-point scale.
    auto idx = aie::mul(v, scale).to_vector<int32>(s);
    idx = aie::sub(idx, bias);
    idx = aie::min(aie::max(idx, (int32)0), (int32)(kBins - 1));

    // int32 -> int16 -> int8; each step is the default "previous type".
    const auto idx16 = aie::pack(idx);
    aie::store_v(&bidx[i], aie::pack(idx16));
  }
}

// Build the bin-index array for this span, then walk it from 0 to n and bump
// the matching bucket.  That is the whole histogram: no count_bin rescans.
__aie_inline int64 hist_fill(const int32 *vals, int64 lo, int64 hi,
                             int8 *bidx, int n) {
  int64 range = hi - lo;
  if (range <= 0) {
    lo = 0;
    range = 1;
  }

  build_bidx(vals, lo, hi, bidx, n);

  uint16 hist[kBins];
  for (int i = 0; i < kBins; ++i)
    hist[i] = 0;

  for (int i = 0; i < n; ++i)
    ++hist[(int)bidx[i]];

  // median sample; n is even here, so n/2 is the 50% point.
  const int target = (n > 0) ? (n / 2) : 1;

  int cum = 0;
  int bin = 0;
  for (bin = 0; bin < kBins; ++bin) {
    cum += static_cast<int>(hist[bin]);
    if (cum >= target)
      break;
  }
  if (bin >= kBins)
    bin = kBins - 1;

  // Mid-point of the winning bin, mapped back to the [lo, hi] value range.
  return lo + ((int64)bin * range + range / 2) / kBins;
}

} // namespace

threshold_kernel_2d::threshold_kernel_2d(int32 _thr_mult_q20)
    : thr_mult_q20(_thr_mult_q20) {
  aie::set_saturation(aie::saturation_mode::saturate);
}

void threshold_kernel_2d::run(input_stream<int32> *in0,
			    input_stream<int32>* in1,
                            output_stream<cint16>* data0,
                            output_stream<cint16>* data1) {
  // n counts cells across both streams: kMaxFrame/2 int32 power cells per
  // stream.  One group reads 8 from each stream (16 total) and interleaves
  // them in order; that group becomes one average.
  const int n = kMaxFrame;
  const int groups = kAveCount; // 256 averages of 16 cells

  // ---- pass 1: buffer the per-cell powers, average, total ---------------
  int64 total = 0;

  for (int b = 0; b < groups; ++b) {
    // 1. Read evens from in0 and odds from in1
    const aie::vector<int32, 4> e0 = readincr_v<4>(in0); // x[0], x[2], x[4], x[6]
    const aie::vector<int32, 4> o0 = readincr_v<4>(in1); // x[1], x[3], x[5], x[7]

    const aie::vector<int32, 4> e1 = readincr_v<4>(in0); // x[8], x[10], x[12], x[14]
    const aie::vector<int32, 4> o1 = readincr_v<4>(in1); // x[9], x[11], x[13], x[15]

    // 2. Interleave them to reconstruct the linear sequence
    // interleave_zip(a, b, step) with step=1 gives: a[0], b[0], a[1], b[1]...
    const auto [v0lo, v0hi] = aie::interleave_zip(e0, o0, 1);
    const auto [v1lo, v1hi] = aie::interleave_zip(e1, o1, 1);
    const auto v0 = aie::concat(v0lo, v0hi); // x[0]..x[7]
    const auto v1 = aie::concat(v1lo, v1hi); // x[8]..x[15]

    // 3. Concatenate to get the final 16-element vector
    const auto v  = aie::concat(v0, v1);            // 16 elements (x[0]..x[15])

    // Keep the raw powers for the mask pass.
    aie::store_v(&pbuf[b * kAveBlock], v);

    // One value per group: the 16-cell average.  This is what gets binned, so
    // the histogram sees kAveCount samples instead of kMaxFrame.
    const int32 avg = aie::reduce_add(v) >> 4; // sum / 16
    amean[b] = avg;
    total += avg;
  }

  // ---- pass 2: histogram of the 16-cell averages ------------------------
  // Coarse pass over 4*mean gives a rough median; that median sets the fine
  // span, so dense targets cannot inflate the bins at the noise floor.
  const int64 mean = (groups > 0) ? (total / groups) : 0;
  const int64 span0 = 4 * mean;
  const int64 m0 = hist_fill(amean, 0, span0, bidx, groups);

  const int64 span = 4 * m0;
  const int64 nf = hist_fill(amean, 0, span, bidx, groups); // median only
  const int64 thr64 = (nf * (int64)thr_mult_q20) >> 20;
  const int32 thr = (thr64 > (int64)0x7FFFFFFF) ? (int32)0x7FFFFFFF
                                                : (int32)thr64;

  // 32 cells per iteration: two power vectors, two 16-bit lane masks, one
  // 32-bit mask word.  Cell 32k+i -> bit i of the word.
  int b = 0;
  for (; b + 32 <= n; b += 32) {
    const auto v0 = aie::load_v<16>(&pbuf[b]);
    const auto v1 = aie::load_v<16>(&pbuf[b + 16]);

    const uint32_t keep0 = aie::gt(v0, thr).to_uint32();
    const uint32_t keep1 = aie::gt(v1, thr).to_uint32() << 16;

    marry[b / 32] = keep1 | keep0;
  }
  // n is a multiple of 16, so the only possible tail is one 16-cell vector.
  if (b < n) {
    const auto v0 = aie::load_v<16>(&pbuf[b]);
    marry[b / 32] = aie::gt(v0, thr).to_uint32();
  }

  // push the mask, 32 per-cell bits per cint16 (16 real + 16 imag)
  const int words = (n + 31) / 32;
  for (int i = 0; i < words; ++i) {
    const uint32 packed = marry[i];
    cint16 mask_word;
    mask_word.real = static_cast<int16_t>(packed & 0x0000FFFFu);
    mask_word.imag = static_cast<int16_t>(packed >> 16);
    const cint16 zero_word = {0, 0};
    writeincr(data0, mask_word);
    writeincr(data1, zero_word);
  }

  // no need to push the data
}
