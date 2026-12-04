#pragma once

#include <adf.h>
#include <aie_api/aie.hpp>

using namespace adf;


class threshold_kernel_2d {
public:
  // Fixed patch size: 16 range bins x 256 Doppler bins = 4096 cells, i.e. the
  // whole Doppler axis for the range bins that are worth an angle FFT.
  static constexpr int kMaxFrame = 256 * 16;
  static constexpr int kBlock    = 1;
  static constexpr int kBlocks   = kMaxFrame / kBlock;
  static constexpr int kHistBins = 64;

private:
  float thr_mult;                      // 10^(thr_db / 10)

  alignas(64) float  pbuf[kMaxFrame];             // 16 KB, |x|^2 per cell
  // One byte per cell: its histogram bin index (0..63).  This is not the
  // histogram itself; it is the list of samples that the count loop scans.
  alignas(64) int8   bidx[kBlocks];               // 4096
  alignas(64) uint32 marry[kBlocks / 32]; // 128 words = 4096 mask bits

public:
  // The frame size is fixed at kMaxFrame (4096 cells).  The two input streams
  // carry the even and odd cells: 2048 cint16 cells on each stream.  Each loop
  // group reads 8 cells from each stream and interleaves them into 16
  // consecutive cells.
  threshold_kernel_2d(float _thr_db = 8.393f);

  void run(input_stream<cint16>* in0,
	   input_stream<cint16>* in1,
           output_stream<cint16>* data0,
           output_stream<cint16>* data1);

  static void registerKernelClass(void)
  {
    REGISTER_FUNCTION(threshold_kernel_2d::run);
  }
};
