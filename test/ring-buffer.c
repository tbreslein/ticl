/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

// pi-lens-ignore: no-reserved-identifiers
#define _POSIX_C_SOURCE                                                        \
    200809L // before any libc include; ring-buffer.h needs it
// macOS hides MAP_ANONYMOUS when _POSIX_C_SOURCE is set without this
// pi-lens-ignore: no-reserved-identifiers
#define _DARWIN_C_SOURCE
#include <stdint.h>

#include "../include/allocator.h"
#include "../include/test.h"

#define TICL_RING_T int
#include "../include/ring-buffer.h"

// every test deinits what it maps: the suite runs under ASan/MSan with leak
// detection, so a leaked mapping fails the build

TICL_TEST_CASE(push_pop_fifo)
{
    ringbuf_int rb = {0};

    for (int i = 1; i <= 3; i++) {
        ticl_assert_eq(ringbuf_int_push_back(&rb, i), TiclAllocError_None,
            "push_back succeeds");
    }
    ticl_assert_eq(rb.len, 3, "three pushes give len 3");
    for (int i = 1; i <= 3; i++) {
        ticl_assert_eq(ringbuf_int_pop_front(&rb), i, "pops come out FIFO");
    }
    ticl_assert(ringbuf_int_is_empty(&rb), "empty after popping everything");

    ringbuf_int_deinit(&rb);
}

TICL_TEST_CASE(deque_both_ends)
{
    ringbuf_int rb = {0};

    ringbuf_int_push_back(&rb, 2);
    ringbuf_int_push_front(&rb, 1);
    ringbuf_int_push_back(&rb, 3);

    ticl_assert_eq(ringbuf_int_peek_front(&rb), 1, "front is the 1");
    ticl_assert_eq(ringbuf_int_peek_back(&rb), 3, "back is the 3");
    ticl_assert_eq(ringbuf_int_pop_back(&rb), 3, "pop_back takes the newest");
    ticl_assert_eq(ringbuf_int_pop_front(&rb), 1, "pop_front takes the oldest");
    ticl_assert_eq(rb.len, 1, "one element left");

    ringbuf_int_deinit(&rb);
}

TICL_TEST_CASE(zero_init_lazy_mmap)
{
    ringbuf_int rb = {0};

    // deinit on a never-mapped buffer must be a no-op
    ringbuf_int_deinit(&rb);

    ticl_assert(ringbuf_int_is_empty(&rb), "zero-init is empty");
    ticl_assert(ringbuf_int_is_full(&rb), "zero-init is also full (no space)");
    // first push mmaps lazily, no init call needed
    ticl_assert_eq(ringbuf_int_push_back(&rb, 42), TiclAllocError_None,
        "lazy mmap on first push");
    ticl_assert_eq(ringbuf_int_peek_back(&rb), 42, "pushed value is readable");
    ticl_assert(rb._cap > 0, "lazy mmap established a capacity");

    ringbuf_int_deinit(&rb);
}

TICL_TEST_CASE(growth)
{
    ringbuf_int rb = {0};

    // 10000 ints span several pages, forcing repeated doubling
    for (int i = 0; i < 10000; i++) {
        ticl_assert_eq(ringbuf_int_push_back(&rb, i), TiclAllocError_None,
            "push succeeds across growth");
    }
    ticl_assert_eq(rb.len, 10000, "len survived growth");
    int ok = 1;
    for (int i = 0; i < 10000; i++) {
        ok = ok && ringbuf_int_get_at_idx(&rb, (uint64_t)i) == i;
    }
    ticl_assert(ok, "contents survived growth, order intact");

    ringbuf_int_deinit(&rb);
}

TICL_TEST_CASE(wrap_around)
{
    ringbuf_int rb = {0};
    ringbuf_int_init(&rb, 8); // small fixed capacity: page-sized for int

    // fill completely, then cycle: pop half from the front, push the same
    // count again. head now sits mid-buffer and the data wraps the end.
    uint64_t cap = rb._cap;
    for (uint64_t i = 0; i < cap; i++) {
        ringbuf_int_push_back(&rb, (int)i);
    }
    ticl_assert(ringbuf_int_is_full(&rb), "buffer is full");
    for (uint64_t i = 0; i < cap / 2; i++) {
        ticl_assert_eq(
            ringbuf_int_pop_front(&rb), (int)i, "first half pops in order");
    }
    for (uint64_t i = cap; i < cap + cap / 2; i++) {
        ringbuf_int_push_back(&rb, (int)i);
    }
    ticl_assert(rb._head > 0, "head wrapped away from 0");
    ticl_assert(ringbuf_int_is_full(&rb), "full again after cycling");

    int ok = 1;
    for (uint64_t i = 0; i < cap; i++) {
        ok = ok && ringbuf_int_get_at_idx(&rb, i) == (int)(cap / 2 + i);
    }
    ticl_assert(ok, "wrapped data reads back in logical order");

    ringbuf_int_deinit(&rb);
}

TICL_TEST_CASE(index_ops)
{
    ringbuf_int rb = {0};

    for (int i = 0; i < 4; i++) {
        ringbuf_int_push_back(&rb, i);
    }
    ringbuf_int_set_at_idx(&rb, 99, 1);
    ticl_assert_eq(ringbuf_int_get_at_idx(&rb, 1), 99, "set took effect");
    ticl_assert_eq(ringbuf_int_get_at_idx(&rb, 0), 0, "left neighbor intact");
    ticl_assert_eq(ringbuf_int_get_at_idx(&rb, 2), 2, "right neighbor intact");

    ringbuf_int_deinit(&rb);
}

