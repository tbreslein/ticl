/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include <stdint.h>

#include "../include/allocator.h"
#include "../include/test.h"

#define TICL_ARRAY_T int
#include "../include/dynarray.h"

// to test the arrays with array items that are bigger than 8bytes per item.
struct Simd32
{
    alignas(32) float lanes[8];
};
#define TICL_ARRAY_T struct Simd32
#define TICL_ARRAY_NAME array_simd32
#include "../include/dynarray.h"

// the bump allocator is the primary test allocator: its fixed buffer lets us
// control available memory exactly, so growth can be checked to happen
// precisely when expected. libc and arena get sanity checks on top.

#define BUF_SIZE 8192
#define BUMP(a)                                                                \
    TiclAllocatorBump bump;                                                    \
    TiclAllocator a = ticl_allocator_bump_init(&bump, buf, sizeof(buf))

TICL_TEST_CASE(init_basic)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    int *xs = nullptr;
    TiclAllocResult res = array_int_init(&xs, 0, 4, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "init succeeds");
    ticl_assert_eq(res.ptr, xs, "returned ptr is the array, not the header");
    ticl_assert_eq(ticl_array_len(xs), 0, "fresh array has len 0");
    ticl_assert_eq(ticl_array_cap(xs), 4, "fresh array has requested cap");
    int ok = 1;
    for (int i = 0; i < 4; i++) {
        ok = ok && xs[i] == 0;
    }
    ticl_assert(ok, "items are zero-initialized");
}

TICL_TEST_CASE(init_rejects_len_gt_cap)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    int *xs = nullptr;
    TiclAllocResult res = array_int_init(&xs, 5, 2, a);
    ticl_assert_eq(res.err, TiclAllocError_Overflow, "len > cap errors");
    ticl_assert_eq(xs, nullptr, "array stays null on error");
}

TICL_TEST_CASE(init_overaligned_type)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);
    ticl_assert_eq(alignof(struct Simd32), 32, "test type is 32-aligned");

    struct Simd32 *vs = nullptr;
    TiclAllocResult res = array_simd32_init(&vs, 0, 4, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "init succeeds");
    ticl_assert_eq((uintptr_t)vs % 32, 0, "items are 32-aligned");
    ticl_assert_eq(
        (uintptr_t)ticl_array_header(vs) % 8, 0, "header stays 8-aligned");

    vs[0].lanes[0] = 1.0f;
    vs[3].lanes[7] = 2.0f;
    ticl_assert_eq(ticl_array_cap(vs), 4, "item writes do not clobber header");
}

TICL_TEST_CASE(ensure_capacity_exact_grows)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    int *xs = nullptr;
    TiclAllocResult res = array_int_init(&xs, 0, 4, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "init succeeds");
    ticl_array_header(xs)->_len = 4;
    for (int i = 0; i < 4; i++) {
        xs[i] = i * i;
    }

    res = array_int_ensure_capacity_exact(&xs, 16, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "grow succeeds");
    ticl_assert_eq(res.ptr, xs, "returned ptr is the array");
    ticl_assert_eq(ticl_array_cap(xs), 16, "cap updated");
    ticl_assert_eq(ticl_array_len(xs), 4, "len preserved");
    int ok = 1;
    for (int i = 0; i < 4; i++) {
        ok = ok && xs[i] == i * i;
    }
    ticl_assert(ok, "contents survive the move");
}

TICL_TEST_CASE(ensure_capacity_exact_noop_below_cap)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    int *xs = nullptr;
    TiclAllocResult res = array_int_init(&xs, 0, 16, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "init succeeds");

    int *before = xs;
    res = array_int_ensure_capacity_exact(&xs, 8, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "smaller request succeeds");
    ticl_assert_eq(xs, before, "no realloc happens");
    ticl_assert_eq(ticl_array_cap(xs), 16, "cap unchanged");
}

