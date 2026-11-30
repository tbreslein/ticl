/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include <stdint.h>

#include "../include/allocator.h"
#include "../include/test.h"

#define TICL_IMAP_V int
#include "../include/intmap.h"

TICL_TEST_CASE(put_get_zero_init)
{
    TiclAllocator a = ticl_allocator_libc_init();
    imap_int m = {0};

    ticl_assert(
        imap_int_get(&m, -3) == nullptr, "get on zero-init map is nullptr");

    ticl_assert_eq(imap_int_put(&m, -3, 42, a).err, TiclAllocError_None,
        "first put establishes the range");
    ticl_assert_eq(m._min_key, -3, "range starts at the first key");
    ticl_assert_eq(m._cap, 8, "initial range covers 8 slots");
    ticl_assert_eq(m.len, 1, "len after first put");

    int *v = imap_int_get(&m, -3);
    ticl_assert(v && *v == 42, "get finds the stored value");
    ticl_assert(
        imap_int_get(&m, 0) == nullptr, "empty slot in range is nullptr");
    ticl_assert(imap_int_get(&m, -4) == nullptr,
        "key below the range is nullptr, no growth on get");

    imap_int_deinit(&m, a);
}

TICL_TEST_CASE(overwrite_keeps_len_and_cap)
{
    TiclAllocator a = ticl_allocator_libc_init();
    imap_int m = {0};

    imap_int_put(&m, -3, 42, a);
    ticl_assert_eq(imap_int_put(&m, -3, 7, a).err, TiclAllocError_None,
        "overwrite succeeds");
    ticl_assert_eq(m.len, 1, "overwrite does not grow len");
    ticl_assert_eq(m._cap, 8, "overwrite does not grow the range");
    int *v = imap_int_get(&m, -3);
    ticl_assert(v && *v == 7, "overwrite replaces the value");

    imap_int_deinit(&m, a);
}

// regression: a put inside the covered range must not reallocate
TICL_TEST_CASE(in_bounds_put_never_grows)
{
    TiclAllocator a = ticl_allocator_libc_init();
    imap_int m = {0};
    ticl_assert_eq(
        imap_int_init(&m, -100, 200, a).err, TiclAllocError_None, "init");

    int64_t keys[] = {0, -100, 99, -57, 42};
    int grew = 0;
    for (uint64_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
        imap_int_put(&m, keys[i], (int)i, a);
        if (m._cap != 200 || m._min_key != -100)
            grew++;
    }
    ticl_assert_eq(grew, 0, "in-bounds puts never touch cap or min_key");
    ticl_assert_eq(m.len, 5, "len after five in-bounds puts");

    imap_int_deinit(&m, a);
}

TICL_TEST_CASE(grow_upward_keeps_entries)
{
    TiclAllocator a = ticl_allocator_libc_init();
    imap_int m = {0};

    imap_int_put(&m, 0, 100, a);
    imap_int_put(&m, 7, 107, a);
    ticl_assert_eq(imap_int_put(&m, 100, 200, a).err, TiclAllocError_None,
        "put above the range grows");

    ticl_assert_eq(m._min_key, 0, "min_key is stable on upward growth");
    ticl_assert_eq(m._cap, 101, "range grows to the exact span");
    ticl_assert_eq(m.len, 3, "len after upward growth");

    int *v = imap_int_get(&m, 0);
    ticl_assert(v && *v == 100, "first entry survives growth");
    v = imap_int_get(&m, 7);
    ticl_assert(v && *v == 107, "tail entry survives growth");
    v = imap_int_get(&m, 100);
    ticl_assert(v && *v == 200, "new key reachable");
    ticl_assert(
        imap_int_get(&m, 50) == nullptr, "slots added by growth are empty");

    imap_int_deinit(&m, a);
}

// exercises the memmove rebase: live slots move up by the grow distance
TICL_TEST_CASE(grow_downward_rebases)
{
    TiclAllocator a = ticl_allocator_libc_init();
    imap_int m = {0};

    imap_int_put(&m, 0, 1, a);
    imap_int_put(&m, 8, 2, a); // grows up to [0, 9) first
    ticl_assert_eq(imap_int_put(&m, -16, 3, a).err, TiclAllocError_None,
        "put below min_key grows downward");

    ticl_assert_eq(m._min_key, -16, "min_key lowered to the new key");
    ticl_assert_eq(m._cap, 25, "span covers [-16, 8]");
    ticl_assert_eq(m.len, 3, "len after downward growth");

    int *v = imap_int_get(&m, 0);
    ticl_assert(v && *v == 1, "entry survives the rebase");
    v = imap_int_get(&m, 8);
    ticl_assert(v && *v == 2, "tail entry survives the rebase");
    v = imap_int_get(&m, -16);
    ticl_assert(v && *v == 3, "new key reachable");
    ticl_assert(
        imap_int_get(&m, -8) == nullptr, "slots added at the head are empty");

    imap_int_deinit(&m, a);
}

