/* ticl/bitset.h
 * Version: v0.1.0
 *
 * Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

/* USAGE:
 * A bit set for int64_t keys, packed into an array of uint64_t words: the
 * bit at (key - min_key) tells whether the key is present. Set-flavored
 * API like ticl/hashset.h, but membership is one bounds check plus one
 * bit test. Blazingly fast for its niche: integer keys within a range that
 * is not insanely sparse (memory cost is one bit per key in range).
 *
 *   TiclBitset bs = {0}; // zero-init is a valid empty set
 *   ticl_bitset_add(&bs, -3, allocator);       // establishes the range
 *   bool member = ticl_bitset_contains(&bs, -3);
 *   bool had = ticl_bitset_remove(&bs, -3);
 *   ticl_bitset_deinit(&bs, allocator);
 *
 * Key layout invariant: min_key is always a multiple of 64, i.e. bit 0 of
 * words[0] represents a 64-aligned key. That keeps every rebase a
 * wholesale move of whole words without shifting bits within a word.
 * Cost: at most 63 unused bits below the smallest key (and 63 above).
 *
 * Two add flavors: add grows the set to cover the key (doubling the word
 * count upward; realloc + memmove of words plus a 64-aligned min_key
 * decrease downward) and reports allocation failure. If you know your
 * keyset's range upfront, size it with init and use add_within_bounds,
 * which never allocates and returns false for out-of-range keys instead
 * of growing:
 *
 *   ticl_bitset_init(&bs, -128, 256, allocator); // covers [-128, 128)
 *   bool ok = ticl_bitset_add_within_bounds(&bs, 127); // never grows
 *
 * init rounds min_key DOWN to a multiple of 64 (and cap up to whole
 * words) — the rounding is the agreed waste, never a correctness issue.
 *
 * Semantics: contains/remove on out-of-range keys return false, never
 * trap. len is the number of present keys, maintained on add/remove.
 */

#ifndef BITSET_HEADER_H
#define BITSET_HEADER_H

#include "allocator.h"
#include <assert.h>
#include <stdint.h>

typedef struct
{
    /// bit (key - min_key) lives in words[off / 64]
    uint64_t *words;
    /// user defined cap to the number of keys in the set
    uint64_t cap;
    /// number of present keys
    uint64_t len;
    /// user defined smallest key in the set
    int64_t min_key;

    /// len of the words array
    uint64_t __len_words;
    /// number of actually representable keys, always a multiple of 64
    uint64_t __actual_cap;
    /// key of bit 0 in words[0], always a multiple of 64
    uint64_t __actual_min_key;
} TiclBitset;

[[nodiscard]] static inline TiclAllocError ticl_bitset_init(
    TiclBitset *bs, int64_t min_key, uint64_t cap, TiclAllocator allocator)
{
    // TODO: document that we round min_key DOWN and cap UP to multiples of 64
    assert(bs);

    if (cap < 64) {
        bs->__actual_cap = 64;
    } else {
        bs->__actual_cap = (cap + 63) & ~63;
    }

    bs->__len_words = bs->__actual_cap / 64;
    TiclAllocResult res = ticl_alloc_n(allocator, uint64_t, bs->__len_words);
    if (res.err != TiclAllocError_None) {
        return res.err;
    }

    bs->words = res.ptr;
    // TODO: replace this with a memset
    for (size_t i = 0; i < bs->__len_words; i++) {
        bs->words[i] = 0;
    }
    bs->__actual_min_key = min_key & ~63;
    bs->min_key = min_key;
    bs->cap = cap;
    bs->len = 0;
}

static inline void ticl_bitset_deinit(TiclBitset *bs, TiclAllocator allocator)
{
    // TODO: free the words array and re-zero the struct
}

[[nodiscard]] static inline TiclAllocError ticl_bitset_add(
    TiclBitset *bs, int64_t key, TiclAllocator allocator)
{
    // TODO: grow to cover the key, then set the bit. On a zero-init set,
    // establish the range at min_key = key rounded down to 64. Key above
    // the range: realloc with a doubled-until-covers word count, zero the
    // new tail. Key below min_key: realloc, memmove live words up by the
    // rebase distance IN WHOLE WORDS, zero the new head words, lower
    // min_key by distance * 64 — the 64-alignment invariant is what makes
    // this a memmove instead of a bit-by-bit shift.
}

static inline bool ticl_bitset_add_within_bounds(TiclBitset *bs, int64_t key)
{
    // TODO: set the bit WITHOUT growing: false when key is outside
    // [min_key, min_key + cap), otherwise set and return true (bump len only
    // if the bit was clear). Never allocates.
}

static inline bool ticl_bitset_contains(TiclBitset *bs, int64_t key)
{
    // TODO: bounds check, then words[off / 64] & (1 << (off % 64));
    // out of range == absent
}

static inline bool ticl_bitset_remove(TiclBitset *bs, int64_t key)
{
    // TODO: bounds check, clear the bit when set (decrement len), return
    // whether it was present. Out of range == absent, never a trap.
}

#endif
