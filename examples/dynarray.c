/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#define TICL_ARRAY_T int
#include "../include/dynarray.h"
#include <inttypes.h>
#include <stdio.h>

static void print_array(const char *label, int *xs)
{
    printf("%s [len %" PRIu64 ", cap %" PRIu64 "]:", label, ticl_array_len(xs),
        ticl_array_cap(xs));
    for (uint64_t i = 0; i < ticl_array_len(xs); i++) {
        printf(" %d", xs[i]);
    }
    putchar('\n');
}

int main(void)
{
    TiclAllocator a = ticl_allocator_libc_init();

    // nullptr is a valid empty array; init allocates header + items
    int *xs = nullptr;
    TiclAllocResult res = array_int_init(&xs, 0, 4, a);
    if (res.err != TiclAllocError_None) {
        fputs("init failed\n", stderr);
        return 1;
    }

    // push grows the array (doubling) when full; it takes the address of the
    // array because realloc may move the buffer
    for (int i = 1; i <= 6; i++) {
        res = array_int_push_back(&xs, i * 10, a);
        if (res.err != TiclAllocError_None) {
            fputs("push failed\n", stderr);
            return 1;
        }
    }
    print_array("after pushes:     ", xs);

    // reserve ahead of time if you know how much you'll need
    res = array_int_ensure_capacity(&xs, 32, a);
    if (res.err != TiclAllocError_None) {
        fputs("ensure_capacity failed\n", stderr);
        return 1;
    }
    print_array("after ensure(32): ", xs);

    // slices are non-owning {data, len} views into the buffer, handy for
    // splitting an array into ranges without tracking offsets by hand.
    // beware: any push/grow may realloc and invalidate them
    array_int_slice head = array_int_slice_of(xs, 0, 3);
    array_int_slice tail = array_int_slice_of(xs, 3, UINT64_MAX);
    printf("head [len %" PRIu64 "]:", head.len);
    for (uint64_t i = 0; i < head.len; i++) {
        printf(" %d", array_int_slice_at(head, i));
    }
    printf("\ntail [len %" PRIu64 "]:", tail.len);
    for (uint64_t i = 0; i < tail.len; i++) {
        printf(" %d", array_int_slice_at(tail, i));
    }
    putchar('\n');

    // pop returns and removes the last element
    int popped = array_int_pop_back(xs);
    printf("popped %d\n", popped);
    print_array("after pop:        ", xs);

    // stable remove keeps the order of the remaining elements
    int removed = array_int_remove_stable_at_idx(xs, 1);
    printf("stably removed %d\n", removed);
    print_array("after stable rm:  ", xs);

    // swap remove is O(1) but moves the last element into the gap
    removed = array_int_swap_remove_at_idx(xs, 0);
    printf("swap removed %d\n", removed);
    print_array("after swap rm:    ", xs);

    // clear keeps the capacity for reuse; clear_zeroed also wipes the items
    array_int_clear_zeroed(xs);
    print_array("after clear:      ", xs);

    // with the libc allocator, deinit releases the memory and nulls xs
    array_int_deinit(&xs, a);
    printf("after deinit:      xs == nullptr: %s\n",
        xs == nullptr ? "true" : "false");

    return 0;
}