TICL_TEST_CASE(put_within_bounds_edges)
{
    TiclAllocator a = ticl_allocator_libc_init();
    imap_int m = {0};
    imap_int_init(&m, -100, 200, a); // covers [-100, 100)

    ticl_assert(
        imap_int_put_within_bounds(&m, -100, 1), "lowest covered key accepted");
    ticl_assert(
        imap_int_put_within_bounds(&m, 99, 2), "top covered key accepted");
    ticl_assert(!imap_int_put_within_bounds(&m, -101, 3),
        "one below the range rejected");
    ticl_assert(!imap_int_put_within_bounds(&m, 100, 4),
        "one above the range rejected");
    ticl_assert_eq(m.len, 2, "only the in-bounds puts counted");
    ticl_assert_eq(m._cap, 200, "rejected puts do not grow");

    imap_int_deinit(&m, a);
}

TICL_TEST_CASE(remove_basics)
{
    TiclAllocator a = ticl_allocator_libc_init();
    imap_int m = {0};

    ticl_assert(!imap_int_remove(&m, 7), "remove on empty map is false");

    imap_int_put(&m, 1, 10, a);
    imap_int_put(&m, 2, 20, a);
    imap_int_put(&m, 3, 30, a);

    ticl_assert(imap_int_remove(&m, 2), "remove existing key is true");
    ticl_assert_eq(m.len, 2, "len after remove");
    ticl_assert(imap_int_get(&m, 2) == nullptr, "removed key is gone");
    ticl_assert(
        !imap_int_remove(&m, 2), "removing the same key twice is false");
    ticl_assert(
        imap_int_remove(&m, 1000) == false, "remove out of range is false");

    int *v = imap_int_get(&m, 1);
    ticl_assert(v && *v == 10, "neighbor survives remove");
    v = imap_int_get(&m, 3);
    ticl_assert(v && *v == 30, "other neighbor survives remove");
    ticl_assert_eq(m._cap, 8, "remove never shrinks the range");

    imap_int_deinit(&m, a);
}

// regression: keys at the int64 extremes must not overflow the index math
TICL_TEST_CASE(extreme_keys_are_clean_misses)
{
    TiclAllocator a = ticl_allocator_libc_init();
    imap_int m = {0};
    imap_int_init(&m, 0, 8, a);

    ticl_assert(imap_int_get(&m, INT64_MIN) == nullptr,
        "get(INT64_MIN) is a clean miss");
    ticl_assert(imap_int_get(&m, INT64_MAX) == nullptr,
        "get(INT64_MAX) is a clean miss");
    ticl_assert(
        !imap_int_remove(&m, INT64_MIN), "remove(INT64_MIN) is a clean miss");
    ticl_assert(!imap_int_put_within_bounds(&m, INT64_MAX, 1),
        "put_within_bounds(INT64_MAX) is a clean miss");

    imap_int_deinit(&m, a);
}

TICL_TEST_CASE(deinit_allows_reuse)
{
    TiclAllocator a = ticl_allocator_libc_init();
    imap_int m = {0};

    imap_int_put(&m, 1, 10, a);
    imap_int_deinit(&m, a);
    ticl_assert(
        !m._entries && m._cap == 0 && m.len == 0, "deinit resets the map");

    imap_int_put(&m, 2, 20, a);
    int *v = imap_int_get(&m, 2);
    ticl_assert(v && *v == 20, "map reusable after deinit");

    imap_int_deinit(&m, a);
}

// differential test: pseudo-random put/get/remove against a reference
// model, with keys spanning zero so puts grow and rebase the range in both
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
    imap_int m = {0};
    int present[KEY_SPACE] = {0};
    int values[KEY_SPACE] = {0};
    int mismatches = 0;

    for (int op = 0; op < OPS; op++) {
        int k = (int)(rng() % KEY_SPACE) - 256;
        int idx = k + 256;
        if (rng() % 3 == 2) {
            int had = present[idx];
            present[idx] = 0;
            if (imap_int_remove(&m, k) != (bool)had)
                mismatches++;
        } else {
            int val = (int)(rng() % 1000);
            present[idx] = 1;
            values[idx] = val;
            if (imap_int_put(&m, k, val, a).err != TiclAllocError_None)
                mismatches++;
        }

        int model_len = 0;
        for (int i = 0; i < KEY_SPACE; i++)
            model_len += present[i];
        if ((int)m.len != model_len)
            mismatches++;
    }

    for (int k = -256; k < 256; k++) {
        int *v = imap_int_get(&m, k);
        if (present[k + 256] != (v != nullptr))
            mismatches++;
        else if (v && *v != values[k + 256])
            mismatches++;
    }

    ticl_assert_eq(
        mismatches, 0, "50k pseudo-random ops match the model exactly");

    imap_int_deinit(&m, a);
}

TICL_TEST_SUITE(intmap)
{
    TICL_RUN_TEST_CASE(put_get_zero_init);
    TICL_RUN_TEST_CASE(overwrite_keeps_len_and_cap);
    TICL_RUN_TEST_CASE(in_bounds_put_never_grows);
    TICL_RUN_TEST_CASE(grow_upward_keeps_entries);
    TICL_RUN_TEST_CASE(grow_downward_rebases);
    TICL_RUN_TEST_CASE(put_within_bounds_edges);
    TICL_RUN_TEST_CASE(remove_basics);
    TICL_RUN_TEST_CASE(extreme_keys_are_clean_misses);
    TICL_RUN_TEST_CASE(deinit_allows_reuse);
    TICL_RUN_TEST_CASE(differential_against_model);
}
