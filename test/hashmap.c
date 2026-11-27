/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include <stdint.h>

#include "../include/allocator.h"
#include "../include/test.h"

[[maybe_unused]] static uint64_t hash_int(int k)
{
    return (uint64_t)k * 2654435769u;
}
#define TICL_HMAP_K int
#define TICL_HMAP_V int
#define TICL_HMAP_HASH hash_int
#include "../include/hashmap.h"

// collision-heavy: every key lands in one of 4 home slots, forcing long
// probe runs
static uint64_t hash_collide(int k) { return (uint64_t)k & 3; }
#define TICL_HMAP_K int
#define TICL_HMAP_V int
#define TICL_HMAP_HASH hash_collide
#define TICL_HMAP_NAME hmap_collide
#include "../include/hashmap.h"

// every key hashes to slot 7; with cap 8 the cluster wraps the array end
static uint64_t hash_home7(int k)
{
    (void)k;
    return 7;
}
#define TICL_HMAP_K int
#define TICL_HMAP_V int
#define TICL_HMAP_HASH hash_home7
#define TICL_HMAP_NAME hmap_home7
#include "../include/hashmap.h"

TICL_TEST_CASE(put_get_overwrite)
{
    TiclAllocator a = ticl_allocator_libc_init();
    hmap_int_int m = {0};

    ticl_assert_eq(
        hmap_int_int_get(&m, 42), nullptr, "get on zero-init map returns null");

    ticl_assert_eq(hmap_int_int_put(&m, 42, 9000, a).err, TiclAllocError_None,
        "put on zero-init map allocates lazily");
    ticl_assert_eq(m.len, 1, "len after first put");
    int *v = hmap_int_int_get(&m, 42);
    ticl_assert(v != nullptr && *v == 9000, "get returns the stored value");

    ticl_assert_eq(hmap_int_int_put(&m, 42, 1, a).err, TiclAllocError_None,
        "overwrite put");
    ticl_assert_eq(m.len, 1, "overwrite does not grow len");
    v = hmap_int_int_get(&m, 42);
    ticl_assert(v != nullptr && *v == 1, "get returns the new value");

    hmap_int_int_deinit(&m, a);
}

TICL_TEST_CASE(grow_keeps_all_entries)
{
    TiclAllocator a = ticl_allocator_libc_init();
    hmap_int_int m = {0};

    int put_errors = 0;
    for (int i = 0; i < 1000; i++) {
        if (hmap_int_int_put(&m, i, i * 2, a).err != TiclAllocError_None)
            put_errors++;
    }
    ticl_assert_eq(put_errors, 0, "1000 puts (several grows) all succeed");
    ticl_assert_eq(m.len, 1000, "len after 1000 puts");

    int wrong = 0;
    for (int i = 0; i < 1000; i++) {
        int *v = hmap_int_int_get(&m, i);
        if (!v || *v != i * 2)
            wrong++;
    }
    ticl_assert_eq(wrong, 0, "all 1000 entries survive rehashing");

    hmap_int_int_deinit(&m, a);
}

TICL_TEST_CASE(remove_basics)
{
    TiclAllocator a = ticl_allocator_libc_init();
    hmap_int_int m = {0};

    ticl_assert(!hmap_int_int_remove(&m, 7), "remove on empty map is false");

    hmap_int_int_put(&m, 1, 10, a);
    hmap_int_int_put(&m, 2, 20, a);
    hmap_int_int_put(&m, 3, 30, a);

    ticl_assert(hmap_int_int_remove(&m, 2), "remove existing key is true");
    ticl_assert_eq(m.len, 2, "len after remove");
    ticl_assert_eq(hmap_int_int_get(&m, 2), nullptr, "removed key is gone");
    ticl_assert(
        !hmap_int_int_remove(&m, 2), "removing the same key twice is false");

    int *v = hmap_int_int_get(&m, 1);
    ticl_assert(v && *v == 10, "neighbor survives remove");
    v = hmap_int_int_get(&m, 3);
    ticl_assert(v && *v == 30, "other neighbor survives remove");

    hmap_int_int_deinit(&m, a);
}

// regression: removing the head or middle of a probe cluster must shift the
// tail back so the survivors stay reachable
TICL_TEST_CASE(remove_shifts_cluster)
{
    TiclAllocator a = ticl_allocator_libc_init();
    hmap_collide m = {0};

    // hash_collide sends all of these to home slot 0 -> slots 0,1,2,3
    hmap_collide_put(&m, 4, 40, a);
    hmap_collide_put(&m, 8, 80, a);
    hmap_collide_put(&m, 12, 120, a);
    hmap_collide_put(&m, 16, 160, a);

    ticl_assert(hmap_collide_remove(&m, 4), "remove cluster head");
    int missing = 0;
    if (!hmap_collide_get(&m, 8))
        missing++;
    if (!hmap_collide_get(&m, 12))
        missing++;
    if (!hmap_collide_get(&m, 16))
        missing++;
    ticl_assert_eq(missing, 0, "cluster tail reachable after head removal");
    ticl_assert_eq(m.len, 3, "len after head removal");

    ticl_assert(hmap_collide_remove(&m, 12), "remove cluster middle");
    int *v = hmap_collide_get(&m, 8);
    ticl_assert(v && *v == 80, "front survivor reachable");
    v = hmap_collide_get(&m, 16);
    ticl_assert(v && *v == 160, "tail survivor reachable");
    ticl_assert_eq(m.len, 2, "len after middle removal");

    hmap_collide_deinit(&m, a);
}