TICL_TEST_CASE(ensure_capacity_exact_oom_preserves_array)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    int *xs = nullptr;
    TiclAllocResult res = array_int_init(&xs, 0, 4, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "init succeeds");
    ticl_array_header(xs)->_len = 4;
    for (int i = 0; i < 4; i++) {
        xs[i] = i * i;
    }

    TiclAllocResult hog = a.m->alloc(a.self, sizeof(buf) - 1024, 8);
    ticl_assert_eq(hog.err, TiclAllocError_None, "hog alloc succeeds");

    int *before = xs;
    res = array_int_ensure_capacity_exact(&xs, 2048, a);
    ticl_assert_eq(res.err, TiclAllocError_OOM, "grow past budget errors");
    ticl_assert_eq(xs, before, "array ptr unchanged on OOM");
    ticl_assert_eq(ticl_array_cap(xs), 4, "cap unchanged on OOM");
    int ok = 1;
    for (int i = 0; i < 4; i++) {
        ok = ok && xs[i] == i * i;
    }
    ticl_assert(ok, "contents unchanged on OOM");
}

TICL_TEST_CASE(ensure_capacity_grows_geometrically)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    int *xs = nullptr;
    TiclAllocResult res = array_int_init(&xs, 0, 8, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "init succeeds");

    res = array_int_ensure_capacity(&xs, 9, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "grow succeeds");
    ticl_assert_eq(ticl_array_cap(xs), 16, "doubling beats the minimum");

    res = array_int_ensure_capacity(&xs, 100, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "grow succeeds");
    ticl_assert_eq(ticl_array_cap(xs), 100, "large minimum wins over doubling");

    res = array_int_ensure_capacity(&xs, 3, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "request below cap succeeds");
    ticl_assert_eq(ticl_array_cap(xs), 100, "request below cap is a noop");
}

TICL_TEST_CASE(push_back_from_empty)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    int *xs = nullptr;
    TiclAllocResult res = array_int_init(&xs, 0, 0, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "init with cap 0 succeeds");

    for (int i = 0; i < 7; i++) {
        res = array_int_push_back(&xs, i * 10, a);
        ticl_assert_eq(res.err, TiclAllocError_None, "push succeeds");
    }
    ticl_assert_eq(ticl_array_len(xs), 7, "len tracks pushes");
    ticl_assert_eq(ticl_array_cap(xs), 8, "cap doubles 1 -> 2 -> 4 -> 8");
    int ok = 1;
    for (int i = 0; i < 7; i++) {
        ok = ok && xs[i] == i * 10;
    }
    ticl_assert(ok, "contents survive repeated growth");
}

TICL_TEST_CASE(push_back_oom_preserves_array)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    int *xs = nullptr;
    TiclAllocResult res = array_int_init(&xs, 0, 100, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "init succeeds");
    while (ticl_array_len(xs) < ticl_array_cap(xs)) {
        res = array_int_push_back(&xs, 7, a);
    }
    ticl_assert_eq(res.err, TiclAllocError_None, "fill to capacity succeeds");
    ticl_assert_eq(ticl_array_len(xs), 100, "array is full");

    TiclAllocResult hog = a.m->alloc(a.self, sizeof(buf) - 1024, 8);
    ticl_assert_eq(hog.err, TiclAllocError_None, "hog alloc succeeds");

    int *before = xs;
    res = array_int_push_back(&xs, 33, a);
    ticl_assert_eq(res.err, TiclAllocError_OOM, "push past budget errors");
    ticl_assert_eq(xs, before, "array ptr unchanged on OOM");
    ticl_assert_eq(ticl_array_len(xs), 100, "len unchanged on OOM");
    ticl_assert_eq(xs[0], 7, "contents unchanged on OOM");
}

TICL_TEST_CASE(push_back_null_array_errors)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    int *xs = nullptr;
    TiclAllocResult res = array_int_push_back(&xs, 1, a);
    ticl_assert_eq(
        res.err, TiclAllocError_Overflow, "push on null array errors");
}

TICL_TEST_CASE(libc_sanity)
{
    TiclAllocator a = ticl_allocator_libc_init();

    int *xs = nullptr;
    TiclAllocResult res = array_int_init(&xs, 0, 2, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "init succeeds");
    for (int i = 0; i < 10; i++) {
        res = array_int_push_back(&xs, i, a);
        ticl_assert_eq(res.err, TiclAllocError_None, "push succeeds");
    }
    ticl_assert_eq(ticl_array_len(xs), 10, "len tracks pushes");
    int ok = 1;
    for (int i = 0; i < 10; i++) {
        ok = ok && xs[i] == i;
    }
    ticl_assert(ok, "contents intact after libc reallocs");

    // exercise clear under the libc allocator, then reuse the array
    array_int_clear(xs);
    ticl_assert_eq(ticl_array_len(xs), 0, "clear resets the array");
    res = array_int_push_back(&xs, 42, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "push after clear succeeds");
    ticl_assert_eq(xs[0], 42, "array reusable after clear");

    // libc is the allocator where deinit actually releases memory; leaks
    // here are caught by the sanitizer-instrumented clang build
    array_int_deinit(&xs, a);
    ticl_assert_eq(xs, nullptr, "deinit nulls the pointer");
}

