/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include <stdint.h>

#include "../include/allocator.h"
#include "../include/test.h"

static int cmp_int(int a, int b) { return (a > b) - (a < b); }
#define TICL_HEAP_T int
#define TICL_HEAP_CMP cmp_int
#include "../include/heap.h"

#define BUF_SIZE 4096
#define BUMP(a)                                                                \
    TiclAllocatorBump bump;                                                    \
    TiclAllocator a = ticl_allocator_bump_init(&bump, buf, sizeof(buf))

// 1 if every parent <= its children, 0 otherwise
static int heap_invariant_holds(int *heap)
{
    uint64_t len = ticl_array_len(heap);
    for (uint64_t i = 0; i < len; i++) {
        uint64_t left = 2 * i + 1;
        if (left < len && heap[left] < heap[i]) {
            return 0;
        }
        if (left + 1 < len && heap[left + 1] < heap[i]) {
            return 0;
        }
    }
    return 1;
}

TICL_TEST_CASE(heapify_orders_unsorted_array)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    int values[] = {5, 3, 8, 1, 9, 2, 7, 4, 6, 0};
    uint64_t n = sizeof(values) / sizeof(values[0]);

    int *heap = nullptr;
    array_int_init(&heap, 0, n, a);
    for (uint64_t i = 0; i < n; i++) {
        array_int_push_back(&heap, values[i], a);
    }

    heap_int_heapify(heap);

    ticl_assert_eq(ticl_array_len(heap), n, "heapify keeps len");
    ticl_assert_eq(heap[0], 0, "min sits at the root");
    ticl_assert_eq(heap_invariant_holds(heap), 1, "heap invariant holds");
}

TICL_TEST_CASE(heapify_trivial_sizes)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    int *heap = nullptr;
    array_int_init(&heap, 0, 2, a);

    heap_int_heapify(heap); // empty: no-op, no crash
    ticl_assert_eq(ticl_array_len(heap), 0, "empty stays empty");

    array_int_push_back(&heap, 42, a);
    heap_int_heapify(heap); // single element: no-op
    ticl_assert_eq(heap[0], 42, "single element untouched");
}

TICL_TEST_CASE(push_keeps_invariant_and_min_at_root)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    int values[] = {5, 3, 8, 1, 9, 2, 7, 4, 6, 0};
    uint64_t n = sizeof(values) / sizeof(values[0]);
    // running minima after each push
    int minima[] = {5, 3, 3, 1, 1, 1, 1, 1, 1, 0};

    int *heap = nullptr;
    array_int_init(&heap, 0, 1, a); // tiny cap to force growth during pushes

    for (uint64_t i = 0; i < n; i++) {
        TiclAllocResult res = heap_int_push(&heap, values[i], a);
        ticl_assert_eq(res.err, TiclAllocError_None, "push succeeds");
        ticl_assert_eq(ticl_array_len(heap), i + 1, "push grows len");
        ticl_assert_eq(heap[0], minima[i], "running min at the root");
        ticl_assert_eq(heap_invariant_holds(heap), 1, "heap invariant holds");
    }
}

TICL_TEST_CASE(pop_returns_sorted_order_and_keeps_invariant)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    int values[] = {5, 3, 8, 1, 9, 2, 7, 4, 6, 0};
    uint64_t n = sizeof(values) / sizeof(values[0]);

    int *heap = nullptr;
    array_int_init(&heap, 0, n, a);
    for (uint64_t i = 0; i < n; i++) {
        heap_int_push(&heap, values[i], a);
    }

    // popping a min-heap yields the elements in ascending order
    int prev = heap_int_pop(heap);
    ticl_assert_eq(prev, 0, "first pop is the min");
    for (uint64_t i = 1; i < n; i++) {
        int cur = heap_int_pop(heap);
        ticl_assert_geq(cur, prev, "pops come out in sorted order");
        ticl_assert_eq(heap_invariant_holds(heap), 1, "invariant after pop");
        ticl_assert_eq(heap[ticl_array_len(heap)], 0, "vacated slot zeroed");
        prev = cur;
    }
    ticl_assert_eq(ticl_array_len(heap), 0, "all elements popped");

    // single element heap: pop returns it and empties the heap
    heap_int_push(&heap, 42, a);
    ticl_assert_eq(heap_int_pop(heap), 42, "single pop returns the element");
    ticl_assert_eq(ticl_array_len(heap), 0, "heap empty after single pop");
}

TICL_TEST_SUITE(heap)
{
    TICL_RUN_TEST_CASE(heapify_orders_unsorted_array);
    TICL_RUN_TEST_CASE(heapify_trivial_sizes);
    TICL_RUN_TEST_CASE(push_keeps_invariant_and_min_at_root);
    TICL_RUN_TEST_CASE(pop_returns_sorted_order_and_keeps_invariant);
}