// regression: backward-shift must handle a cluster that wraps the end of
// the entries array (keys 7, 15, 23 all hash to slot 7 -> slots 7, 0, 1)
TICL_TEST_CASE(remove_shifts_wraparound)
{
    TiclAllocator a = ticl_allocator_libc_init();
    hmap_home7 m = {0};
    ticl_assert_eq(
        hmap_home7_init(&m, 8, a).err, TiclAllocError_None, "init cap 8");

    hmap_home7_put(&m, 7, 70, a);
    hmap_home7_put(&m, 15, 150, a);
    hmap_home7_put(&m, 23, 230, a);

    ticl_assert(hmap_home7_remove(&m, 7), "remove the wrapped cluster head");
    int *v = hmap_home7_get(&m, 15);
    ticl_assert(v && *v == 150, "first wrapped survivor reachable");
    v = hmap_home7_get(&m, 23);
    ticl_assert(v && *v == 230, "second wrapped survivor reachable");
    ticl_assert_eq(m.len, 2, "len after wrapped removal");

    hmap_home7_deinit(&m, a);
}

TICL_TEST_CASE(init_capacity_rounding)
{
    TiclAllocator a = ticl_allocator_libc_init();

    struct
    {
        uint64_t in, want;
    } cases[] = {{0, 8}, {1, 8}, {2, 8}, {3, 8}, {5, 8}, {9, 16}, {16, 16}};
    int wrong = 0;
    for (uint64_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        hmap_int_int m = {0};
        if (hmap_int_int_init(&m, cases[i].in, a).err != TiclAllocError_None ||
            m._cap != cases[i].want)
            wrong++;
        hmap_int_int_deinit(&m, a);
    }
    ticl_assert_eq(wrong, 0, "init rounds capacity up to a power of two");

    hmap_int_int m = {0};
    ticl_assert_eq(hmap_int_int_init(&m, UINT64_MAX, a).err,
        TiclAllocError_Overflow, "init overflows gracefully");
}

TICL_TEST_CASE(deinit_allows_reuse)
{
    TiclAllocator a = ticl_allocator_libc_init();
    hmap_int_int m = {0};

    hmap_int_int_put(&m, 1, 10, a);
    hmap_int_int_deinit(&m, a);
    ticl_assert(
        !m._entries && m._cap == 0 && m.len == 0, "deinit resets the map");

    hmap_int_int_put(&m, 2, 20, a);
    int *v = hmap_int_int_get(&m, 2);
    ticl_assert(v && *v == 20, "map reusable after deinit");

    hmap_int_int_deinit(&m, a);
}

// differential test: pseudo-random put/get/remove against a reference
// model, using the collision-heavy hash to maximize cluster shifting and
// wraparound.
//
// This may not be a fuzzer, but the trade-off is that coverage is fixed:
// sequences beyond op 50000 or under other seeds are never explored.
// To widen coverage, add a loop over several fixed seeds (and print the seed
// in the failure message), or widen KEY_SPACE in a second pass.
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
        KEY_SPACE = 512,
        OPS = 50000
    };

    TiclAllocator a = ticl_allocator_libc_init();
    hmap_collide m = {0};
    int present[KEY_SPACE] = {0};
    int vals[KEY_SPACE] = {0};
    int mismatches = 0;

    for (int op = 0; op < OPS; op++) {
        int k = (int)(rng() % KEY_SPACE);
        if (rng() % 3 == 2) {
            int had = present[k];
            present[k] = 0;
            if (hmap_collide_remove(&m, k) != (bool)had)
                mismatches++;
        } else {
            int v = (int)rng();
            present[k] = 1;
            vals[k] = v;
            if (hmap_collide_put(&m, k, v, a).err != TiclAllocError_None)
                mismatches++;
        }

        int model_len = 0;
        for (int i = 0; i < KEY_SPACE; i++)
            model_len += present[i];
        if ((int)m.len != model_len)
            mismatches++;
    }

    for (int k = 0; k < KEY_SPACE; k++) {
        int *v = hmap_collide_get(&m, k);
        if ((v != nullptr) != present[k] || (v && *v != vals[k]))
            mismatches++;
    }

    ticl_assert_eq(
        mismatches, 0, "50k pseudo-random ops match the model exactly");

    hmap_collide_deinit(&m, a);
}

TICL_TEST_SUITE(hashmap)
{
    TICL_RUN_TEST_CASE(put_get_overwrite);
    TICL_RUN_TEST_CASE(grow_keeps_all_entries);
    TICL_RUN_TEST_CASE(remove_basics);
    TICL_RUN_TEST_CASE(remove_shifts_cluster);
    TICL_RUN_TEST_CASE(remove_shifts_wraparound);
    TICL_RUN_TEST_CASE(init_capacity_rounding);
    TICL_RUN_TEST_CASE(deinit_allows_reuse);
    TICL_RUN_TEST_CASE(differential_against_model);
}
