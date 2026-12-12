#include "ap_axi_sdata.h"
#include "doppler_power_pool.h"
#include "hls_stream.h"
#include "main.h"
#include <cstdint>

/* Temporary sink for the Doppler output: gives doppler_mask_stream a reader so
 * the FIFO is legal while the angle stage is being brought up.  Drains 64-bit
 * beats until doppler() writes its rank=0xFFFF end-of-frame header. */
void dummy(hls::stream<ap_uint<64>> &mask_stream);

// the two functions rx and tx have a different scope
// to make it concurrency safe, the tx element will give
// all the required variables to rx element
// but make sure these structs are small
typedef struct {
  // Range-bin base of the 16x256 patch that thresh_tx just pushed into the
  // threshold tile.  thresh_rx reads this first, then drains the AIE output.
  uint16_t index;
} ThreshRxMsg;

typedef struct {
  uint16_t posr;
  uint16_t posd;
  // Range-neighbour availability, used by anglefft_rx for interpolation:
  //   fb[0] = previous range row (posr - 1) exists
  //   fb[1] = next range row (posr + 1) exists
  ap_uint<2> fb;
} ToAngleFFTMsg;

typedef struct {
  // Coordinates and range-neighbour availability of the detection whose angle
  // FFT results are about to arrive.  Same fb convention as ToAngleFFTMsg:
  //   fb[0] = previous range row (posr - 1) was sent
  //   fb[1] = next range row (posr + 1) was sent
  uint16_t posr;
  uint16_t posd;
  ap_uint<2> fb;
} AngleFFTRxMsg;


// threshholding part
void thresh(hls::stream<ap_uint<64>> &dop_mask_stream,
            hls::stream<ap_uint<32>> &thr_tx_00,
            hls::stream<ap_uint<32>> &thr_tx_01,
            hls::stream<ap_uint<32>> &thr_rx_00,
            hls::stream<ap_uint<32>> &thr_rx_01,
            // can handle multiple anglefft elments that each connect to an AIE tile
            hls::stream<ToAngleFFTMsg> *msg_to_anglefft,
            uint8_t num_angle_ffts);

// these two will run as datapatch concurrently
void thresh_tx(hls::stream<ap_uint<64>> &dop_mask_stream,
               hls::stream<ap_uint<32>> &thr_tx_00,
               hls::stream<ap_uint<32>> &thr_tx_01,
               hls::stream<ThreshRxMsg> &msg_tx);

void thresh_rx(hls::stream<ap_uint<32>> &thr_rx_00,
               hls::stream<ap_uint<32>> &thr_rx_01,
               hls::stream<ThreshRxMsg> &msg_rx,
               hls::stream<ToAngleFFTMsg> *msg_to_anglefft,
               uint8_t num_angle_ffts);


// anglefft part
void anglefft(ap_uint<32> *mm,
              hls::stream<ap_uint<32>> &fft_tx_00,
              hls::stream<ap_uint<32>> &fft_tx_01,
              hls::stream<ap_uint<32>> &fft_rx_00,
              hls::stream<ap_uint<32>> &fft_rx_01,
              hls::stream<ToAngleFFTMsg> &msg_from_thresh);

// these two will run as datapath concurrently
void anglefft_tx(ap_uint<32> *mm,
                 hls::stream<ap_uint<32>> &fft_tx_00,
                 hls::stream<ap_uint<32>> &fft_tx_01,
                 hls::stream<AngleFFTRxMsg> &msg_tx,
                 hls::stream<ToAngleFFTMsg> &msg_from_thresh);

void anglefft_rx(ap_uint<32> *mm,
                 hls::stream<ap_uint<32>> &fft_rx_00,
                 hls::stream<ap_uint<32>> &fft_rx_01,
                 hls::stream<AngleFFTRxMsg> &msg_rx);