TICL_TEST_CASE(remove_stable)
{
    ringbuf_int rb = {0};

    for (int i = 0; i < 5; i++) {
        ringbuf_int_push_back(&rb, i);
    }
    ticl_assert_eq(ringbuf_int_remove_stable_at_idx(&rb, 2), 2,
        "removed element is returned");
    ticl_assert_eq(rb.len, 4, "len shrank");
    int expect[] = {0, 1, 3, 4};
    int ok = 1;
    for (uint64_t i = 0; i < rb.len; i++) {
        ok = ok && ringbuf_int_get_at_idx(&rb, i) == expect[i];
    }
    ticl_assert(ok, "remaining order preserved");

    ringbuf_int_deinit(&rb);
}

TICL_TEST_CASE(swap_remove)
{
    ringbuf_int rb = {0};

    for (int i = 0; i < 4; i++) {
        ringbuf_int_push_back(&rb, i); // {0, 1, 2, 3}
    }
    ticl_assert_eq(ringbuf_int_swap_remove_at_idx(&rb, 0), 0,
        "removed element is returned");
    ticl_assert_eq(rb.len, 3, "len shrank");
    ticl_assert_eq(
        ringbuf_int_get_at_idx(&rb, 0), 3, "newest element moved into the gap");
    ticl_assert_eq(ringbuf_int_get_at_idx(&rb, 2), 2, "tail element intact");

    ringbuf_int_deinit(&rb);
}

TICL_TEST_CASE(slice_bulk)
{
    ringbuf_int rb = {0};

    // producer: reserve, fill the write slice, commit what was produced
    ticl_assert_eq(
        ringbuf_int_reserve(&rb, 100), TiclAllocError_None, "reserve succeeds");
    ringbuf_int_slice w = ringbuf_int_write_slice(&rb);
    ticl_assert_geq(w.len, 100, "write slice covers the reservation");
    uint64_t produced = 64;
    for (uint64_t i = 0; i < produced; i++) {
        w.data[i] = (int)(i * i);
    }
    ringbuf_int_commit(&rb, produced);
    ticl_assert_eq(rb.len, produced, "commit published the elements");

    // consumer: read slice shows everything oldest-first, consume drops it
    ringbuf_int_slice r = ringbuf_int_read_slice(&rb);
    ticl_assert_eq(r.len, produced, "read slice covers all live elements");
    int ok = 1;
    for (uint64_t i = 0; i < r.len; i++) {
        ok = ok && r.data[i] == (int)(i * i);
    }
    ticl_assert(ok, "read slice contents match what was committed");
    ringbuf_int_consume(&rb, 32);
    ticl_assert_eq(rb.len, 32, "consume dropped the processed half");
    ticl_assert_eq(ringbuf_int_peek_front(&rb), 32 * 32,
        "front advanced past the consumed elements");

    ringbuf_int_deinit(&rb);
}

TICL_TEST_CASE(slice_wraps)
{
    ringbuf_int rb = {0};

    // get head off 0 so the live window straddles the end of the buffer
    for (int i = 0; i < 8; i++) {
        ringbuf_int_push_back(&rb, i);
    }
    for (int i = 0; i < 3; i++) {
        ringbuf_int_pop_front(&rb);
    }
    ticl_assert(rb._head > 0, "head is off 0");

    // the read slice must still be contiguous and oldest-first
    ringbuf_int_slice r = ringbuf_int_read_slice(&rb);
    ticl_assert_eq(r.len, 5, "slice covers the live window");
    int ok = 1;
    for (uint64_t i = 0; i < r.len; i++) {
        ok = ok && r.data[i] == (int)(3 + i);
    }
    ticl_assert(ok, "slice is contiguous and oldest-first despite wrap");

    // the write slice must likewise be contiguous across the wrap
    ringbuf_int_slice w = ringbuf_int_write_slice(&rb);
    ticl_assert_eq(
        w.len, rb._cap - rb.len, "write slice covers all free slots");
    w.data[0] = 100;
    ringbuf_int_commit(&rb, 1);
    ticl_assert_eq(ringbuf_int_peek_back(&rb), 100,
        "committed write landed at the logical tail");

    ringbuf_int_deinit(&rb);
}

TICL_TEST_CASE(reserve_error_path)
{
    ringbuf_int rb = {0};

    ringbuf_int_push_back(&rb, 7);
    uint64_t cap_before = rb._cap;
    ticl_assert_eq(ringbuf_int_reserve(&rb, UINT64_MAX / 2 + 1),
        TiclAllocError_Overflow, "absurd reserve errors");
    ticl_assert_eq(rb._cap, cap_before, "capacity untouched by failed reserve");
    ticl_assert_eq(ringbuf_int_peek_back(&rb), 7, "data untouched");

    ringbuf_int_deinit(&rb);
}

TICL_TEST_SUITE(ring_buffer)
{
    TICL_RUN_TEST_CASE(push_pop_fifo);
    TICL_RUN_TEST_CASE(deque_both_ends);
    TICL_RUN_TEST_CASE(zero_init_lazy_mmap);
    TICL_RUN_TEST_CASE(growth);
    TICL_RUN_TEST_CASE(wrap_around);
    TICL_RUN_TEST_CASE(index_ops);
    TICL_RUN_TEST_CASE(remove_stable);
    TICL_RUN_TEST_CASE(swap_remove);
    TICL_RUN_TEST_CASE(slice_bulk);
    TICL_RUN_TEST_CASE(slice_wraps);
    TICL_RUN_TEST_CASE(reserve_error_path);
}
