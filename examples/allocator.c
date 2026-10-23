/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include "../include/allocator.h"
#include <inttypes.h>
#include <stdio.h>

int main(void)
{
    // an allocator bundles a vtable with user data; the libc allocator needs
    // no state and just forwards to malloc/realloc/free
    TiclAllocator a = ticl_allocator_libc_init();

    // allocate a single item
    TiclAllocResult res = ticl_alloc(a, int);
    if (res.err != TiclAllocError_None) {
        fputs("allocation failed\n", stderr);
        return 1;
    }
    int *x = res.ptr;
    *x = 42;
    printf("single: %d\n", *x);
    ticl_free(a, x);

    // allocate an array of n items
    res = ticl_alloc_n(a, int, 4);
    if (res.err != TiclAllocError_None) {
        fputs("allocation failed\n", stderr);
        return 1;
    }
    int *arr = res.ptr;
    for (int i = 0; i < 4; i++) {
        arr[i] = i * i;
    }

    // grow it via the interface directly; old contents are preserved
    res = a.m->realloc(
        a.self, arr, 4 * sizeof(int), 8 * sizeof(int), alignof(int));
    if (res.err != TiclAllocError_None) {
        fputs("reallocation failed\n", stderr);
        ticl_free_n(a, arr, 4);
        return 1;
    }
    arr = res.ptr;
    printf("array:");
    for (int i = 0; i < 4; i++) {
        printf(" %d", arr[i]);
    }
    putchar('\n');
    ticl_free_n(a, arr, 8);

    // the bump allocator serves allocations from a caller-provided buffer;
    // state and buffer must both outlive the allocator handle
    static uint8_t buf[256];
    TiclAllocatorBump state;
    TiclAllocator bump = ticl_allocator_bump_init(&state, buf, sizeof(buf));

    // allocations are just pointer bumps: fast, but never freed individually.
    // reclaim everything at once by re-initializing the state
    res = ticl_alloc_n(bump, int, 16);
    if (res.err != TiclAllocError_None) {
        fputs("bump allocation failed\n", stderr);
        return 1;
    }
    arr = res.ptr;
    for (int i = 0; i < 16; i++) {
        arr[i] = i * i;
    }

    // growing the most recent allocation extends it in place
    res = bump.m->realloc(
        bump.self, arr, 16 * sizeof(int), 32 * sizeof(int), alignof(int));
    if (res.err != TiclAllocError_None) {
        fputs("bump reallocation failed\n", stderr);
        return 1;
    }
    arr = res.ptr;
    printf("bump array:");
    for (int i = 0; i < 16; i++) {
        printf(" %d", arr[i]);
    }
    putchar('\n');
    printf(
        "bump used: %" PRIu64 " of %" PRIu64 " bytes\n", state.used, state.cap);

    // reset invalidates every pointer handed out so far and makes the whole
    // buffer reusable; this is how a bump allocator "frees"
    ticl_allocator_bump_reset(&state);
    printf("bump used after reset: %" PRIu64 "\n", state.used);

    res = ticl_alloc(bump, int);
    if (res.err != TiclAllocError_None) {
        fputs("bump allocation after reset failed\n", stderr);
        return 1;
    }
    int *y = res.ptr;
    *y = 7;
    printf("after reset: %d\n", *y);

    // a scratch allocator checkpoints the bump allocator's state for a
    // temporary scope: allocate freely through it, then reset to hand the
    // space back to the backing allocator in one go
    TiclAllocatorBumpScratch scratch_state;
    TiclAllocator scratch =
        ticl_allocator_bump_scratch_init(&scratch_state, &state);

    res = ticl_alloc_n(scratch, int, 8);
    if (res.err != TiclAllocError_None) {
        fputs("scratch allocation failed\n", stderr);
        return 1;
    }
    arr = res.ptr;
    for (int i = 0; i < 8; i++) {
        arr[i] = i + i;
    }
    printf("scratch used: %" PRIu64 " of %" PRIu64 " bytes\n", state.used,
        state.cap);

    // mandatory: reset the scratch before using the backing allocator again.
    // *y (allocated before the scratch) stays valid; arr does not
    ticl_allocator_bump_scratch_reset(&scratch_state);
    printf("bump used after scratch reset: %" PRIu64 "\n", state.used);
    printf("outer allocation still alive: %d\n", *y);

    // gcc/clang only: the scoped macro declares the state and handle for you
    // and runs the mandatory reset automatically when the scope is left, via
    // a cleanup attribute. the preprocessor removes this section for other
    // compilers, where the macros are not defined anyway
#if defined(__GNUC__) || defined(__clang__)
    {
        ticl_bump_scratch_scoped(scoped, &state);
        res = ticl_alloc_n(scoped, int, 4);
        if (res.err != TiclAllocError_None) {
            fputs("scoped scratch allocation failed\n", stderr);
            return 1;
        }
        printf("bump used inside scoped scratch: %" PRIu64 "\n", state.used);
    }
    printf("bump used after scoped scratch: %" PRIu64 "\n", state.used);
#endif

    // the arena is a bump allocator that grows: it mmaps a new, doubly-sized
    // node whenever the current one runs out. capacity 0 defaults to one
    // memory page
    TiclAllocatorArena arena;
    TiclAllocator ar = ticl_allocator_arena_init(&arena, 0);

    // small allocations just bump within the current node
    res = ticl_alloc(ar, int);
    if (res.err != TiclAllocError_None) {
        fputs("arena allocation failed\n", stderr);
        return 1;
    }
    int *z = res.ptr;
    *z = 11;

    // an allocation bigger than the node grows the arena instead of failing
    res = ticl_alloc_n(ar, uint8_t, 100000);
    if (res.err != TiclAllocError_None) {
        fputs("arena growth failed\n", stderr);
        return 1;
    }
    printf("arena nodes after big alloc: %s\n",
        arena.head != arena.tail ? "more than one" : "one");

    // arena scratch works like bump scratch, checkpointing the node chain
    TiclAllocatorArenaScratch arena_scratch_state;
    TiclAllocator arena_scratch =
        ticl_allocator_arena_scratch_init(&arena_scratch_state, &arena);

    res = ticl_alloc_n(arena_scratch, int, 8);
    if (res.err != TiclAllocError_None) {
        fputs("arena scratch allocation failed\n", stderr);
        return 1;
    }
    arr = res.ptr;
    for (int i = 0; i < 8; i++) {
        arr[i] = i + i;
    }

    // mandatory: reset before using the arena again; z stays valid
    ticl_allocator_arena_scratch_reset(&arena_scratch_state);
    printf("arena allocation still alive: %d\n", *z);

    // same scoped convenience for arena scratches; gcc/clang only
#if defined(__GNUC__) || defined(__clang__)
    {
        ticl_arena_scratch_scoped(scoped_arena, &arena);
        res = ticl_alloc_n(scoped_arena, int, 4);
        if (res.err != TiclAllocError_None) {
            fputs("scoped arena scratch allocation failed\n", stderr);
            return 1;
        }
        printf("arena used inside scoped scratch: %" PRIu64 "\n",
            arena.tail->backing_allocator.used);
    }
    printf("arena used after scoped scratch: %" PRIu64 "\n",
        arena.tail->backing_allocator.used);
#endif

    // deinit unmaps every node; use reset instead if you want to keep the
    // largest node and reuse the arena
    ticl_allocator_arena_deinit(&arena);

    return 0;
}
