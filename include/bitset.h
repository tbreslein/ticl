/* ticl/bitset.h
 * Version: v0.1.0
 *
 * Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

/* USAGE:
 * A bit set for int64_t keys, packed into an array of uint64_t words: the
 * bit at (key - _aligned_min_key) tells whether the key is present.
 * Set-flavored API like ticl/hashset.h, but membership is one bounds
 * check plus one bit test. Blazingly fast for its niche: integer keys
 * within a range that is not insanely sparse (memory cost is one bit per
 * key in range).
 *
 *   TiclBitset bs = {0}; // zero-init is a valid empty set
 *   ticl_bitset_add(&bs, -3, allocator);       // establishes the range
 *   bool member = ticl_bitset_contains(&bs, -3);
 *   bool had = ticl_bitset_remove(&bs, -3);
 *   ticl_bitset_deinit(&bs, allocator);
 *
 * Two ranges: the user range [min_key, min_key + range_len) is what init
 * was asked for and what add_within_bounds checks against; the storage
 * range [_aligned_min_key, _aligned_min_key + _word_count * 64) is what
 * the words actually cover, and contains/remove use it. The user range is
 * always inside the storage range. Key layout invariant: _aligned_min_key
 * is always a multiple of 64, i.e. bit 0 of words[0] represents a
 * 64-aligned key. That keeps every rebase a wholesale move of whole words
 * without shifting bits within a word. Cost: at most 63 unused bits below
 * min_key (and up to 63 above the top key).
 *
 * Two add flavors: add grows the storage to cover the key when needed —
 * realloc to the exact new word count upward (zeroing comes from the
 * realloc contract), realloc + memmove of live words up plus zeroing of
 * the new head words downward — and extends the user range to include the
 * key. On a zero-init set, add establishes a one-word range at the key.
 * add reports allocation failure, leaving the set unchanged on error. If
 * you know your keyset's range upfront, size it with init and use
 * add_within_bounds, which never allocates and returns false for keys
 * outside the user range instead of growing:
 *
 *   ticl_bitset_init(&bs, -128, 256, allocator); // covers [-128, 128)
 *   bool ok = ticl_bitset_add_within_bounds(&bs, 127); // never grows
 *
 * init rounds min_key DOWN to a multiple of 64 and allocates enough words
 * to cover the rounding waste plus cap keys — the waste is the agreed
 * cost of whole-word rebases, never a correctness issue. cap 0 is treated
 * as 1. The range must fit in int64 keys (min_key + cap - 1 <= INT64_MAX)
 * and violations report TiclAllocError_Overflow.
 *
 * Semantics: contains/remove outside the storage range return false,
 * never trap. len counts the present keys, maintained on add/remove.
 * Keys below min_key in the rounding waste are already representable:
 * add sets them without reallocating and extends the user range to cover
 * them.
 */

#ifndef BITSET_HEADER_H
#define BITSET_HEADER_H

#include "allocator.h"
#include <assert.h>
#include <stdint.h>

typedef struct
{
    /// storage words; the bit for (key - _aligned_min_key) lives in
    /// words[off / 64] at bit off % 64
    uint64_t *words;
    /// user contract: the set covers [min_key, min_key + range_len)
    uint64_t range_len;
    /// number of present keys
    uint64_t len;
    /// user contract: bottom of the covered range
    int64_t min_key;

    /// number of allocated words; representable keys = _word_count * 64
    uint64_t _word_count;
    /// key of bit 0 in words[0], always a multiple of 64
    int64_t _aligned_min_key;
} TiclBitset;

typedef struct
{
    uint64_t word;
    uint8_t bit;
} _TiclBitsetPosition;

[[nodiscard]] static inline TiclAllocResult ticl_bitset_init(
    TiclBitset *bs, int64_t min_key, uint64_t cap, TiclAllocator allocator)
{
    // TODO: document that we round min_key DOWN and cap UP to multiples of 64
    assert(bs);
    assert(bs->words == nullptr);
    TiclAllocResult res = {0};

    cap = cap == 0 ? 1 : cap;

    // floor min_key to next smallest multiple of 64 (including negative ones)
    int64_t actual_min = min_key & ~63;

    // number of bits we need to over allocate at the bottom in order for each
    // word to always starts with a multiple of 64
    uint64_t bottom_distance = (uint64_t)min_key - (uint64_t)actual_min;

    // the range the user supplied must fit in int64 keys:
    // min_key + cap - 1 <= INT64_MAX
    if (cap - 1 > (uint64_t)INT64_MAX - (uint64_t)min_key ||
        cap > UINT64_MAX - 63 - bottom_distance) {
        res.err = TiclAllocError_Overflow;
        goto cleanup;
    }

    // now we round up the cap to the next multiple of 64
    uint64_t cap_bits = (bottom_distance + cap + 63) & ~63;
    bs->_word_count = cap_bits / 64;
    res = ticl_alloc_n(allocator, uint64_t, bs->_word_count);
    if (res.err != TiclAllocError_None)
        goto cleanup;

    bs->words = res.ptr;
    bs->_aligned_min_key = actual_min;
    bs->min_key = min_key;
    bs->range_len = cap;
    bs->len = 0;

cleanup:
    return res;
}

