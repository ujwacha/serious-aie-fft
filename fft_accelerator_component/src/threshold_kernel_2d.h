#pragma once

#include <adf.h>
#include <aie_api/aie.hpp>

using namespace adf;


class threshold_kernel_2d {
public:
  // Fixed patch size: 16 range bins x 256 Doppler bins = 4096 cells, i.e. the
  // whole Doppler axis for the range bins that are worth an angle FFT.
  static constexpr int kMaxFrame = 256 * 16;
  static constexpr int kAveBlock = 16;                            // cells per average
  static constexpr int kAveCount = kMaxFrame / kAveBlock;         // 256 averages
  static constexpr int kBlock    = 1;
  static constexpr int kBlocks   = kMaxFrame / kBlock;
  static constexpr int kHistBins = 64;

  // 10^(8.393/10) in Q20.  The kernel keeps this as a fixed-point integer and
  // does the threshold scaling with an integer multiply + shift.
  static constexpr int32 kThrMultQ20 = 7242690;

private:
  int32 thr_mult_q20;                  // 10^(thr_db / 10) in Q20

  alignas(64) int32  pbuf[kMaxFrame];             // 16 KB, power per cell
  // The histogram is built on 16-cell averages, so the sample count drops 16x.
  alignas(64) int32  amean[kAveCount];            // 256 averaged powers
  // One byte per average: its histogram bin index (0..63).  Built by
  // build_bidx(), then hist_fill() just walks it with ++hist[index].
  alignas(64) int8   bidx[kAveCount];             // 256
  alignas(64) uint32 marry[kBlocks / 32]; // 128 words = 4096 mask bits

public:
  // The frame size is fixed at kMaxFrame (4096 cells).  The two input streams
  // carry the even and odd cells: 2048 int32 power cells on each stream.  Each
  // loop group reads 8 cells from each stream and interleaves them into 16
  // consecutive cells, then reduces those 16 to one average.  The histogram is
  // built on those kAveCount averages (16x fewer samples).  The cells are
  // already |x|^2, so the kernel keeps them as integers and never squares them
  // again.  All arithmetic below is integer.
  threshold_kernel_2d(int32 _thr_mult_q20 = kThrMultQ20);

  void run(input_stream<int32>* in0,
	   input_stream<int32>* in1,
           output_stream<cint16>* data0,
           output_stream<cint16>* data1);

  static void registerKernelClass(void)
  {
    REGISTER_FUNCTION(threshold_kernel_2d::run);
  }
};
