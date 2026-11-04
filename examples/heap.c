/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

static int cmp_int(int a, int b) { return (a > b) - (a < b); }
#define TICL_HEAP_T int
#define TICL_HEAP_CMP cmp_int
#include "../include/heap.h"
#include <inttypes.h>
#include <stdio.h>

static void print_heap(const char *label, int *heap)
{
    printf("%s [len %" PRIu64 "]:", label, ticl_array_len(heap));
    for (uint64_t i = 0; i < ticl_array_len(heap); i++) {
        printf(" %d", heap[i]);
    }
    putchar('\n');
}

int main(void)
{
    TiclAllocator a = ticl_allocator_libc_init();

    // a heap is a plain dynarray; nullptr is a valid empty heap
    int *heap = nullptr;
    TiclAllocResult res = array_int_init(&heap, 0, 4, a);
    if (res.err != TiclAllocError_None) {
        fputs("init failed\n", stderr);
        return 1;
    }

    // push takes the address of the heap because it may realloc and move the
    // buffer; the smallest element (per cmp) bubbles up to the root
    int values[] = {5, 3, 8, 1, 9, 2, 7};
    uint64_t n = sizeof(values) / sizeof(values[0]);
    for (uint64_t i = 0; i < n; i++) {
        res = heap_int_push(&heap, values[i], a);
        if (res.err != TiclAllocError_None) {
            fputs("push failed\n", stderr);
            return 1;
        }
    }
    print_heap("after pushes: ", heap);
    printf("peek: %d\n", *heap_int_peek(heap));

    // pop removes and returns the root; popping a min-heap until empty yields
    // the elements in ascending order
    printf("pops:");
    while (ticl_array_len(heap) > 0) {
        printf(" %d", heap_int_pop(heap));
    }
    putchar('\n');

    // heapify turns any dynarray of the same type into a heap in O(n);
    // unordered fills with plain array push_back are fine before it
    for (uint64_t i = 0; i < n; i++) {
        res = array_int_push_back(&heap, values[i], a);
        if (res.err != TiclAllocError_None) {
            fputs("push_back failed\n", stderr);
            return 1;
        }
    }
    print_heap("unordered:    ", heap);
    heap_int_heapify(heap);
    print_heap("after heapify:", heap);

    // for a max-heap, flip the sign of your cmp
    array_int_deinit(&heap, a);
    printf("after deinit:  heap == nullptr: %s\n",
        heap == nullptr ? "true" : "false");

    return 0;
}
