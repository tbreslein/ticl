/* ticl/sort.h
 * Version: v0.1.0
 *
 * Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

/*
Generic, header-only sorting. The element size is passed at runtime and
ordering is decided by a comparator function pointer, so ascending vs
descending is just a different comparator on the same array.

Usage example (see ticl/examples/sort.c):

  ```c
#include "../include/sort.h"

typedef struct { int x, y; } Point;

static int cmp_point_x_asc(const void *lhs, const void *rhs)
{
    const Point *a = lhs, *b = rhs;
    return a->x - b->x;
}

static int cmp_point_x_desc(const void *lhs, const void *rhs)
{
    return cmp_point_x_asc(rhs, lhs); // flip arguments to flip order
}

Point points[] = {{3, 1}, {1, 2}, {2, 3}};
ticl_sort(points, 3, sizeof(Point), cmp_point_x_asc);

// merge sort is stable and takes a TiclAllocator for its scratch buffer
TiclAllocator a = ticl_allocator_libc_init();
ticl_merge_sort(points, 3, sizeof(Point), cmp_point_x_asc, a);
```

Comparator contract (same as qsort): return < 0 when lhs orders before rhs,
0 when equal, > 0 when lhs orders after rhs.
*/

#pragma once

#include "allocator.h"
#include <stdint.h>
#include <string.h>

/// Comparator for ticl sort functions. Receives pointers to two elements of
/// the array being sorted; returns < 0 / 0 / > 0 like qsort's comparator.
typedef int ticl_sort_cmp(const void *lhs, const void *rhs);

// === TICL IMPLEMENTATION ===

/// Byte-wise swap of two elements `size` bytes apart.
static void _ticl_sort_swap(unsigned char *a, unsigned char *b, uint64_t size)
{
    for (uint64_t i = 0; i < size; i++) {
        unsigned char tmp = a[i];
        a[i] = b[i];
        b[i] = tmp;
    }
}

/// Lomuto-partition quick sort over a byte buffer of `len` elements of `size`
/// bytes each.
static void _ticl_quick_sort_(
    unsigned char *base, uint64_t len, uint64_t size, ticl_sort_cmp *cmp)
{
    unsigned char *pivot = base + (len - 1) * size;
    uint64_t i = 0;
    for (uint64_t j = 0; j < len - 1; j++) {
        if (cmp(base + j * size, pivot) <= 0) {
            _ticl_sort_swap(base + i * size, base + j * size, size);
            i++;
        }
    }
    _ticl_sort_swap(base + i * size, pivot, size);
    if (i >= 2)
        _ticl_quick_sort_(base, i, size, cmp);
    if (len - i - 1 >= 2)
        _ticl_quick_sort_(base + (i + 1) * size, len - i - 1, size, cmp);
}

// === TICL PUBLIC API ===

/// In-place quick sort, O(n log n) average.
///
// NOTE: uses last element as the pivot.
[[maybe_unused]] static inline void ticl_quick_sort(
    void *items, uint64_t len, uint64_t item_size, ticl_sort_cmp *cmp)
{
    if (len >= 2)
        _ticl_quick_sort_(items, len, item_size, cmp);
}

[[maybe_unused]] static inline void _ticl_sort_merge_runs_(uint8_t *items,
    uint64_t mid, uint64_t len, uint64_t item_size, ticl_sort_cmp *cmp,
    uint8_t *scratch)
{

    // merge the two halves
    uint64_t left = 0;
    uint64_t right = mid;
    uint64_t out = 0;

    while (left < mid && right < len) {
        if (cmp(items + left * item_size, items + right * item_size) <= 0) {
            memcpy(
                scratch + out * item_size, items + left * item_size, item_size);
            left++;
        } else {
            memcpy(scratch + out * item_size, items + right * item_size,
                item_size);
            right++;
        }
        out++;
    }

    while (left < mid) {
        memcpy(scratch + out * item_size, items + left * item_size, item_size);
        left++;
        out++;
    }
    while (right < len) {
        memcpy(scratch + out * item_size, items + right * item_size, item_size);
        right++;
        out++;
    }

    memcpy(items, scratch, len * item_size);
}

[[maybe_unused]] static inline void _ticl_merge_sort_(uint8_t *items,
    uint64_t len, uint64_t item_size, ticl_sort_cmp *cmp, uint8_t *scratch)
{
    if (len <= 1)
        return;

    uint64_t mid = len / 2;

    _ticl_merge_sort_(items, mid, item_size, cmp, scratch);
    _ticl_merge_sort_(
        items + mid * item_size, len - mid, item_size, cmp, scratch);

    _ticl_sort_merge_runs_(items, mid, len, item_size, cmp, scratch);
}

/// Stable merge sort, O(n log n). Allocates one scratch buffer of
/// len * item_size bytes with `allocator`; returns the allocator's error when
/// that allocation fails.
[[maybe_unused]] static inline TiclAllocError ticl_merge_sort(void *items,
    uint64_t len, uint64_t item_size, ticl_sort_cmp *cmp,
    TiclAllocator allocator)
{
    TiclAllocError err = TiclAllocError_None;
    if (len <= 1)
        goto cleanup;

    TiclAllocResult res = ticl_alloc_bytes(allocator, len * item_size);
    if (res.err != TiclAllocError_None) {
        err = res.err;
        goto cleanup;
    }

    uint8_t *scratch = res.ptr;
    _ticl_merge_sort_((uint8_t *)items, len, item_size, cmp, scratch);
    ticl_free_n(allocator, scratch, len * item_size);

cleanup:
    return err;
}

/// Sorts `items` (an array of `len` elements of `item_size` bytes each)
/// in-place using the default algorithm. Currently dispatches to
/// ticl_quick_sort.
[[maybe_unused]] static inline void ticl_sort(
    void *items, uint64_t len, uint64_t item_size, ticl_sort_cmp *cmp)
{
    ticl_quick_sort(items, len, item_size, cmp);
}