TICL_TEST_CASE(arena_sanity)
{
    TiclAllocatorArena arena_state;
    TiclAllocator a = ticl_allocator_arena_init(&arena_state, 0);

    int *xs = nullptr;
    TiclAllocResult res = array_int_init(&xs, 0, 2, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "init succeeds");
    for (int i = 0; i < 10; i++) {
        res = array_int_push_back(&xs, i, a);
        ticl_assert_eq(res.err, TiclAllocError_None, "push succeeds");
    }
    ticl_assert_eq(ticl_array_len(xs), 10, "len tracks pushes");
    int ok = 1;
    for (int i = 0; i < 10; i++) {
        ok = ok && xs[i] == i;
    }
    ticl_assert(ok, "contents intact after arena reallocs");

    // exercise clear under the arena allocator, then reuse the array
    array_int_clear(xs);
    ticl_assert_eq(ticl_array_len(xs), 0, "clear resets the array");
    res = array_int_push_back(&xs, 42, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "push after clear succeeds");
    ticl_assert_eq(xs[0], 42, "array reusable after clear");

    array_int_deinit(&xs, a);
    ticl_assert_eq(xs, nullptr, "deinit nulls the pointer");

    ticl_allocator_arena_deinit(&arena_state);
}

TICL_TEST_CASE(clear_keeps_capacity_and_allows_reuse)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    int *xs = nullptr;
    TiclAllocResult res = array_int_init(&xs, 0, 8, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "init succeeds");
    for (int i = 0; i < 3; i++) {
        res = array_int_push_back(&xs, i + 1, a);
    }
    ticl_assert_eq(ticl_array_len(xs), 3, "setup: 3 elements");

    array_int_clear(xs);
    ticl_assert_eq(ticl_array_len(xs), 0, "clear resets len");
    ticl_assert_eq(ticl_array_cap(xs), 8, "clear keeps capacity");

    res = array_int_push_back(&xs, 42, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "push after clear succeeds");
    ticl_assert_eq(xs[0], 42, "array reusable after clear");
}

TICL_TEST_CASE(clear_zeroed_wipes_items)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    int *xs = nullptr;
    TiclAllocResult res = array_int_init(&xs, 0, 8, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "init succeeds");
    for (int i = 0; i < 4; i++) {
        res = array_int_push_back(&xs, 0xDEAD, a);
    }
    ticl_assert_eq(ticl_array_len(xs), 4, "setup: 4 elements");

    array_int_clear_zeroed(xs);
    ticl_assert_eq(ticl_array_len(xs), 0, "clear_zeroed resets len");
    ticl_assert_eq(ticl_array_cap(xs), 8, "clear_zeroed keeps capacity");
    int ok = 1;
    for (int i = 0; i < 4; i++) {
        ok = ok && xs[i] == 0; // slots are within capacity: readable
    }
    ticl_assert(ok, "former items are zeroed");
}

TICL_TEST_CASE(pop_back_lifo_and_zeroes_slot)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    int *xs = nullptr;
    TiclAllocResult res = array_int_init(&xs, 0, 4, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "init succeeds");
    for (int i = 1; i <= 3; i++) {
        res = array_int_push_back(&xs, i, a);
    }

    ticl_assert_eq(array_int_pop_back(xs), 3, "pop returns last element");
    ticl_assert_eq(ticl_array_len(xs), 2, "pop decrements len");
    ticl_assert_eq(xs[2], 0, "popped slot is zeroed");
    ticl_assert_eq(
        array_int_pop_back(xs), 2, "pop returns elements in LIFO order");
    ticl_assert_eq(
        array_int_pop_back(xs), 1, "pop returns elements in LIFO order");
    ticl_assert_eq(ticl_array_len(xs), 0, "popping all empties the array");
}

