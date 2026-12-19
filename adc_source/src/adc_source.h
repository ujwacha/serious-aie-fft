#ifndef ADC_SOURCE_H
#define ADC_SOURCE_H

#include <ap_axi_sdata.h>
#include <hls_stream.h>

// Same AXIS type as `pkt_adc` in central-controller-element/src/main.h: one
// 64-bit beat carries two consecutive cint16 samples of a chirp.
typedef ap_axiu<64, 0, 0, 0> pkt_adc;

/* DDR-resident ADC frame, laid out exactly like tb/work/adc.txt.
 *
 *   adc word index = chirp * 2048 + sample          (one cint16 per word)
 *   beat index     = chirp * 1024 + sample/2        (one 64-bit word per beat)
 *
 * One frame is 256 chirps x 2048 samples = 2 MiB.  The buffer is the kernel's
 * own m_axi allocation; the host fills it from adc.txt before each frame and
 * passes its device address in the `mm` argument. */
constexpr int kAdcChirps          = 256;
constexpr int kAdcSamplesPerChirp = 2048;
constexpr int kAdcBeatsPerChirp   = kAdcSamplesPerChirp / 2;      // 1024
constexpr int kAdcFrameBeats      = kAdcChirps * kAdcBeatsPerChirp; // 262144

/* Stream the ADC frame from DDR into the range kernel, one chirp at a time.
 * This replaces the testbench's push_adc(): the hardware build has no DMA on
 * the platform, so this kernel is the producer for kernel_1.in_adc0. */
extern "C" {
void adc_source(ap_uint<64> *mm, hls::stream<pkt_adc> &out_adc,
                unsigned int num_chirps);
}

#endif /* ADC_SOURCE_H */
