/* ---------------------------------------------------------------------------
 * Range-only hardware / hardware-emulation PS application.
 *
 * Runs as a bare-metal A72 ELF under QEMU (VEK280 hw_emu).  There is no XRT
 * and no xclbin load here: the PDI programmed the PL and started the AIE when
 * the QEMU booted, so the app only has to
 *
 *   1. copy the ADC frame into DDR where adc_source reads it,
 *   2. zero the range cube,
 *   3. program and start adc_source and kernel,
 *   4. wait for ap_done and fingerprint the range cube.
 *
 * The two HLS blocks are memory-mapped on M_AXI_FPD (addresses from the
 * hw_emu address_map.xml):
 *
 *    kernel_1     0x00A4020000
 *    adc_source_1 0x00A4010000
 *
 * Both use the standard ap_ctrl_hs register map:
 *
 *    0x00 CTRL         bit0 ap_start, bit1 ap_done, bit2 ap_idle, bit3 ap_ready
 *    0x10 mm[31:0]     mm[63:32] at 0x14
 *    0x1C num_chirps
 *
 * DDR placement: the address map puts kernel_1.mm on noc_lpddr4_0 C1 and
 * adc_source_1.mm on C2, both with the 0x0 / 0x8_0000_0000 windows.  Code and
 * data live at the bottom of DDR_LOW0, so the buffers sit well above them and
 * still stay below 0x8000_0000 (the part QEMU models unconditionally).
 * ---------------------------------------------------------------------------
 */

#include <stdint.h>

#include "xil_cache.h"
#include "xil_io.h"
#include "xil_printf.h"

#define KERNEL_REG_BASE  0x00A4020000u
#define ADC_SRC_REG_BASE 0x00A4010000u

#define REG_CTRL        0x00u
#define CTRL_AP_START   (1u << 0)
#define CTRL_AP_DONE    (1u << 1)
#define CTRL_AP_IDLE    (1u << 2)
#define REG_GIE         0x04u
#define REG_IER         0x08u
#define REG_ISR         0x0Cu
#define ISR_AP_DONE     (1u << 0)
#define REG_MM_LO       0x10u
#define REG_MM_HI       0x14u
#define REG_NUM_CHIRPS  0x1Cu

#ifndef NUM_CHIRPS
#define NUM_CHIRPS            4u
#endif
#define RANGE_BINS            2048u
#define RANGE_WORDS           (RANGE_BINS * NUM_CHIRPS) /* 524288 words, 2 MiB */
#define SEQ_WORDS             (RANGE_BINS * NUM_CHIRPS) /* one seq, 2 MiB */
#define CUBE_WORDS            (RANGE_BINS * NUM_CHIRPS * 128u) /* 256 MiB */
#define DOPPLER_WORD_OFFSET   CUBE_WORDS
#define ADC_BEATS_PER_CHIRP   1024u
#define ADC_WORDS             (2u * ADC_BEATS_PER_CHIRP * NUM_CHIRPS)

/* 512 MiB: range cube (only seq 0 is written: 2 MiB, but kernel.mm is declared
 * with the three-cube depth).  1.25 GiB: ADC frame. */
#define MM_ADDR   0x20000000u
#define ADC_ADDR  0x50000000u
/* Doppler cube seq 0 starts one full cube after MM_ADDR (word offset
 * kDopplerBase in src/main.h). */
#define DOPPLER_ADDR (MM_ADDR + DOPPLER_WORD_OFFSET * 4u)

extern const uint32_t g_adc_iq[];
extern const uint32_t g_adc_iq_count;

static inline void sync_barrier(void) { __asm__ volatile("dsb sy" ::: "memory"); }

static void write_args(uint32_t base, uint32_t mm) {
  Xil_Out32(base + REG_MM_LO, mm);
  Xil_Out32(base + REG_MM_HI, 0);
  Xil_Out32(base + REG_NUM_CHIRPS, NUM_CHIRPS);
  /* ap_done on the control register is a one-cycle pulse, which MMIO polling
   * can never observe.  Enable the ap_done interrupt so the IP latches it in
   * the ISR; the polling loop then reads the latched bit. */
  Xil_Out32(base + REG_IER, ISR_AP_DONE);
  sync_barrier();
}

static void start(uint32_t base) {
  Xil_Out32(base + REG_CTRL, CTRL_AP_START);
  sync_barrier();
}

static uint32_t ctrl(uint32_t base) { return Xil_In32(base + REG_CTRL); }
static uint32_t isr(uint32_t base) { return Xil_In32(base + REG_ISR); }

static void copy_adc(void) {
  volatile uint32_t *dst = (volatile uint32_t *)ADC_ADDR;
  uint32_t n = g_adc_iq_count;

  if (n > ADC_WORDS) {
    xil_printf("adc: array %u words, buffer %u -- truncating\r\n", n, ADC_WORDS);
    n = ADC_WORDS;
  }
  for (uint32_t i = 0; i < n; ++i) dst[i] = g_adc_iq[i];
  for (uint32_t i = n; i < ADC_WORDS; ++i) dst[i] = 0;

  Xil_DCacheFlushRange((INTPTR)ADC_ADDR, ADC_WORDS * sizeof(uint32_t));
  sync_barrier();
}

