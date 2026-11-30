/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include <stdint.h>

#include "../include/allocator.h"
#include "../include/test.h"

#include "../include/bitset.h"

TICL_TEST_CASE(init_basics)
{
    TiclAllocator a = ticl_allocator_libc_init();
    TiclBitset bs = {0};

    ticl_assert_eq(
        ticl_bitset_init(&bs, -100, 100, a).err, TiclAllocError_None, "init");
    ticl_assert_eq(bs._aligned_min_key, -128, "min_key rounded down to 64");
    ticl_assert_eq(bs._word_count, 2, "waste plus cap rounds up to words");
    ticl_assert_eq(bs.range_len, 100, "user cap is stored unrounded");
    ticl_assert_eq(bs.min_key, -100, "user min_key is stored unrounded");
    ticl_assert_eq(bs.len, 0, "init starts empty");
    ticl_bitset_deinit(&bs, a);

    // regression: the downward rounding waste must be covered by storage;
    // user range [-1, 63) needs two words, not one
    ticl_assert_eq(
        ticl_bitset_init(&bs, -1, 64, a).err, TiclAllocError_None, "init");
    ticl_assert_eq(bs._word_count, 2, "waste of 63 bits needs a second word");
    ticl_assert(ticl_bitset_add(&bs, 62, a).err == TiclAllocError_None &&
                    ticl_bitset_contains(&bs, 62),
        "top key of the user range is storable");
    ticl_bitset_deinit(&bs, a);

    ticl_assert_eq(ticl_bitset_init(&bs, 0, 0, a).err, TiclAllocError_None,
        "cap 0 is treated as 1");
    ticl_assert_eq(bs.range_len, 1, "clamped range_len");
    ticl_assert_eq(bs._word_count, 1, "clamped to one word");
    ticl_bitset_deinit(&bs, a);

    ticl_assert_eq(ticl_bitset_init(&bs, INT64_MAX - 5, 10, a).err,
        TiclAllocError_Overflow, "range past INT64_MAX overflows cleanly");
    ticl_assert_eq(ticl_bitset_init(&bs, 0, UINT64_MAX - 10, a).err,
        TiclAllocError_Overflow, "absurd cap overflows cleanly");
}

TICL_TEST_CASE(add_contains_zero_init)
{
    TiclAllocator a = ticl_allocator_libc_init();
    TiclBitset bs = {0};

    ticl_assert(
        !ticl_bitset_contains(&bs, -3), "contains on zero-init set is false");

    ticl_assert_eq(ticl_bitset_add(&bs, -3, a).err, TiclAllocError_None,
        "add allocates lazily");
    ticl_assert_eq(bs._aligned_min_key, -64, "range starts at aligned key");
    ticl_assert_eq(bs._word_count, 1, "one word established");
    ticl_assert_eq(bs.len, 1, "len after first add");
    ticl_assert(ticl_bitset_contains(&bs, -3), "added key is present");

    ticl_assert_eq(ticl_bitset_add(&bs, -3, a).err, TiclAllocError_None,
        "re-adding is a no-op");
    ticl_assert_eq(bs.len, 1, "re-add does not grow len");

    ticl_bitset_deinit(&bs, a);
}

TICL_TEST_CASE(add_same_word)
{
    TiclAllocator a = ticl_allocator_libc_init();
    TiclBitset bs = {0};

    ticl_assert_eq(
        ticl_bitset_add(&bs, 0, a).err, TiclAllocError_None, "add succeeds");
    ticl_assert_eq(
        ticl_bitset_add(&bs, 1, a).err, TiclAllocError_None, "add succeeds");
    ticl_assert_eq(
        ticl_bitset_add(&bs, 63, a).err, TiclAllocError_None, "add succeeds");
    ticl_assert(ticl_bitset_contains(&bs, 0), "first bit of the word");
    ticl_assert(ticl_bitset_contains(&bs, 1), "second bit of the word");
    ticl_assert(ticl_bitset_contains(&bs, 63), "last bit of the word");
    ticl_assert_eq(bs.len, 3, "three members in one word");
    ticl_assert_eq(bs._word_count, 1, "no growth within the word");

    ticl_bitset_deinit(&bs, a);
}

TICL_TEST_CASE(grow_upward_keeps_members)
{
    TiclAllocator a = ticl_allocator_libc_init();
    TiclBitset bs = {0};

    ticl_assert_eq(
        ticl_bitset_add(&bs, 0, a).err, TiclAllocError_None, "add succeeds");
    ticl_assert_eq(
        ticl_bitset_add(&bs, 63, a).err, TiclAllocError_None, "add succeeds");
    ticl_assert_eq(ticl_bitset_add(&bs, 100, a).err, TiclAllocError_None,
        "add above the range grows");

    ticl_assert_eq(bs._word_count, 2, "grew by exactly one word");
    ticl_assert_eq(bs._aligned_min_key, 0, "aligned min stable upward");
    ticl_assert(ticl_bitset_contains(&bs, 0), "first member survives");
    ticl_assert(ticl_bitset_contains(&bs, 63), "tail member survives");
    ticl_assert(ticl_bitset_contains(&bs, 100), "new key reachable");
    ticl_assert(!ticl_bitset_contains(&bs, 70), "grown tail words are zero");
    ticl_assert_eq(bs.len, 3, "len after upward growth");
    ticl_assert_eq(bs.range_len, 101, "user range extended to the key");

    ticl_bitset_deinit(&bs, a);
}

