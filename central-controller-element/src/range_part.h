#ifndef RANGE_PART_H
#define RANGE_PART_H

#include "main.h"

/* Hamming-window every chirp of the frame and send the samples to the range
 * FFT on a single 32-bit stream, in natural order (x[2i] then x[2i+1]). */
void adc_forward(hls::stream<pkt_adc> &in_adc0, hls::stream<pkt> &out_r_00,
                 unsigned int num_chirps, SequenceList sequences);

/* Consume the range-FFT output of every chirp: 64 mask beats, then 16 beats
 * per kept block.  Burst the kept blocks into DRAM and emit the condensed
 * mask packet. */
void aie_range_consume(hls::stream<pkt> &in_r_00,
                       hls::stream<MaskPacket> &out_mask_stream, ap_uint<32> *mm,
                       unsigned int num_chirps, SequenceList sequences);

#endif /* RANGE_PART_H */