static void clear_cube(uint32_t addr, uint32_t words) {
  volatile uint32_t *p = (volatile uint32_t *)addr;
  for (uint32_t i = 0; i < words; ++i) p[i] = 0;
  Xil_DCacheFlushRange((INTPTR)addr, words * sizeof(uint32_t));
  sync_barrier();
}

static uint64_t fnv1a64(const uint8_t *p, uint32_t bytes) {
  uint64_t h = 0xCBF29CE484222325ull;
  for (uint32_t i = 0; i < bytes; ++i) {
    h ^= p[i];
    h *= 0x100000001B3ull;
  }
  return h;
}

int main(void) {
  xil_printf("\r\n");
  xil_printf("=== range + Doppler hw_emu app ===\r\n");
  xil_printf("kernel=0x%08x adc_source=0x%08x\r\n", KERNEL_REG_BASE,
             ADC_SRC_REG_BASE);
  xil_printf("mm=0x%08x dop=0x%08x adc=0x%08x chirps=%u adc_iq=%u\r\n", MM_ADDR,
             DOPPLER_ADDR, ADC_ADDR, NUM_CHIRPS, g_adc_iq_count);

  if (g_adc_iq_count != ADC_WORDS) {
    xil_printf("adc: warning: frame is %u words, expected %u\r\n",
               g_adc_iq_count, ADC_WORDS);
  }

  xil_printf("adc: staging frame...\r\n");
  copy_adc();

  xil_printf("mm: clearing range and Doppler cubes...\r\n");
  clear_cube(MM_ADDR, RANGE_WORDS);
  clear_cube(DOPPLER_ADDR, SEQ_WORDS);

  /* adc_source first: it fills the in_adc0 FIFO and then stalls until kernel
   * starts draining it. */
  write_args(ADC_SRC_REG_BASE, ADC_ADDR);
  start(ADC_SRC_REG_BASE);
  write_args(KERNEL_REG_BASE, MM_ADDR);
  start(KERNEL_REG_BASE);

  xil_printf("run: adc_source + kernel started, waiting for ap_done\r\n");

  uint32_t spins = 0;
  for (;;) {
    uint32_t kd = isr(KERNEL_REG_BASE) & ISR_AP_DONE;
    uint32_t ad = isr(ADC_SRC_REG_BASE) & ISR_AP_DONE;
    if (kd && ad) break;
    if ((++spins & 0x00FFFFFFu) == 0) {
      /* ap_done is latched in the ISR, so also show the live IDLE bit for
       * diagnostics.  ctrl() bits: 1=done (pulse), 2=idle. */
      xil_printf("run: waiting (kernel_isr=0x%x adc_isr=0x%x ctrl=0x%x)\r\n",
                 isr(KERNEL_REG_BASE), isr(ADC_SRC_REG_BASE),
                 ctrl(KERNEL_REG_BASE));
    }
  }
  xil_printf("run: ap_done seen (kernel_isr=0x%x adc_isr=0x%x)\r\n",
             isr(KERNEL_REG_BASE), isr(ADC_SRC_REG_BASE));

  xil_printf("run: done, reading range and Doppler cubes\r\n");
  Xil_DCacheInvalidateRange((INTPTR)MM_ADDR, RANGE_WORDS * sizeof(uint32_t));
  Xil_DCacheInvalidateRange((INTPTR)DOPPLER_ADDR, SEQ_WORDS * sizeof(uint32_t));
  sync_barrier();

  const volatile uint32_t *mm = (const volatile uint32_t *)MM_ADDR;
  uint32_t nonzero = 0;
  for (uint32_t i = 0; i < RANGE_WORDS; ++i)
    if (mm[i]) ++nonzero;

  uint64_t hash = fnv1a64((const uint8_t *)MM_ADDR,
                          RANGE_WORDS * sizeof(uint32_t));

  xil_printf("RANGE_NONZERO=%u\r\n", nonzero);
  xil_printf("RANGE_HASH=0x%08x%08x\r\n", (uint32_t)(hash >> 32),
             (uint32_t)hash);
  xil_printf("RANGE_FIRST16=");
  for (uint32_t i = 0; i < 16; ++i) xil_printf("0x%08x ", mm[i]);
  xil_printf("\r\n");

  const volatile uint32_t *dop = (const volatile uint32_t *)DOPPLER_ADDR;
  uint32_t dop_nonzero = 0;
  for (uint32_t i = 0; i < SEQ_WORDS; ++i)
    if (dop[i]) ++dop_nonzero;

  uint64_t dop_hash = fnv1a64((const uint8_t *)DOPPLER_ADDR,
                              SEQ_WORDS * sizeof(uint32_t));

  xil_printf("DOPPLER_NONZERO=%u\r\n", dop_nonzero);
  xil_printf("DOPPLER_HASH=0x%08x%08x\r\n", (uint32_t)(dop_hash >> 32),
             (uint32_t)dop_hash);
  xil_printf("DOPPLER_FIRST16=");
  for (uint32_t i = 0; i < 16; ++i) xil_printf("0x%08x ", dop[i]);
  xil_printf("\r\n");
  xil_printf("RANGE_DONE\r\n");

  return 0;
}
