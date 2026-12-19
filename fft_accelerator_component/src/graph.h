#include "adf/new_frontend/adf.h"
#include "adf/window/complexint.h"
#include "fft_ifft_dit_1ch_graph.hpp"
#include "threshold_kernel_better.h"
#include <adf.h>

using namespace adf;
namespace dsp = xf::dsp::aie::fft::dit_1ch;

// Range + Doppler graph for the hardware / hw_emu chain.
//
// Both FFTs are single-stream in each direction (AIE-ML has one 32-bit stream
// port per core), so each stage is one input PLIO and one output PLIO:
//
//   tempin0  -> 2048-pt range FFT -> log/threshold k1 -> tempout0
//   tempin1  -> 256-pt Doppler FFT                    -> tempout1
//
// The angle FFT is not part of this flow.  Declaring a PLIO that the linker
// config does not connect makes v++ link fail, and a file-less PLIO makes
// x86sim fail with "External Testbench flows are removed", so only the two
// stages actually wired are declared here.  system_project/hw_link/
// binary_container_1-link.cfg maps tempin0/tempout0 to the range path and
// tempin1/tempout1 to the Doppler path.
//
// The AIE frontend preprocesses graph.cpp with only -D__ADF_FRONTEND__
// -D__AIE_ARCH__=20, so a guard on __X86SIM__ or __AIESIM__ is invisible during
// graph elaboration while the generated simulation wrappers are compiled with
// -D__X86SIM__.
class my_graph : public graph
{
public:
  output_plio tempout0, tempout1;
  input_plio tempin0, tempin1;

  kernel k1;

  my_graph()
  {
    // 1. PLIOs.  Inputs are read from the component root (--i=../../); outputs
    // land in x86simulator_output/data/ with the same basename.
    tempout0 = output_plio::create(plio_32_bits, "data/temp_output0.txt");
    tempout1 = output_plio::create(plio_32_bits, "data/temp_output1.txt");

    tempin0 = input_plio::create(plio_32_bits, "data/temp_input0.txt");
    tempin1 = input_plio::create(plio_32_bits, "data/temp_input1.txt");

    // 2. 2048-point range FFT (one stream in, one stream out)
    dsp::fft_ifft_dit_1ch_graph<cint16, // TT_DATA
                                cint16, // TT_TWIDDLE
                                2048,   // TP_POINT_SIZE
                                1,      // TP_FFT_NIFFT
                                11,     // TP_SHIFT
                                1,      // TP_CASC_LEN
                                0,      // TP_DYN_PT_SIZE
                                2048,   // TP_WINDOW_VSIZE
                                1,      // TP_API: 1 = streaming
                                0       // TP_PARALLEL_POWER: 0 = single FFT
                                >
        fft_inst_range;

    // 3. 256-point Doppler FFT (one stream in, one stream out).  TP_SHIFT
    // matches SHIFT_DOPPLER in tb/rd_test.py.
    dsp::fft_ifft_dit_1ch_graph<cint16, // TT_DATA
                                cint16, // TT_TWIDDLE
                                256,    // TP_POINT_SIZE
                                1,      // TP_FFT_NIFFT
                                4,      // TP_SHIFT
                                1,      // TP_CASC_LEN
                                0,      // TP_DYN_PT_SIZE
                                256,    // TP_WINDOW_VSIZE
                                1,      // TP_API: 1 = streaming
                                0       // TP_PARALLEL_POWER: 0 = single FFT
                                >
        fft_inst_doppler;

    // 4. Log / threshold kernel on the range path
    k1 = kernel::create_object<threshold_kernel_better>(2048);
    runtime<ratio>(k1) = 0.9;
    source(k1) = "src/threshold_kernel_better.cpp";

    // 5. Connections
    connect<>(tempin0.out[0], fft_inst_range.in[0]);
    connect<>(fft_inst_range.out[0], k1.in[0]);
    connect<>(k1.out[0], tempout0.in[0]);

    connect<>(tempin1.out[0], fft_inst_doppler.in[0]);
    connect<>(fft_inst_doppler.out[0], tempout1.in[0]);
  }
};
