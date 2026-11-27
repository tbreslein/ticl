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
#define TICL_HSET_K int
#define TICL_HSET_HASH hash_int
#include "../include/hashset.h"

// collision-heavy: every key lands in one of 4 home slots, forcing long
// probe runs
static uint64_t hash_collide(int k) { return (uint64_t)k & 3; }
#define TICL_HSET_K int
#define TICL_HSET_HASH hash_collide
#define TICL_HSET_NAME hset_collide
#include "../include/hashset.h"

// every key hashes to slot 7; with cap 8 the cluster wraps the array end
static uint64_t hash_home7(int k)
{
    (void)k;
    return 7;
}
#define TICL_HSET_K int
#define TICL_HSET_HASH hash_home7
#define TICL_HSET_NAME hset_home7
#include "../include/hashset.h"

TICL_TEST_CASE(add_contains_readd)
{
    TiclAllocator a = ticl_allocator_libc_init();
    hset_int s = {0};

    ticl_assert(
        !hset_int_contains(&s, 42), "contains on zero-init set is false");

    ticl_assert_eq(hset_int_add(&s, 42, a).err, TiclAllocError_None,
        "add on zero-init set allocates lazily");
    ticl_assert_eq(s.len, 1, "len after first add");
    ticl_assert(hset_int_contains(&s, 42), "contains finds the added key");

    ticl_assert_eq(hset_int_add(&s, 42, a).err, TiclAllocError_None,
        "re-adding is a no-op");
    ticl_assert_eq(s.len, 1, "re-add does not grow len");

    hset_int_deinit(&s, a);
}

TICL_TEST_CASE(grow_keeps_all_entries)
{
    TiclAllocator a = ticl_allocator_libc_init();
    hset_int s = {0};

    int add_errors = 0;
    for (int i = 0; i < 1000; i++) {
        if (hset_int_add(&s, i, a).err != TiclAllocError_None)
            add_errors++;
    }
    ticl_assert_eq(add_errors, 0, "1000 adds (several grows) all succeed");
    ticl_assert_eq(s.len, 1000, "len after 1000 adds");

    int missing = 0;
    for (int i = 0; i < 1000; i++) {
        if (!hset_int_contains(&s, i))
            missing++;
    }
    ticl_assert_eq(missing, 0, "all 1000 entries survive rehashing");

    hset_int_deinit(&s, a);
}

TICL_TEST_CASE(remove_basics)
{
    TiclAllocator a = ticl_allocator_libc_init();
    hset_int s = {0};

    ticl_assert(!hset_int_remove(&s, 7), "remove on empty set is false");

    hset_int_add(&s, 1, a);
    hset_int_add(&s, 2, a);
    hset_int_add(&s, 3, a);

    ticl_assert(hset_int_remove(&s, 2), "remove existing key is true");
    ticl_assert_eq(s.len, 2, "len after remove");
    ticl_assert(!hset_int_contains(&s, 2), "removed key is gone");
    ticl_assert(
        !hset_int_remove(&s, 2), "removing the same key twice is false");

    ticl_assert(hset_int_contains(&s, 1), "neighbor survives remove");
    ticl_assert(hset_int_contains(&s, 3), "other neighbor survives remove");

    hset_int_deinit(&s, a);
}

// regression: removing the head or middle of a probe cluster must shift the
// tail back so the survivors stay reachable
TICL_TEST_CASE(remove_shifts_cluster)
{
    TiclAllocator a = ticl_allocator_libc_init();
    hset_collide s = {0};

    // hash_collide sends all of these to home slot 0 -> slots 0,1,2,3
    hset_collide_add(&s, 4, a);
    hset_collide_add(&s, 8, a);
    hset_collide_add(&s, 12, a);
    hset_collide_add(&s, 16, a);

    ticl_assert(hset_collide_remove(&s, 4), "remove cluster head");
    int missing = 0;
    if (!hset_collide_contains(&s, 8))
        missing++;
    if (!hset_collide_contains(&s, 12))
        missing++;
    if (!hset_collide_contains(&s, 16))
        missing++;
    ticl_assert_eq(missing, 0, "cluster tail reachable after head removal");
    ticl_assert_eq(s.len, 3, "len after head removal");

    ticl_assert(hset_collide_remove(&s, 12), "remove cluster middle");
    ticl_assert(hset_collide_contains(&s, 8), "front survivor reachable");
    ticl_assert(hset_collide_contains(&s, 16), "tail survivor reachable");
    ticl_assert_eq(s.len, 2, "len after middle removal");

    hset_collide_deinit(&s, a);
}

