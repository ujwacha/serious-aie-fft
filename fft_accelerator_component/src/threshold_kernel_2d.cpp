#include <adf.h>
#include <aie_api/aie.hpp>

#include "adf/window/types.h"
#include "adf/x86sim/streamApi.h"
#include "threshold_kernel_2d.h"

namespace {

using fvec = aie::vector<float, 16>;

constexpr int kBins = threshold_kernel_2d::kHistBins; // 64

// 2^x for x in [-126, 126]. One call per frame, used only to turn the
// threshold-in-dB into a linear multiplier.
__aie_inline float exp2_approx(float x) {
  if (x < -126.0f)
    x = -126.0f;
  if (x > 126.0f)
    x = 126.0f;

  int e = static_cast<int>(x); // truncates toward zero
  float f = x - static_cast<float>(e);
  if (f < 0.0f) {
    f += 1.0f;
    e -= 1;
  } // f in [0, 1)

  const float y = f * 0.6931471805599453f; // f * ln(2)

  // e^y, degree 5 (error < 2e-4 over y in [0, ln 2))
  float p = 1.0f / 120.0f;
  p = p * y + 1.0f / 24.0f;
  p = p * y + 1.0f / 6.0f;
  p = p * y + 0.5f;
  p = p * y + 1.0f;
  p = p * y + 1.0f;

  union {
    uint32 u;
    float f;
  } s;
  s.u = static_cast<uint32>(e + 127) << 23;
  return p * s.f;
}

// Map the n cell powers to histogram bin indices 0..63, one byte each.
// This replaces the scalar hist[bin]++ operations: the random read-modify-
// writes are gone, and the bin index is produced 16 lanes at a time.
// n must be a multiple of 16.
__aie_inline void build_bidx(const float *vals, float span, int8 *bidx, int n) {
  if (!(span > 0.0f))
    span = 1.0f;

  const float inv = static_cast<float>(kBins) / span;

  for (int i = 0; i < n; i += 16) {
    const fvec f = aie::load_v<16>(&vals[i]);
    // f * (64/span) -> nearest bin.  A half-bin offset at the boundary is
    // irrelevant to the median estimate; values above the span are clamped
    // into the top bin so all cells are still counted.
    const auto scaled = aie::mul(f, inv).to_vector<float>();
    auto idx = aie::to_fixed<int32>(scaled);
    idx = aie::min(aie::max(idx, (int32)0), (int32)(kBins - 1));
    // int32 -> int16 -> int8; each step is the default "previous type".
    const auto idx16 = aie::pack(idx);
    aie::store_v(&bidx[i], aie::pack(idx16));
  }
}

// How many bin indices are equal to x.  Scans every cell in 512-bit int8
// compares and popcounts; no memory writes and no loop-carried dependency.
// n must be a multiple of 16.
__aie_inline unsigned count_bin(int8 x, const int8 *bidx, int n) {
  unsigned c = 0;

  int i = 0;
  for (; i + 64 <= n; i += 64)
    c += aie::eq(aie::load_v<64>(bidx + i), x).count();
  for (; i < n; i += 16)
    c += aie::eq(aie::load_v<16>(bidx + i), x).count();

  return c;
}

// Build the bin-index list for this span, then walk bins from 0 until the
// median bucket is found.  The median value is returned for the coarse
// pass, whose job is only to set the fine span.
__aie_inline float hist_fill(const float *vals, float span, int8 *bidx, int n) {
  if (!(span > 0.0f))
    span = 1.0f;

  build_bidx(vals, span, bidx, n);

  // median cell; keep it >= 1 so an empty frame cannot divide by zero below
  const int target = (n > 0) ? ((n * 50 + 50) / 100) : 1;

  int cum = 0;
  int bin = 0;
  float frac = 0.0f;

  for (bin = 0; bin < kBins; ++bin) {
    const unsigned c = count_bin(static_cast<int8>(bin), bidx, n);

    const int prev = cum;
    cum += static_cast<int>(c);
    if (cum >= target) {
      frac = (target - prev) / static_cast<float>(c);
      break;
    }
  }
  if (bin >= kBins)
    bin = kBins - 1;

  return (static_cast<float>(bin) + frac) * (span / static_cast<float>(kBins));
}

} // namespace

