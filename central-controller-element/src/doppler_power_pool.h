#ifndef TEST_LIBRARY_DOPPLER_POWER_POOL_H
#define TEST_LIBRARY_DOPPLER_POWER_POOL_H

#include <stddef.h>
#include <stdint.h>

/* DopplerMaskPacket lives with the rest of the pipeline types in main.h.
 * The host testbench supplies a plain-C main.h with the same layout. */
#include "main.h"

/* Headroom for the per-range-bin power accumulator.  Each incoming |x|^2 is
 * shifted right before it is added, so the accumulated sum is scaled by
 * 2^-POWER_SHIFT.  The threshold is derived from these same accumulated
 * values, so the scale cancels.  Raise this if the accumulator still
 * overflows. */
#ifndef POWER_SHIFT
#define POWER_SHIFT 1
#endif


// our data
// 2048
// 128 of them
#define RANGE_LEN 2048
#define DOPPLER_LEN 256
#define TOTAL_RX 128
/* Sparse scene: the pool only has to cover the range bins that actually
 * return energy, not the whole range axis. */
#define FREE_LIST_SIZE 1024

/* Brust indices are 16 bit.  A live index is < FREE_LIST_SIZE (1024) and the
 * range axis needs at most 11 bits (RANGE_LEN = 2048), so the top three bits
 * of any live index are always zero.  "No Brust" is marked with those three
 * bits set, which keeps slot 0 a perfectly valid index instead of stealing it
 * the way a NULL pointer would.  Test with index_is_nil(), never "== 0". */
#define IDX_NIL      ((uint16_t)0xE000u)
#define IDX_NIL_MASK ((uint16_t)0xE000u)

#if FREE_LIST_SIZE > 0x2000
#error "FREE_LIST_SIZE leaves no room for IDX_NIL"
#endif

#define TRY(expr) do {			     \
    FlStatus _fl_try_ret_ = (expr);          \
    if (_fl_try_ret_ != FL_OK)               \
        return _fl_try_ret_;                 \
} while (0)

/* HLS pragmas are commented out in this host copy.  When the library moves
 * into the HLS project, uncomment the "#pragma HLS" lines at the loops. */

/* True when idx is the "no Brust" marker.  AND (not equality) so any value
 * with the reserved top bits set is treated as nil. */
static inline int index_is_nil(uint16_t idx) {
  return (idx & IDX_NIL_MASK) != 0;
}




typedef enum {
  FL_OK,
  FL_ERR_SEQ,
  FL_BAD_INPUT,
  FL_ALREADY_ALLOCATED,
  FL_END_DATA,
  FL_MASK_UPDATE_OUT_OF_ORDER,
  FL_THIS_SEQ_COMPLETE,
} FlStatus;

typedef struct {
  uint16_t m;
  uint8_t first;
  uint8_t last_update;
} Mask;


/* The pool keeps its two tables in one struct so they read as a single
 * object, while still being two separate arrays: `next` is the free-list
 * link table and `powers` is the per-slot Doppler matrix.  Keeping them as
 * arrays (not one struct per slot) lets HLS map each table independently. */
typedef struct {
  uint16_t next[FREE_LIST_SIZE]; /* slot -> next slot, or IDX_NIL       */
  uint32_t powers[FREE_LIST_SIZE][DOPPLER_LEN];
} BrustPool;


typedef struct {
  Mask      mask[RANGE_LEN];
  uint16_t  heads[RANGE_LEN]; /* pool slot per range bin, or IDX_NIL */
  uint16_t  free;             /* head of the free list, or IDX_NIL   */
  BrustPool pool;
} FreeList;

/* ------------------------------------------------------------------------- */
/* Library functions                                                         */
/*                                                                           */
/* All of them are static inline and defined here so every translation unit  */
/* inlines them: the host testbench today, the HLS top function later.       */
/* ------------------------------------------------------------------------- */

static inline void Mask_initialize(Mask* m) {
  m->first = 1; // true
}

static inline int MaskVal(Mask m, uint16_t n) {
  if (n >= DOPPLER_LEN) return 0; // out of range reads as "not kept"
  if (m.first) return 0;          // false
  /* One mask bit covers a 16-bin Doppler block, so return that block's bit. */
  uint16_t ballpark = n / 16;
  return (int)(m.m & (1u << ballpark));
}

/* Returns FL_OK if seq is the next sequence this mask expects.  Pure: it does
 * not change the mask, so a caller can reject a packet before mutating state. */
static inline FlStatus Mask_check(const Mask* m, uint8_t seq) {
  if (m->first)
    return (seq == 0) ? FL_OK : FL_MASK_UPDATE_OUT_OF_ORDER;
  return (seq == (uint8_t)(m->last_update + 1))
             ? FL_OK
             : FL_MASK_UPDATE_OUT_OF_ORDER;
}