static inline void ticl_bitset_deinit(TiclBitset *bs, TiclAllocator allocator)
{
    ticl_free_n(allocator, bs->words, bs->_word_count);
    *bs = (TiclBitset){0};
}

[[nodiscard]] static inline bool ticl_bitset__position_of(
    TiclBitset *bs, int64_t key, _TiclBitsetPosition *out)
{
    // unsigned subtraction is exact when the operands were originally signed
    uint64_t offset = (uint64_t)key - (uint64_t)bs->_aligned_min_key;
    out->word = offset / 64;
    out->bit = offset & 63;
    return out->word < bs->_word_count;
}

[[nodiscard]] static inline TiclAllocResult ticl_bitset_add(
    TiclBitset *bs, int64_t key, TiclAllocator allocator)
{
    TiclAllocResult res = {0};

    if (bs->words == nullptr) {
        res = ticl_bitset_init(bs, key, 1, allocator);
        if (res.err != TiclAllocError_None)
            goto cleanup;
    }

    _TiclBitsetPosition pos = {0};
    bool in_range = ticl_bitset__position_of(bs, key, &pos);

    if (!in_range) {
        int64_t new_actual_min = bs->_aligned_min_key;
        bool grow_downward = key < bs->_aligned_min_key;
        uint64_t added_words;

        if (grow_downward) {
            new_actual_min = key & ~63;
            added_words =
                ((uint64_t)bs->_aligned_min_key - (uint64_t)new_actual_min) /
                64;
        } else {
            // the word to round up to
            uint64_t top_word = ((uint64_t)key & ~(uint64_t)63) + 64;
            uint64_t need_words =
                (top_word - (uint64_t)bs->_aligned_min_key) / 64;
            added_words = need_words - bs->_word_count;
        }

        res = ticl_realloc(allocator, bs->words, bs->_word_count,
            bs->_word_count + added_words);
        if (res.err != TiclAllocError_None)
            goto cleanup;

        bs->words = res.ptr;

        if (grow_downward) {
            memmove(bs->words + added_words, bs->words,
                ticl_calc_size(sizeof(uint64_t), bs->_word_count));
            memset(bs->words, 0, ticl_calc_size(sizeof(uint64_t), added_words));
            bs->_aligned_min_key = new_actual_min;
        }

        bs->_word_count += added_words;
        in_range = ticl_bitset__position_of(bs, key, &pos);
    }
    assert(in_range);

    // extend min_key and range_len so it covers key
    if (key < bs->min_key) {
        bs->range_len += (uint64_t)bs->min_key - (uint64_t)key;
        bs->min_key = key;
    } else {
        uint64_t key_offset = (uint64_t)key - (uint64_t)bs->min_key;
        if (key_offset >= bs->range_len)
            bs->range_len = key_offset + 1;
    }

    uint64_t mask = 1ull << pos.bit;
    bs->len += (bs->words[pos.word] & mask) == 0;
    bs->words[pos.word] |= mask;

cleanup:
    return res;
}

static inline bool ticl_bitset_add_within_bounds(TiclBitset *bs, int64_t key)
{
    uint64_t key_dist = (uint64_t)key - (uint64_t)bs->min_key;
    bool res = bs->range_len > key_dist;
    if (!res)
        goto cleanup;

    _TiclBitsetPosition pos = {0};
    bool in_range = ticl_bitset__position_of(bs, key, &pos);
    if (!in_range)
        goto cleanup;

    uint64_t mask = 1ull << pos.bit;
    bs->len += (bs->words[pos.word] & mask) == 0;
    bs->words[pos.word] |= mask;
    res = true;

cleanup:
    return res;
}

static inline bool ticl_bitset_contains(TiclBitset *bs, int64_t key)
{
    bool res = false;
    _TiclBitsetPosition pos = {0};
    if (!ticl_bitset__position_of(bs, key, &pos)) {
        goto cleanup;
    }
    uint64_t mask = 1ull << pos.bit;
    res = (bs->words[pos.word] & mask) > 0;

cleanup:
    return res;
}

static inline bool ticl_bitset_remove(TiclBitset *bs, int64_t key)
{
    bool res = false;
    _TiclBitsetPosition pos = {0};
    if (!ticl_bitset__position_of(bs, key, &pos)) {
        goto cleanup;
    }
    uint64_t mask = 1ull << pos.bit;
    res = (bs->words[pos.word] & mask) > 0;
    bs->words[pos.word] &= ~mask;
    bs->len -= res;

cleanup:
    return res;
}

#endif
