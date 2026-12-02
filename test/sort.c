/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include <stdint.h>

#include "../include/sort.h"
#include "../include/test.h"

static int cmp_int_asc(const void *lhs, const void *rhs)
{
    return *(const int *)lhs - *(const int *)rhs;
}

static int cmp_int_desc(const void *lhs, const void *rhs)
{
    return cmp_int_asc(rhs, lhs);
}

typedef struct
{
    int key, orig_idx;
} Pair;

static int cmp_pair_key(const void *lhs, const void *rhs)
{
    return ((const Pair *)lhs)->key - ((const Pair *)rhs)->key;
}

// returns 1 when the array is in ascending order, 0 otherwise
static int is_sorted_asc(const int *a, uint64_t len)
{
    for (uint64_t i = 1; i < len; i++)
        if (a[i - 1] > a[i])
            return 0;
    return 1;
}

static int is_sorted_desc(const int *a, uint64_t len)
{
    for (uint64_t i = 1; i < len; i++)
        if (a[i - 1] < a[i])
            return 0;
    return 1;
}

TICL_TEST_CASE(quick_sort_asc)
{
    int xs[] = {5, -3, 8, 0, 8, -1, 4};
    ticl_sort(xs, 7, sizeof(int), cmp_int_asc);
    ticl_assert(is_sorted_asc(xs, 7), "ints sorted ascending");
}

TICL_TEST_CASE(quick_sort_desc)
{
    int xs[] = {5, -3, 8, 0, 8, -1, 4};
    ticl_sort(xs, 7, sizeof(int), cmp_int_desc);
    ticl_assert(is_sorted_desc(xs, 7), "ints sorted descending");
}

TICL_TEST_CASE(quick_sort_empty_and_single)
{
    int xs[] = {42};
    ticl_sort(xs, 0, sizeof(int), cmp_int_asc);
    ticl_assert(is_sorted_asc(xs, 0), "empty input survives");
    ticl_sort(xs, 1, sizeof(int), cmp_int_asc);
    ticl_assert_eq(xs[0], 42, "single element untouched");
}

TICL_TEST_CASE(merge_sort_asc)
{
    TiclAllocator a = ticl_allocator_libc_init();
    int xs[] = {5, -3, 8, 0, 8, -1, 4};
    TiclAllocError err = ticl_merge_sort(xs, 7, sizeof(int), cmp_int_asc, a);
    ticl_assert_eq(err, TiclAllocError_None, "merge sort succeeds");
    ticl_assert(is_sorted_asc(xs, 7), "ints sorted ascending");
}

TICL_TEST_CASE(merge_sort_stability)
{
    TiclAllocator a = ticl_allocator_libc_init();
    Pair pairs[64];
    for (int i = 0; i < 64; i++)
        pairs[i] = (Pair){.key = i % 8, .orig_idx = i};
    TiclAllocError err =
        ticl_merge_sort(pairs, 64, sizeof(Pair), cmp_pair_key, a);
    ticl_assert_eq(err, TiclAllocError_None, "merge sort succeeds");
    int ok = 1;
    for (int i = 1; i < 64; i++) {
        ok = ok && pairs[i - 1].key <= pairs[i].key;
        // equal keys must keep their original relative order
        if (pairs[i - 1].key == pairs[i].key)
            ok = ok && pairs[i - 1].orig_idx < pairs[i].orig_idx;
    }
    ticl_assert(ok, "equal keys keep original order");
}

TICL_TEST_CASE(merge_sort_empty_and_single)
{
    TiclAllocator a = ticl_allocator_libc_init();
    int xs[] = {42};
    ticl_assert_eq(ticl_merge_sort(xs, 0, sizeof(int), cmp_int_asc, a),
        TiclAllocError_None, "empty input succeeds");
    ticl_assert_eq(ticl_merge_sort(xs, 1, sizeof(int), cmp_int_asc, a),
        TiclAllocError_None, "single element succeeds");
    ticl_assert_eq(xs[0], 42, "single element untouched");
}

TICL_TEST_SUITE(sort)
{
    TICL_RUN_TEST_CASE(quick_sort_asc);
    TICL_RUN_TEST_CASE(quick_sort_desc);
    TICL_RUN_TEST_CASE(quick_sort_empty_and_single);
    TICL_RUN_TEST_CASE(merge_sort_asc);
    TICL_RUN_TEST_CASE(merge_sort_stability);
    TICL_RUN_TEST_CASE(merge_sort_empty_and_single);
}
