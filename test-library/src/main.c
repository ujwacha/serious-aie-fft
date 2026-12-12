#include "main.h"

#include "doppler_power_pool.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* ------------------------------------------------------------------------- */
/* check harness                                                             */
/* ------------------------------------------------------------------------- */

static int checks_run;
static int checks_failed;

#define CHECK(cond, msg)                                                  \
  do {                                                                    \
    checks_run++;                                                         \
    if (!(cond)) {                                                        \
      checks_failed++;                                                    \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, msg);                \
    }                                                                     \
  } while (0)

#define CHECKF(cond, fmt, ...)                                            \
  do {                                                                    \
    checks_run++;                                                         \
    if (!(cond)) {                                                        \
      checks_failed++;                                                    \
      printf("FAIL %s:%d: " fmt "\n", __FILE__, __LINE__, __VA_ARGS__);   \
    }                                                                     \
  } while (0)

/* One global FreeList: it is ~1 MiB, too big for a stack frame. */
static FreeList fl;

/* Out-parameter for FreeList_manage()'s ready-block index. */
static uint16_t thresh_idx;

/* ------------------------------------------------------------------------- */
/* deterministic made-up packets                                             */
/* ------------------------------------------------------------------------- */

/* Small enough that 128 of them fit in uint32_t after the POWER_SHIFT. */
static uint32_t sample_power(uint16_t index, uint8_t seq, int i) {
  uint32_t x = (uint32_t)index * 2654435761u + (uint32_t)seq * 40503u +
               (uint32_t)i * 2246822519u;
  return (x >> 16) & 0x3FFu; /* 0 .. 1023 */
}

/* Clear at most three bits, only on three seq values, so the AND across the
 * frame stays non-trivial and easy to predict. */
static uint16_t sample_mask(uint16_t index, uint8_t seq) {
  uint16_t m = 0xFFFFu;
  if (seq == 5)  m &= (uint16_t)~(1u << ((index + 0) % 16));
  if (seq == 41) m &= (uint16_t)~(1u << ((index + 5) % 16));
  if (seq == 97) m &= (uint16_t)~(1u << ((index + 9) % 16));
  return m;
}

static DopplerMaskPacket make_packet(uint16_t index, uint8_t seq) {
  DopplerMaskPacket p;
  memset(&p, 0, sizeof p);
  p.rank = 0;
  p.mask = sample_mask(index, seq);
  p.seq = seq;
  p.index = index;
  for (int i = 0; i < DOPPLER_LEN; i++)
    p.data[i] = sample_power(index, seq, i);
  return p;
}

/* Returns the number of differing cells and prints the first few. */
static int powers_differ(const uint32_t got[DOPPLER_LEN],
                         const uint32_t want[DOPPLER_LEN]) {
  int bad = 0;
  for (int i = 0; i < DOPPLER_LEN; i++) {
    if (got[i] != want[i]) {
      if (bad < 5)
        printf("    powers[%d]: got %u want %u\n", i, got[i], want[i]);
      bad++;
    }
  }
  return bad;
}

/* ------------------------------------------------------------------------- */
/* 1. one range bin, all 128 sequences                                       */
/* ------------------------------------------------------------------------- */

static void test_single_range(void) {
  FreeList_initialize(&fl);

  const uint16_t index = 42;
  uint16_t want_mask = 0xFFFFu;
  uint32_t want_pow[DOPPLER_LEN] = {0};

  for (int seq = 0; seq < TOTAL_RX; seq++) {
    DopplerMaskPacket p = make_packet(index, (uint8_t)seq);
    want_mask &= p.mask;
    for (int i = 0; i < DOPPLER_LEN; i++)
      want_pow[i] += p.data[i] >> POWER_SHIFT;

    int rc = FreeList_manage(&fl, &p, &thresh_idx);
    CHECKF(rc == FL_OK, "single-range seq %d returned %d", seq, rc);
  }

  CHECK(!index_is_nil(fl.heads[index]), "single-range: no Brust allocated");
  CHECK(fl.mask[index].first == 0, "single-range: mask still marked first");
  CHECKF(fl.mask[index].last_update == TOTAL_RX - 1,
         "single-range: last_update=%u",
         (unsigned)fl.mask[index].last_update);
  CHECKF(fl.mask[index].m == want_mask, "single-range: mask %04x want %04x",
         (unsigned)fl.mask[index].m, (unsigned)want_mask);
  CHECK(powers_differ(fl.pool.powers[fl.heads[index]], want_pow) == 0,
        "single-range: accumulated powers differ");

  /* MaskVal is the per-Doppler-block view of the final mask. */
  for (int n = 0; n < DOPPLER_LEN; n += 13) {
    int got = MaskVal(fl.mask[index], (uint16_t)n);
    int want = (want_mask & (1u << (n / 16))) ? (1 << (n / 16)) : 0;
    CHECKF(got == want, "MaskVal(%d) = %d want %d", n, got, want);
  }

  /* A fresh mask has not seen seq 0 yet, so it reads as zero. */
  Mask fresh;
  Mask_initialize(&fresh);
  CHECK(MaskVal(fresh, 0) == 0, "fresh mask should read zero");

  /* End-of-frame marker. */
  DopplerMaskPacket end;
  memset(&end, 0, sizeof end);
  end.rank = 0xFFFFu;
  CHECK(FreeList_manage(&fl, &end, &thresh_idx) == FL_END_DATA,
        "end marker was not recognised");
}