// regression: the rebase must shift live words up AND lower
// _aligned_min_key; survivors and the new key must stay reachable and the
// new head words must not contain phantom members
TICL_TEST_CASE(grow_downward_rebases)
{
    TiclAllocator a = ticl_allocator_libc_init();
    TiclBitset bs = {0};

    ticl_assert_eq(
        ticl_bitset_add(&bs, -5, a).err, TiclAllocError_None, "add succeeds");
    ticl_assert_eq(
        ticl_bitset_add(&bs, 3, a).err, TiclAllocError_None, "add succeeds");
    ticl_assert_eq(
        ticl_bitset_add(&bs, 100, a).err, TiclAllocError_None, "add succeeds");
    ticl_assert_eq(ticl_bitset_add(&bs, -1000, a).err, TiclAllocError_None,
        "add below the range grows downward");

    ticl_assert_eq(bs._aligned_min_key, -1024, "aligned min lowered");
    ticl_assert(ticl_bitset_contains(&bs, -1000), "new key reachable");
    ticl_assert(ticl_bitset_contains(&bs, -5), "survivor reachable");
    ticl_assert(ticl_bitset_contains(&bs, 3), "other survivor reachable");
    ticl_assert(ticl_bitset_contains(&bs, 100), "tail survivor reachable");
    ticl_assert(
        !ticl_bitset_contains(&bs, -500), "head words contain no phantom");
    ticl_assert_eq(bs.len, 4, "len after downward growth");
    ticl_assert_eq(bs.min_key, -1000, "user min_key lowered to the key");
    ticl_assert_eq(bs.range_len, 1101, "user range extended to [-1000, 101)");

    ticl_bitset_deinit(&bs, a);
}

// a key in the rounding waste is already representable: add must set its
// bit without reallocating, and extend the user range to cover it
TICL_TEST_CASE(waste_key_needs_no_growth)
{
    TiclAllocator a = ticl_allocator_libc_init();
    TiclBitset bs = {0};
    ticl_assert_eq(ticl_bitset_init(&bs, -100, 100, a).err, TiclAllocError_None,
        "init"); // storage [-128, 0), user [-100, 0)

    ticl_assert(!ticl_bitset_contains(&bs, -120), "waste key starts absent");
    ticl_assert_eq(ticl_bitset_add(&bs, -120, a).err, TiclAllocError_None,
        "waste key add succeeds");
    ticl_assert_eq(bs._word_count, 2, "no realloc for a waste key");
    ticl_assert(ticl_bitset_contains(&bs, -120), "waste key present");
    ticl_assert_eq(bs.min_key, -120, "user range absorbed the key");
    ticl_assert_eq(bs.range_len, 120, "range_len extended");

    ticl_bitset_deinit(&bs, a);
}

TICL_TEST_CASE(add_within_bounds_edges)
{
    TiclAllocator a = ticl_allocator_libc_init();
    TiclBitset bs = {0};
    ticl_assert_eq(ticl_bitset_init(&bs, -128, 256, a).err, TiclAllocError_None,
        "init"); // covers [-128, 128)

    ticl_assert(ticl_bitset_add_within_bounds(&bs, -128), "lowest covered key");
    ticl_assert(ticl_bitset_add_within_bounds(&bs, 127), "top covered key");
    ticl_assert(
        !ticl_bitset_add_within_bounds(&bs, -129), "one below rejected");
    ticl_assert(!ticl_bitset_add_within_bounds(&bs, 128), "one above rejected");
    ticl_assert_eq(bs.len, 2, "only accepted adds counted");
    ticl_assert_eq(bs._word_count, 4, "rejected adds never grow");

    ticl_bitset_deinit(&bs, a);
}

TICL_TEST_CASE(remove_basics)
{
    TiclAllocator a = ticl_allocator_libc_init();
    TiclBitset bs = {0};

    ticl_assert(!ticl_bitset_remove(&bs, 7), "remove on empty set is false");

    ticl_assert_eq(
        ticl_bitset_add(&bs, 1, a).err, TiclAllocError_None, "add succeeds");
    ticl_assert_eq(
        ticl_bitset_add(&bs, 2, a).err, TiclAllocError_None, "add succeeds");
    ticl_assert_eq(
        ticl_bitset_add(&bs, 3, a).err, TiclAllocError_None, "add succeeds");

    ticl_assert(ticl_bitset_remove(&bs, 2), "remove existing key is true");
    ticl_assert_eq(bs.len, 2, "len after remove");
    ticl_assert(!ticl_bitset_contains(&bs, 2), "removed key is gone");
    ticl_assert(!ticl_bitset_remove(&bs, 2), "removing twice is false");
    ticl_assert(!ticl_bitset_remove(&bs, 1000), "remove out of range is false");

    ticl_assert(ticl_bitset_contains(&bs, 1), "neighbor survives remove");
    ticl_assert(ticl_bitset_contains(&bs, 3), "other neighbor survives");
    ticl_assert_eq(bs._word_count, 1, "remove never shrinks storage");

    ticl_bitset_deinit(&bs, a);
}