// regression: backward-shift must handle a cluster that wraps the end of
// the entries array (keys 7, 15, 23 all hash to slot 7 -> slots 7, 0, 1)
TICL_TEST_CASE(remove_shifts_wraparound)
{
    TiclAllocator a = ticl_allocator_libc_init();
    hset_home7 s = {0};
    ticl_assert_eq(
        hset_home7_init(&s, 8, a).err, TiclAllocError_None, "init cap 8");

    hset_home7_add(&s, 7, a);
    hset_home7_add(&s, 15, a);
    hset_home7_add(&s, 23, a);

    ticl_assert(hset_home7_remove(&s, 7), "remove the wrapped cluster head");
    ticl_assert(
        hset_home7_contains(&s, 15), "first wrapped survivor reachable");
    ticl_assert(
        hset_home7_contains(&s, 23), "second wrapped survivor reachable");
    ticl_assert_eq(s.len, 2, "len after wrapped removal");

    hset_home7_deinit(&s, a);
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
        hset_int s = {0};
        if (hset_int_init(&s, cases[i].in, a).err != TiclAllocError_None ||
            s._cap != cases[i].want)
            wrong++;
        hset_int_deinit(&s, a);
    }
    ticl_assert_eq(wrong, 0, "init rounds capacity up to a power of two");

    hset_int s = {0};
    ticl_assert_eq(hset_int_init(&s, UINT64_MAX, a).err,
        TiclAllocError_Overflow, "init overflows gracefully");
}

TICL_TEST_CASE(deinit_allows_reuse)
{
    TiclAllocator a = ticl_allocator_libc_init();
    hset_int s = {0};

    hset_int_add(&s, 1, a);
    hset_int_deinit(&s, a);
    ticl_assert(
        !s._entries && s._cap == 0 && s.len == 0, "deinit resets the set");

    hset_int_add(&s, 2, a);
    ticl_assert(hset_int_contains(&s, 2), "set reusable after deinit");

    hset_int_deinit(&s, a);
}

// differential test: pseudo-random add/contains/remove against a reference
// model, using the collision-heavy hash to maximize cluster shifting and
// wraparound.
//
// NOT a fuzzer: xorshift64 with a fixed seed replays the exact same
// operation sequence on every run, by design. Determinism means a failure
// in CI reproduces bit-for-bit everywhere, forever. The trade-off is that
// coverage is fixed: sequences beyond op 50000 or under other seeds are
// never explored. To widen coverage, add a loop over several fixed seeds
// (and print the seed in the failure message), or widen KEY_SPACE in a
// second pass — with 512 keys and a 2/3 add bias the set stays at a few
// hundred entries, so deep grow-then-drain sequences are rarer than the
// op count suggests.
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
    hset_collide s = {0};
    int present[KEY_SPACE] = {0};
    int mismatches = 0;

    for (int op = 0; op < OPS; op++) {
        int k = (int)(rng() % KEY_SPACE);
        if (rng() % 3 == 2) {
            int had = present[k];
            present[k] = 0;
            if (hset_collide_remove(&s, k) != (bool)had)
                mismatches++;
        } else {
            present[k] = 1;
            if (hset_collide_add(&s, k, a).err != TiclAllocError_None)
                mismatches++;
        }

        int model_len = 0;
        for (int i = 0; i < KEY_SPACE; i++)
            model_len += present[i];
        if ((int)s.len != model_len)
            mismatches++;
    }

    for (int k = 0; k < KEY_SPACE; k++) {
        if ((int)hset_collide_contains(&s, k) != present[k])
            mismatches++;
    }

    ticl_assert_eq(
        mismatches, 0, "50k pseudo-random ops match the model exactly");

    hset_collide_deinit(&s, a);
}

TICL_TEST_SUITE(hashset)
{
    TICL_RUN_TEST_CASE(add_contains_readd);
    TICL_RUN_TEST_CASE(grow_keeps_all_entries);
    TICL_RUN_TEST_CASE(remove_basics);
    TICL_RUN_TEST_CASE(remove_shifts_cluster);
    TICL_RUN_TEST_CASE(remove_shifts_wraparound);
    TICL_RUN_TEST_CASE(init_capacity_rounding);
    TICL_RUN_TEST_CASE(deinit_allows_reuse);
    TICL_RUN_TEST_CASE(differential_against_model);
}