TICL_TEST_CASE(remove_stable_preserves_order)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    int *xs = nullptr;
    TiclAllocResult res = array_int_init(&xs, 0, 4, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "init succeeds");
    for (int i = 1; i <= 4; i++) {
        res = array_int_push_back(&xs, i, a);
    }

    ticl_assert_eq(
        array_int_remove_stable_at_idx(xs, 1), 2, "returns removed element");
    ticl_assert_eq(ticl_array_len(xs), 3, "len decremented");
    ticl_assert_eq(xs[0], 1, "prefix unchanged");
    ticl_assert_eq(xs[1], 3, "tail shifted down");
    ticl_assert_eq(xs[2], 4, "order preserved");
    ticl_assert_eq(xs[3], 0, "former tail slot zeroed");
}

TICL_TEST_CASE(remove_stable_last_element)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    int *xs = nullptr;
    TiclAllocResult res = array_int_init(&xs, 0, 4, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "init succeeds");
    res = array_int_push_back(&xs, 1, a);
    res = array_int_push_back(&xs, 2, a);

    ticl_assert_eq(
        array_int_remove_stable_at_idx(xs, 1), 2, "returns removed element");
    ticl_assert_eq(ticl_array_len(xs), 1, "len decremented");
    ticl_assert_eq(xs[0], 1, "remaining element untouched");
    ticl_assert_eq(xs[1], 0, "former tail slot zeroed");
}

TICL_TEST_CASE(swap_remove_moves_last_into_gap)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    int *xs = nullptr;
    TiclAllocResult res = array_int_init(&xs, 0, 4, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "init succeeds");
    for (int i = 1; i <= 4; i++) {
        res = array_int_push_back(&xs, i, a);
    }

    ticl_assert_eq(
        array_int_swap_remove_at_idx(xs, 1), 2, "returns removed element");
    ticl_assert_eq(ticl_array_len(xs), 3, "len decremented");
    ticl_assert_eq(xs[0], 1, "prefix unchanged");
    ticl_assert_eq(xs[1], 4, "last element moved into the gap");
    ticl_assert_eq(xs[2], 3, "other elements untouched");
    ticl_assert_eq(xs[3], 0, "former tail slot zeroed");
}

TICL_TEST_CASE(swap_remove_last_element)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    int *xs = nullptr;
    TiclAllocResult res = array_int_init(&xs, 0, 4, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "init succeeds");
    res = array_int_push_back(&xs, 1, a);
    res = array_int_push_back(&xs, 2, a);

    ticl_assert_eq(
        array_int_swap_remove_at_idx(xs, 1), 2, "returns removed element");
    ticl_assert_eq(ticl_array_len(xs), 1, "len decremented");
    ticl_assert_eq(xs[0], 1, "remaining element untouched");
}

TICL_TEST_CASE(slice_of_splits_array_into_ranges)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    int *xs = nullptr;
    TiclAllocResult res = array_int_init(&xs, 0, 8, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "init succeeds");
    for (int i = 0; i < 6; i++) {
        res = array_int_push_back(&xs, i * 10, a);
    }

    array_int_slice head = array_int_slice_of(xs, 0, 2);
    array_int_slice tail = array_int_slice_of(xs, 2, UINT64_MAX);
    ticl_assert_eq(head.len, 2, "head covers the first two items");
    ticl_assert_eq(tail.len, 4, "overlong len is clamped to the array");
    ticl_assert_eq(head.data, xs, "head starts at the array");
    ticl_assert_eq(tail.data, xs + 2, "tail starts after the head");
    ticl_assert_eq(array_int_slice_at(head, 1), 10, "at reads through");
    ticl_assert_eq(array_int_slice_at(tail, 3), 50, "at reads through");

    // slices alias the buffer: writes through one are visible in the other
    head.data[1] = 99;
    ticl_assert_eq(xs[1], 99, "slice write lands in the array");
}

TICL_TEST_CASE(slice_of_past_end_and_null_yield_empty)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    int *xs = nullptr;
    TiclAllocResult res = array_int_init(&xs, 0, 4, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "init succeeds");
    res = array_int_push_back(&xs, 1, a);

    array_int_slice s = array_int_slice_of(xs, 1, 3);
    ticl_assert_eq(s.len, 0, "offset == len yields an empty slice");
    s = array_int_slice_of(xs, 100, 3);
    ticl_assert_eq(s.len, 0, "offset past the end yields an empty slice");

    s = array_int_slice_of(nullptr, 0, 3);
    ticl_assert_eq(s.len, 0, "nullptr array yields an empty slice");
    ticl_assert_eq(s.data, nullptr, "nullptr array yields a null data ptr");
}