// regression: keys at the int64 extremes must not overflow the index math
TICL_TEST_CASE(extreme_keys_are_clean_misses)
{
    TiclAllocator a = ticl_allocator_libc_init();
    TiclBitset bs = {0};
    ticl_assert_eq(ticl_bitset_init(&bs, 0, 64, a).err, TiclAllocError_None,
        "init succeeds");

    ticl_assert(!ticl_bitset_contains(&bs, INT64_MIN), "INT64_MIN clean miss");
    ticl_assert(!ticl_bitset_contains(&bs, INT64_MAX), "INT64_MAX clean miss");
    ticl_assert(!ticl_bitset_remove(&bs, INT64_MIN), "remove INT64_MIN clean");
    ticl_assert(!ticl_bitset_add_within_bounds(&bs, INT64_MAX),
        "add_within_bounds INT64_MAX clean");

    ticl_bitset_deinit(&bs, a);
}

TICL_TEST_CASE(deinit_allows_reuse)
{
    TiclAllocator a = ticl_allocator_libc_init();
    TiclBitset bs = {0};

    ticl_assert_eq(
        ticl_bitset_add(&bs, 1, a).err, TiclAllocError_None, "add succeeds");
    ticl_bitset_deinit(&bs, a);
    ticl_assert(
        !bs.words && bs._word_count == 0 && bs.len == 0, "deinit resets");

    ticl_assert_eq(
        ticl_bitset_add(&bs, 2, a).err, TiclAllocError_None, "add succeeds");
    ticl_assert(ticl_bitset_contains(&bs, 2), "set reusable after deinit");

    ticl_bitset_deinit(&bs, a);
}

// differential test: pseudo-random add/contains/remove against a reference
// model, with keys spanning zero so adds grow and rebase the range in both
// directions.
//
// NOT a fuzzer: xorshift64 with a fixed seed replays the exact same
// operation sequence on every run, by design. Determinism means a failure
// in CI reproduces bit-for-bit everywhere, forever. The trade-off is that
// coverage is fixed: sequences beyond op 50000 or under other seeds are
// never explored. To widen coverage, loop over several fixed seeds (and
// print the seed in the failure message).
static uint64_t rng_state = 0x123456789ABCDEFull;
static uint64_t rng(void)
{ // xorshift64
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 7;
    rng_state ^= rng_state << 17;
    return rng_state;
}

TICL_TEST_CASE(differential_against_model)
{
    enum
    {
        KEY_SPACE = 512, // keys in [-256, 256)
        OPS = 50000
    };

    TiclAllocator a = ticl_allocator_libc_init();
    TiclBitset bs = {0};
    int present[KEY_SPACE] = {0};
    int mismatches = 0;

    for (int op = 0; op < OPS; op++) {
        int k = (int)(rng() % KEY_SPACE) - 256;
        if (rng() % 3 == 2) {
            int had = present[k + 256];
            present[k + 256] = 0;
            if (ticl_bitset_remove(&bs, k) != (bool)had)
                mismatches++;
        } else {
            present[k + 256] = 1;
            if (ticl_bitset_add(&bs, k, a).err != TiclAllocError_None)
                mismatches++;
        }

        int model_len = 0;
        for (int i = 0; i < KEY_SPACE; i++)
            model_len += present[i];
        if ((int)bs.len != model_len)
            mismatches++;
    }

    for (int k = -256; k < 256; k++) {
        if ((int)ticl_bitset_contains(&bs, k) != present[k + 256])
            mismatches++;
    }

    ticl_assert_eq(
        mismatches, 0, "50k pseudo-random ops match the model exactly");

    ticl_bitset_deinit(&bs, a);
}

TICL_TEST_SUITE(bitset)
{
    TICL_RUN_TEST_CASE(init_basics);
    TICL_RUN_TEST_CASE(add_contains_zero_init);
    TICL_RUN_TEST_CASE(add_same_word);
    TICL_RUN_TEST_CASE(grow_upward_keeps_members);
    TICL_RUN_TEST_CASE(grow_downward_rebases);
    TICL_RUN_TEST_CASE(waste_key_needs_no_growth);
    TICL_RUN_TEST_CASE(add_within_bounds_edges);
    TICL_RUN_TEST_CASE(remove_basics);
    TICL_RUN_TEST_CASE(extreme_keys_are_clean_misses);
    TICL_RUN_TEST_CASE(deinit_allows_reuse);
    TICL_RUN_TEST_CASE(differential_against_model);
}