static inline FlStatus Mask_andop(Mask* m, uint16_t val, uint8_t seq) {
  TRY(Mask_check(m, seq));

  if (m->first) {
    m->m = val;
    m->first = 0; // false
    m->last_update = 0;
  } else {
    m->m = m->m & val;
    m->last_update = seq;
  }

  return FL_OK;
}

static inline FlStatus FreeList_allocate(FreeList* f, uint32_t head_index,
                                    uint32_t powers[DOPPLER_LEN]) {
  if (head_index >= RANGE_LEN) return FL_BAD_INPUT;

  /* Check all failure conditions BEFORE mutating the free list. */
  if (!index_is_nil(f->heads[head_index])) return FL_ALREADY_ALLOCATED;
  if (index_is_nil(f->free))              return FL_ERR_SEQ;

  const uint16_t slot = f->free;
  f->free = f->pool.next[slot];
  f->pool.next[slot] = IDX_NIL;
  for (int i = 0; i < DOPPLER_LEN; i++) {
    // #pragma HLS PIPELINE II=1
    f->pool.powers[slot][i] = powers[i] >> POWER_SHIFT;
  }

  f->heads[head_index] = slot;

  return FL_OK;
}

static inline FlStatus FreeList_add_pow(FreeList* f, uint32_t head_index,
                                   uint32_t powers[DOPPLER_LEN]) {
  if (head_index >= RANGE_LEN) return FL_BAD_INPUT;

  if (index_is_nil(f->heads[head_index])) {
    return FreeList_allocate(f, head_index, powers);
  }

  const uint16_t slot = f->heads[head_index];

  for (int i = 0; i < DOPPLER_LEN; i++) {
    // #pragma HLS PIPELINE II=1
    /* Scale each packet once, same as FreeList_allocate, so every chirp
     * carries equal weight in the sum. */
    f->pool.powers[slot][i] += powers[i] >> POWER_SHIFT;
  }

  return FL_OK;
}

static inline void FreeList_initialize(FreeList* f) {
  f->free = 0;
  for (int i = 0; i < RANGE_LEN; ++i) {
    // #pragma HLS PIPELINE II=1
    f->heads[i] = IDX_NIL;
    Mask_initialize(&f->mask[i]);
  }
  for (int i = 0; i < FREE_LIST_SIZE - 1; i++) {
    // #pragma HLS PIPELINE II=1
    f->pool.next[i] = (uint16_t)(i + 1);
  }
  f->pool.next[FREE_LIST_SIZE - 1] = IDX_NIL;
}

/* Fold one Doppler packet into the pool.  On success, *thresh_index is IDX_NIL
 * unless the 16-range-bin block that contains this packet's index is now
 * complete: every one of its 16 masks has seen all TOTAL_RX sequences (the
 * 128th, i.e. seq == TOTAL_RX-1, is the last one).  When the whole block is
 * full, *thresh_index is the block base ((index/16)*16), i.e. the first range
 * bin of the 16x256 patch that the threshold tile should process next.
 * Otherwise it stays IDX_NIL.  The caller tests it with index_is_nil(). */
static inline FlStatus FreeList_manage(FreeList* f, DopplerMaskPacket* d,
                                        uint16_t* thresh_index) {
  *thresh_index = IDX_NIL;

  if (d->rank == 0xFFFF) return FL_END_DATA;
  if (d->index >= RANGE_LEN) return FL_BAD_INPUT;

  /* Validate everything before mutating: a rejected packet must leave the
   * bin's mask and pool state exactly as they were. */
  TRY(Mask_check(&f->mask[d->index], d->seq));
  if (index_is_nil(f->heads[d->index]) && index_is_nil(f->free))
    return FL_ERR_SEQ;

  TRY(Mask_andop(&f->mask[d->index], d->mask, d->seq));
  TRY(FreeList_add_pow(f, d->index, d->data));

  /* Only the final sequence of a block can complete it. */
  if ((uint8_t)d->seq != (uint8_t)(TOTAL_RX - 1))
    return FL_OK;

  /* Same 16-bin grouping as MaskVal(): bin n belongs to block n / 16, so the
   * block base is just that block number times 16. */
  const uint16_t ballpark = (uint16_t)((uint32_t)d->index / 16u);
  const uint16_t base = (uint16_t)((uint32_t)ballpark * 16u);
  int full = 1;
  for (int i = 0; i < 16; i++) {
#pragma HLS UNROLL
    const Mask* m = &f->mask[base + i];
    if (m->first || m->last_update != (uint8_t)(TOTAL_RX - 1))
      full = 0;
  }
  if (full)
    *thresh_index = base;

  return FL_OK;
}

static inline FlStatus FreeList_Remove(FreeList* f, uint32_t head_index) {
  if (head_index >= RANGE_LEN) return FL_BAD_INPUT;

  const uint16_t slot = f->heads[head_index];
  if (index_is_nil(slot)) return FL_BAD_INPUT;

  f->heads[head_index] = IDX_NIL;
  f->pool.next[slot] = f->free;
  f->free = slot;
  return FL_OK;
}

#endif /* TEST_LIBRARY_DOPPLER_POWER_POOL_H */