/* ------------------------------------------------------------------------- */
/* 2. 32 range bins, interleaved, all 128 sequences each                     */
/* ------------------------------------------------------------------------- */

#define N_IDX 32

static void test_multi_range(void) {
  FreeList_initialize(&fl);

  uint16_t idx[N_IDX];
  uint16_t want_mask[N_IDX];
  uint32_t want_pow[N_IDX][DOPPLER_LEN];

  for (int k = 0; k < N_IDX; k++) {
    idx[k] = (uint16_t)(100 + k * 37);
    want_mask[k] = 0xFFFFu;
    memset(want_pow[k], 0, sizeof want_pow[k]);
  }

  for (int seq = 0; seq < TOTAL_RX; seq++) {
    for (int k = 0; k < N_IDX; k++) {
      DopplerMaskPacket p = make_packet(idx[k], (uint8_t)seq);
      want_mask[k] &= p.mask;
      for (int i = 0; i < DOPPLER_LEN; i++)
        want_pow[k][i] += p.data[i] >> POWER_SHIFT;

      int rc = FreeList_manage(&fl, &p, &thresh_idx);
      CHECKF(rc == FL_OK, "multi seq %d idx %u returned %d", seq,
             (unsigned)idx[k], rc);
    }
  }

  for (int k = 0; k < N_IDX; k++) {
    CHECK(!index_is_nil(fl.heads[idx[k]]), "multi: missing Brust");
    CHECKF(fl.mask[idx[k]].m == want_mask[k],
           "multi idx %u mask %04x want %04x", (unsigned)idx[k],
           (unsigned)fl.mask[idx[k]].m, (unsigned)want_mask[k]);
    CHECKF(powers_differ(fl.pool.powers[fl.heads[idx[k]]], want_pow[k]) == 0,
           "multi idx %u power mismatch", (unsigned)idx[k]);
  }
}

/* ------------------------------------------------------------------------- */
/* 3. sequence ordering                                                      */
/* ------------------------------------------------------------------------- */

static void test_out_of_order(void) {
  FreeList_initialize(&fl);
  const uint16_t index = 5;

  DopplerMaskPacket p = make_packet(index, 1);
  CHECK(FreeList_manage(&fl, &p, &thresh_idx) == FL_MASK_UPDATE_OUT_OF_ORDER,
        "seq 1 accepted before seq 0");
  CHECK(index_is_nil(fl.heads[index]), "out-of-order packet allocated a Brust");
  CHECK(fl.mask[index].first == 1, "out-of-order packet changed the mask");

  p = make_packet(index, 0);
  CHECK(FreeList_manage(&fl, &p, &thresh_idx) == FL_OK, "seq 0 rejected");

  p = make_packet(index, 2);
  CHECK(FreeList_manage(&fl, &p, &thresh_idx) == FL_MASK_UPDATE_OUT_OF_ORDER,
        "seq 2 accepted with seq 1 missing");
  CHECKF(fl.mask[index].last_update == 0,
         "last_update moved on a rejected packet: %u",
         (unsigned)fl.mask[index].last_update);

  p = make_packet(index, 1);
  CHECK(FreeList_manage(&fl, &p, &thresh_idx) == FL_OK, "seq 1 rejected after seq 0");

  p = make_packet(index, 1);
  CHECK(FreeList_manage(&fl, &p, &thresh_idx) == FL_MASK_UPDATE_OUT_OF_ORDER,
        "duplicate seq 1 accepted");
}

/* ------------------------------------------------------------------------- */
/* 4. FreeList_Remove and reuse                                              */
/* ------------------------------------------------------------------------- */