threshold_kernel_2d::threshold_kernel_2d(float _thr_db) {
  // 10^(thr_db/10) = 2^(thr_db * log2(10)/10)
  thr_mult = exp2_approx(_thr_db * 0.3321928094887362f);

  aie::set_rounding(aie::rounding_mode::symmetric_inf);
  aie::set_saturation(aie::saturation_mode::saturate);
}

void threshold_kernel_2d::run(input_stream<cint16> *in0,
			    input_stream<cint16>* in1,
                            output_stream<cint16>* data0,
                            output_stream<cint16>* data1) {
  // n counts cells across both streams: kMaxFrame/2 cint16 per stream.  One
  // group reads 8 from each stream (16 total) and interleaves them in order.
  const int n = kMaxFrame;
  const int groups = n / 16;

  // ---- pass 1: buffer the per-cell powers, total ------------------------
  float total = 0.0f;

  for (int b = 0; b < groups; ++b) {
    // 1. Read evens from in0 and odds from in1
    const aie::vector<cint16, 4> e0 = readincr_v<4>(in0); // x[0], x[2], x[4], x[6]
    const aie::vector<cint16, 4> o0 = readincr_v<4>(in1); // x[1], x[3], x[5], x[7]

    const aie::vector<cint16, 4> e1 = readincr_v<4>(in0); // x[8], x[10], x[12], x[14]
    const aie::vector<cint16, 4> o1 = readincr_v<4>(in1); // x[9], x[11], x[13], x[15]

    // 2. Interleave them to reconstruct the linear sequence
    // interleave_zip(a, b, step) with step=1 gives: a[0], b[0], a[1], b[1]...
    const auto [v0lo, v0hi] = aie::interleave_zip(e0, o0, 1);
    const auto [v1lo, v1hi] = aie::interleave_zip(e1, o1, 1);
    const auto v0 = aie::concat(v0lo, v0hi); // x[0]..x[7]
    const auto v1 = aie::concat(v1lo, v1hi); // x[8]..x[15]

    // 3. Concatenate to get the final 16-element vector
    const auto v  = aie::concat(v0, v1);            // 16 elements (x[0]..x[15])

    // |x|^2 as int32 (acc48 internally), then to float.
    const fvec f = aie::to_float(aie::abs_square(v));

    // Keep the per-cell powers so the mask pass is just compares, no recompute.
    aie::store_v(&pbuf[b * 16], f);

    total += aie::reduce_add(f);
  }

  // ---- pass 2: histogram of the per-cell powers -------------------------
  // Coarse pass over 4*mean gives a rough median; that median sets the fine
  // span, so dense targets cannot inflate the bins at the noise floor.
  const float mean = (n > 0) ? (total / static_cast<float>(n)) : 0.0f;
  const float span0 = 4.0f * mean;
  const float m0 = hist_fill(pbuf, span0, bidx, n);

  const float span = 4.0f * m0;
  const float nf = hist_fill(pbuf, span, bidx, n); // we won't use mode here, just median is fine
  const float thr = nf * thr_mult;

  // 32 cells per iteration: two power vectors, two 16-bit lane masks, one
  // 32-bit mask word.  Cell 32k+i -> bit i of the word.
  int b = 0;
  for (; b + 32 <= n; b += 32) {
    const fvec f0 = aie::load_v<16>(&pbuf[b]);
    const fvec f1 = aie::load_v<16>(&pbuf[b + 16]);

    const uint32_t keep0 = aie::gt(f0, thr).to_uint32();
    const uint32_t keep1 = aie::gt(f1, thr).to_uint32() << 16;

    marry[b / 32] = keep1 | keep0;
  }
  // n is a multiple of 16, so the only possible tail is one 16-cell vector.
  if (b < n) {
    const fvec f0 = aie::load_v<16>(&pbuf[b]);
    marry[b / 32] = aie::gt(f0, thr).to_uint32();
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