TICL_TEST_CASE(slice_sub_reslices_within_bounds)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    int *xs = nullptr;
    TiclAllocResult res = array_int_init(&xs, 0, 8, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "init succeeds");
    for (int i = 0; i < 5; i++) {
        res = array_int_push_back(&xs, i + 1, a);
    }

    array_int_slice s = array_int_slice_of(xs, 0, UINT64_MAX);
    array_int_slice mid = array_int_slice_sub(s, 1, 3);
    ticl_assert_eq(mid.len, 3, "sub-slice has requested len");
    ticl_assert_eq(mid.data, xs + 1, "sub-slice starts at the offset");
    ticl_assert_eq(array_int_slice_at(mid, 0), 2, "at reads through");

    mid = array_int_slice_sub(s, 3, UINT64_MAX);
    ticl_assert_eq(mid.len, 2, "overlong len is clamped to the slice");

    mid = array_int_slice_sub(s, 5, 1);
    ticl_assert_eq(mid.len, 0, "offset at the end yields an empty slice");
    mid = array_int_slice_sub(s, 99, 1);
    ticl_assert_eq(mid.len, 0, "offset past the end yields an empty slice");
}

TICL_TEST_CASE(slice_at_returns_element)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    int *xs = nullptr;
    TiclAllocResult res = array_int_init(&xs, 0, 4, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "init succeeds");
    for (int i = 0; i < 3; i++) {
        res = array_int_push_back(&xs, i * i, a);
    }

    array_int_slice s = array_int_slice_of(xs, 0, UINT64_MAX);
    ticl_assert_eq(array_int_slice_at(s, 0), 0, "first element");
    ticl_assert_eq(array_int_slice_at(s, 2), 4, "last element");
    // out-of-range access traps via assert, like pop_back on an empty array
}

TICL_TEST_CASE(deinit_nulls_pointer)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    int *xs = nullptr;
    TiclAllocResult res = array_int_init(&xs, 0, 4, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "init succeeds");

    array_int_deinit(&xs, a);
    ticl_assert_eq(xs, nullptr, "deinit nulls the pointer");

    array_int_deinit(&xs, a); // must not crash or touch the allocator
    ticl_assert_eq(xs, nullptr, "deinit of a null array is a noop");
}

TICL_TEST_SUITE(dynarray)
{
    TICL_RUN_TEST_CASE(init_basic);
    TICL_RUN_TEST_CASE(init_rejects_len_gt_cap);
    TICL_RUN_TEST_CASE(init_overaligned_type);
    TICL_RUN_TEST_CASE(ensure_capacity_exact_grows);
    TICL_RUN_TEST_CASE(ensure_capacity_exact_noop_below_cap);
    TICL_RUN_TEST_CASE(ensure_capacity_exact_oom_preserves_array);
    TICL_RUN_TEST_CASE(ensure_capacity_grows_geometrically);
    TICL_RUN_TEST_CASE(push_back_from_empty);
    TICL_RUN_TEST_CASE(push_back_oom_preserves_array);
    TICL_RUN_TEST_CASE(push_back_null_array_errors);
    TICL_RUN_TEST_CASE(clear_keeps_capacity_and_allows_reuse);
    TICL_RUN_TEST_CASE(clear_zeroed_wipes_items);
    TICL_RUN_TEST_CASE(pop_back_lifo_and_zeroes_slot);
    TICL_RUN_TEST_CASE(remove_stable_preserves_order);
    TICL_RUN_TEST_CASE(remove_stable_last_element);
    TICL_RUN_TEST_CASE(swap_remove_moves_last_into_gap);
    TICL_RUN_TEST_CASE(swap_remove_last_element);
    TICL_RUN_TEST_CASE(slice_of_splits_array_into_ranges);
    TICL_RUN_TEST_CASE(slice_of_past_end_and_null_yield_empty);
    TICL_RUN_TEST_CASE(slice_sub_reslices_within_bounds);
    TICL_RUN_TEST_CASE(slice_at_returns_element);
    TICL_RUN_TEST_CASE(deinit_nulls_pointer);
    TICL_RUN_TEST_CASE(libc_sanity);
    TICL_RUN_TEST_CASE(arena_sanity);
}
