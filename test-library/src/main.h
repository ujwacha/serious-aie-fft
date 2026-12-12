#ifndef TEST_LIBRARY_MAIN_H
#define TEST_LIBRARY_MAIN_H

#include <stdint.h>

/* Pipeline packet layout, mirroring central-controller-element/src/main.h.
 * Kept in plain C so the host testbench can compile the same pool header. */
typedef struct {
  uint16_t rank;      /* 0 = data, 0xFFFF = end-of-frame marker       */
  uint16_t mask;      /* 256 / 16 bits: one keep bit per 16-sample bin */
  uint8_t  seq;       /* sequence number                              */
  uint16_t index;     /* range index                                  */
  uint32_t data[256]; /* all 256 powers (|x|^2)                       */
} DopplerMaskPacket;

#endif /* TEST_LIBRARY_MAIN_H */