static void test_remove(void) {
  FreeList_initialize(&fl);
  const uint16_t index = 9;

  DopplerMaskPacket p = make_packet(index, 0);
  CHECK(FreeList_manage(&fl, &p, &thresh_idx) == FL_OK, "remove test: allocate failed");
  CHECK(!index_is_nil(fl.heads[index]), "remove test: no Brust");

  CHECK(FreeList_Remove(&fl, index) == FL_OK, "remove failed");
  CHECK(index_is_nil(fl.heads[index]), "remove left the head set");
  CHECK(FreeList_Remove(&fl, index) == FL_BAD_INPUT,
        "double remove was not rejected");
  CHECK(FreeList_Remove(&fl, RANGE_LEN) == FL_BAD_INPUT,
        "out-of-range remove was not rejected");

  /* Next frame: reset that bin's mask, then re-add it. */
  Mask_initialize(&fl.mask[index]);
  p = make_packet(index, 0);
  CHECK(FreeList_manage(&fl, &p, &thresh_idx) == FL_OK, "re-add after remove failed");
  CHECK(!index_is_nil(fl.heads[index]), "re-add did not allocate");

  uint32_t want[DOPPLER_LEN];
  for (int i = 0; i < DOPPLER_LEN; i++)
    want[i] = p.data[i] >> POWER_SHIFT;
  CHECK(powers_differ(fl.pool.powers[fl.heads[index]], want) == 0,
        "re-add powers mismatch");
}

/* ------------------------------------------------------------------------- */
/* 5. bounds checks                                                          */
/* ------------------------------------------------------------------------- */

static void test_bounds(void) {
  FreeList_initialize(&fl);
  const uint16_t index = 12;

  DopplerMaskPacket p = make_packet(index, 0);
  p.index = RANGE_LEN; /* one past the end */
  CHECK(FreeList_manage(&fl, &p, &thresh_idx) == FL_BAD_INPUT,
        "out-of-range index was accepted");
  CHECK(index_is_nil(fl.heads[index]), "out-of-range index allocated a Brust");
  CHECK(fl.mask[index].first == 1, "out-of-range index touched a mask");

  CHECK(FreeList_add_pow(&fl, RANGE_LEN, p.data) == FL_BAD_INPUT,
        "out-of-range add_pow was accepted");
  CHECK(MaskVal(fl.mask[index], DOPPLER_LEN) == 0,
        "MaskVal out of range should read zero");
}

/* ------------------------------------------------------------------------- */
/* 6. direct allocate errors and pool exhaustion                             */
/* ------------------------------------------------------------------------- */

static void test_pool(void) {
  FreeList_initialize(&fl);

  /* Slot 0 is a real index; only reserved-bit values are nil. */
  CHECK(!index_is_nil(0), "slot 0 must be a valid index");
  CHECK(index_is_nil(IDX_NIL), "IDX_NIL must read as nil");

  uint32_t zero[DOPPLER_LEN] = {0};

  CHECK(FreeList_allocate(&fl, RANGE_LEN, zero) == FL_BAD_INPUT,
        "allocate out of range was accepted");
  CHECK(FreeList_allocate(&fl, 0, zero) == FL_OK, "first allocate failed");
  CHECK(fl.heads[0] == 0, "first allocation did not use slot 0");
  CHECK(FreeList_allocate(&fl, 0, zero) == FL_ALREADY_ALLOCATED,
        "double allocate was accepted");

  for (uint16_t i = 1; i < FREE_LIST_SIZE; i++) {
    int rc = FreeList_allocate(&fl, i, zero);
    CHECKF(rc == FL_OK, "pool allocate %u returned %d", (unsigned)i, rc);
  }
  CHECK(index_is_nil(fl.free), "pool should be empty after FREE_LIST_SIZE allocs");

  /* One more range bin than the pool can hold.  The update must be rejected
   * without touching the mask or allocating a Brust. */
  const uint16_t index = FREE_LIST_SIZE; /* still inside RANGE_LEN */
  DopplerMaskPacket p = make_packet(index, 0);
  CHECK(FreeList_manage(&fl, &p, &thresh_idx) == FL_ERR_SEQ,
        "pool exhaustion was not reported");
  CHECK(index_is_nil(fl.heads[index]),
        "pool exhaustion allocated a Brust anyway");
  CHECK(fl.mask[index].first == 1,
        "mask was mutated although allocation failed");

  /* Free one Brust and retry; the mask was never touched, so no reset. */
  CHECK(FreeList_Remove(&fl, 0) == FL_OK, "pool: remove failed");
  CHECK(FreeList_manage(&fl, &p, &thresh_idx) == FL_OK, "pool: retry after free failed");
  CHECK(!index_is_nil(fl.heads[index]),
        "pool: retry did not allocate a Brust");
}

/* ------------------------------------------------------------------------- */

int main(void) {
  printf("test-library: FreeList / Mask / power accumulation\n");
  printf("POWER_SHIFT=%d RANGE_LEN=%d DOPPLER_LEN=%d TOTAL_RX=%d "
         "FREE_LIST_SIZE=%d\n",
         POWER_SHIFT, RANGE_LEN, DOPPLER_LEN, TOTAL_RX, FREE_LIST_SIZE);

  test_single_range();
  test_multi_range();
  test_out_of_order();
  test_remove();
  test_bounds();
  test_pool();

  printf("\n%d checks, %d failed\n", checks_run, checks_failed);
  printf("%s\n", checks_failed ? "FAIL" : "PASS");
  return checks_failed ? 1 : 0;
}
