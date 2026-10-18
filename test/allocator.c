#include <stdint.h>

#include "../include/allocator.h"
#include "../include/test.h"

TICL_TEST_CASE(libc_alloc_single)
{
    TiclAllocator a = ticl_allocator_libc_init();
    TiclAllocResult res = ticl_alloc(a, int);

    ticl_assert_eq(res.err, TiclAllocError_None, "alloc succeeds");
    ticl_assert_neq(res.ptr, NULL, "alloc returns non-null ptr");

    int *p = res.ptr;
    *p = 42;
    ticl_assert_eq(*p, 42, "allocated memory is writable and readable");

    ticl_free(a, p);
}

TICL_TEST_CASE(libc_alloc_array)
{
    TiclAllocator a = ticl_allocator_libc_init();
    TiclAllocResult res = ticl_alloc_n(a, int, 8);

    ticl_assert_eq(res.err, TiclAllocError_None, "alloc_n succeeds");
    ticl_assert_neq(res.ptr, NULL, "alloc_n returns non-null ptr");

    int *p = res.ptr;
    for (int i = 0; i < 8; i++) {
        p[i] = i * i;
    }
    int ok = 1;
    for (int i = 0; i < 8; i++) {
        ok = ok && p[i] == i * i;
    }
    ticl_assert(ok, "array contents survive write/read roundtrip");

    ticl_free_n(a, p, 8);
}

TICL_TEST_CASE(libc_alloc_zero_size)
{
    TiclAllocator a = ticl_allocator_libc_init();
    TiclAllocResult res = a.m->alloc(a.self, 0, 8);

    ticl_assert_eq(res.err, TiclAllocError_Overflow, "zero-size alloc errors");
    ticl_assert_eq(res.ptr, NULL, "zero-size alloc returns null ptr");
}

TICL_TEST_CASE(libc_alloc_n_overflow)
{
    TiclAllocator a = ticl_allocator_libc_init();
    TiclAllocResult res = ticl_alloc_n(a, int, SIZE_MAX);

    ticl_assert_eq(
        res.err, TiclAllocError_Overflow, "overflowing alloc_n errors");
    ticl_assert_eq(res.ptr, NULL, "overflowing alloc_n returns null ptr");
}

TICL_TEST_CASE(libc_realloc_grow)
{
    TiclAllocator a = ticl_allocator_libc_init();
    TiclAllocResult res = ticl_alloc_n(a, int, 4);
    ticl_assert_eq(res.err, TiclAllocError_None, "initial alloc succeeds");

    int *p = res.ptr;
    for (int i = 0; i < 4; i++) {
        p[i] = i + 1;
    }

    TiclAllocResult grown = a.m->realloc(
        a.self, p, 4 * sizeof(int), 16 * sizeof(int), alignof(int));
    ticl_assert_eq(grown.err, TiclAllocError_None, "realloc succeeds");
    ticl_assert_neq(grown.ptr, NULL, "realloc returns non-null ptr");

    int *q = grown.ptr;
    int ok = 1;
    for (int i = 0; i < 4; i++) {
        ok = ok && q[i] == i + 1;
    }
    ticl_assert(ok, "realloc preserves old contents");

    ticl_free_n(a, q, 16);
}

TICL_TEST_CASE(libc_realloc_zero_size)
{
    TiclAllocator a = ticl_allocator_libc_init();
    TiclAllocResult res = ticl_alloc(a, int);
    ticl_assert_eq(res.err, TiclAllocError_None, "initial alloc succeeds");

    TiclAllocResult shrunk =
        a.m->realloc(a.self, res.ptr, sizeof(int), 0, alignof(int));
    ticl_assert_eq(shrunk.err, TiclAllocError_Overflow, "realloc to 0 errors");
    ticl_assert_eq(shrunk.ptr, res.ptr, "original ptr preserved on error");

    ticl_free(a, res.ptr);
}

TICL_TEST_CASE(bump_alloc_single)
{
    static uint8_t buf[64];
    TiclAllocatorBump state;
    TiclAllocator a = ticl_allocator_bump_init(&state, buf, sizeof(buf));

    TiclAllocResult res = ticl_alloc(a, int);

    ticl_assert_eq(res.err, TiclAllocError_None, "alloc succeeds");
    ticl_assert_neq(res.ptr, NULL, "alloc returns non-null ptr");

    int *p = res.ptr;
    *p = 42;
    ticl_assert_eq(*p, 42, "allocated memory is writable and readable");

    // bump allocator: free is a no-op, memory is reclaimed all at once
    ticl_free(a, p);
}

TICL_TEST_CASE(bump_alloc_array)
{
    static uint8_t buf[64];
    TiclAllocatorBump state;
    TiclAllocator a = ticl_allocator_bump_init(&state, buf, sizeof(buf));

    TiclAllocResult res = ticl_alloc_n(a, int, 8);

    ticl_assert_eq(res.err, TiclAllocError_None, "alloc_n succeeds");
    ticl_assert_neq(res.ptr, NULL, "alloc_n returns non-null ptr");

    int *p = res.ptr;
    for (int i = 0; i < 8; i++) {
        p[i] = i * i;
    }
    int ok = 1;
    for (int i = 0; i < 8; i++) {
        ok = ok && p[i] == i * i;
    }
    ticl_assert(ok, "array contents survive write/read roundtrip");
}

TICL_TEST_CASE(bump_allocs_do_not_overlap)
{
    static uint8_t buf[64];
    TiclAllocatorBump state;
    TiclAllocator a = ticl_allocator_bump_init(&state, buf, sizeof(buf));

    TiclAllocResult first = ticl_alloc_n(a, int, 4);
    TiclAllocResult second = ticl_alloc_n(a, int, 4);
    ticl_assert_eq(first.err, TiclAllocError_None, "first alloc succeeds");
    ticl_assert_eq(second.err, TiclAllocError_None, "second alloc succeeds");

    int *p = first.ptr;
    int *q = second.ptr;
    for (int i = 0; i < 4; i++) {
        p[i] = i + 1;
    }
    for (int i = 0; i < 4; i++) {
        q[i] = 100 + i;
    }

    int ok = 1;
    for (int i = 0; i < 4; i++) {
        ok = ok && p[i] == i + 1 && q[i] == 100 + i;
    }
    ticl_assert(ok, "consecutive allocations do not overlap");
}

TICL_TEST_CASE(bump_alignment)
{
    static uint8_t buf[64];
    TiclAllocatorBump state;
    TiclAllocator a = ticl_allocator_bump_init(&state, buf, sizeof(buf));

    // misalign the bump pointer with a 1-byte allocation
    TiclAllocResult byte = ticl_alloc(a, char);
    ticl_assert_eq(byte.err, TiclAllocError_None, "char alloc succeeds");

    TiclAllocResult res = ticl_alloc(a, uint64_t);
    ticl_assert_eq(res.err, TiclAllocError_None, "aligned alloc succeeds");
    ticl_assert_eq((uintptr_t)res.ptr % alignof(uint64_t), 0,
        "returned ptr respects alignment");
    ticl_assert((res.ptr > byte.ptr), "aligned alloc lands after the char");
}

TICL_TEST_CASE(bump_misaligned_buffer)
{
    // a buffer that is not itself aligned must still yield aligned pointers
    static uint8_t storage[72];
    uint8_t *buf = storage + 1;
    TiclAllocatorBump state;
    TiclAllocator a = ticl_allocator_bump_init(&state, buf, 71);

    TiclAllocResult res = ticl_alloc(a, uint64_t);
    ticl_assert_eq(res.err, TiclAllocError_None, "alloc succeeds");
    ticl_assert_eq((uintptr_t)res.ptr % alignof(uint64_t), 0,
        "returned ptr is aligned despite misaligned buffer");

    uint64_t *p = res.ptr;
    *p = 42;
    ticl_assert_eq(*p, 42, "aligned memory is writable and readable");
}

TICL_TEST_CASE(bump_alloc_zero_size)
{
    static uint8_t buf[64];
    TiclAllocatorBump state;
    TiclAllocator a = ticl_allocator_bump_init(&state, buf, sizeof(buf));

    TiclAllocResult res = a.m->alloc(a.self, 0, 8);

    ticl_assert_eq(res.err, TiclAllocError_Overflow, "zero-size alloc errors");
    ticl_assert_eq(res.ptr, NULL, "zero-size alloc returns null ptr");
}

TICL_TEST_CASE(bump_oom)
{
    static uint8_t buf[32];
    TiclAllocatorBump state;
    TiclAllocator a = ticl_allocator_bump_init(&state, buf, sizeof(buf));

    TiclAllocResult res = ticl_alloc_n(a, uint8_t, 33);
    ticl_assert_eq(res.err, TiclAllocError_OOM, "oversized alloc errors");
    ticl_assert_eq(res.ptr, NULL, "oversized alloc returns null ptr");

    TiclAllocResult fill = ticl_alloc_n(a, uint8_t, 32);
    ticl_assert_eq(fill.err, TiclAllocError_None, "exact-fit alloc succeeds");

    TiclAllocResult over = ticl_alloc(a, uint8_t);
    ticl_assert_eq(over.err, TiclAllocError_OOM, "full allocator errors");

    // a failed alloc must not consume space: the state is still usable
    TiclAllocator b = ticl_allocator_bump_init(&state, buf, sizeof(buf));
    TiclAllocResult again = ticl_alloc_n(b, uint8_t, 32);
    ticl_assert_eq(again.err, TiclAllocError_None, "re-init resets the state");
}

TICL_TEST_CASE(bump_realloc_last_inplace)
{
    static uint8_t buf[64];
    TiclAllocatorBump state;
    TiclAllocator a = ticl_allocator_bump_init(&state, buf, sizeof(buf));

    TiclAllocResult res = ticl_alloc_n(a, int, 4);
    ticl_assert_eq(res.err, TiclAllocError_None, "initial alloc succeeds");

    int *p = res.ptr;
    for (int i = 0; i < 4; i++) {
        p[i] = i + 1;
    }

    TiclAllocResult grown =
        a.m->realloc(a.self, p, 4 * sizeof(int), 8 * sizeof(int), alignof(int));
    ticl_assert_eq(grown.err, TiclAllocError_None, "realloc succeeds");
    ticl_assert_eq(
        grown.ptr, res.ptr, "realloc of last allocation extends in place");

    int *q = grown.ptr;
    int ok = 1;
    for (int i = 0; i < 4; i++) {
        ok = ok && q[i] == i + 1;
    }
    ticl_assert(ok, "in-place realloc preserves old contents");

    // space freed by a shrink is reusable
    TiclAllocResult shrunk =
        a.m->realloc(a.self, q, 8 * sizeof(int), sizeof(int), alignof(int));
    ticl_assert_eq(shrunk.err, TiclAllocError_None, "shrink succeeds");
    ticl_assert_eq(
        state.used, sizeof(int), "shrinking the last alloc releases space");
}

TICL_TEST_CASE(bump_realloc_copies)
{
    static uint8_t buf[64];
    TiclAllocatorBump state;
    TiclAllocator a = ticl_allocator_bump_init(&state, buf, sizeof(buf));

    TiclAllocResult res = ticl_alloc_n(a, int, 4);
    ticl_assert_eq(res.err, TiclAllocError_None, "initial alloc succeeds");

    int *p = res.ptr;
    for (int i = 0; i < 4; i++) {
        p[i] = i + 1;
    }

    // p is no longer the last allocation, so realloc must move and copy
    TiclAllocResult blocker = ticl_alloc(a, int);
    ticl_assert_eq(blocker.err, TiclAllocError_None, "blocker alloc succeeds");

    TiclAllocResult grown =
        a.m->realloc(a.self, p, 4 * sizeof(int), 8 * sizeof(int), alignof(int));
    ticl_assert_eq(grown.err, TiclAllocError_None, "realloc succeeds");
    ticl_assert_neq(grown.ptr, res.ptr, "realloc of old allocation moves it");

    int *q = grown.ptr;
    int ok = 1;
    for (int i = 0; i < 4; i++) {
        ok = ok && q[i] == i + 1;
    }
    ticl_assert(ok, "moved realloc copies old contents");
}

TICL_TEST_CASE(bump_realloc_zero_size)
{
    static uint8_t buf[64];
    TiclAllocatorBump state;
    TiclAllocator a = ticl_allocator_bump_init(&state, buf, sizeof(buf));

    TiclAllocResult res = ticl_alloc(a, int);
    ticl_assert_eq(res.err, TiclAllocError_None, "initial alloc succeeds");

    TiclAllocResult shrunk =
        a.m->realloc(a.self, res.ptr, sizeof(int), 0, alignof(int));
    ticl_assert_eq(shrunk.err, TiclAllocError_Overflow, "realloc to 0 errors");
    ticl_assert_eq(shrunk.ptr, res.ptr, "original ptr preserved on error");
}

TICL_TEST_CASE(bump_realloc_oom)
{
    static uint8_t buf[16];
    TiclAllocatorBump state;
    TiclAllocator a = ticl_allocator_bump_init(&state, buf, sizeof(buf));

    TiclAllocResult res = ticl_alloc_n(a, uint8_t, 8);
    ticl_assert_eq(res.err, TiclAllocError_None, "initial alloc succeeds");

    TiclAllocResult grown =
        a.m->realloc(a.self, res.ptr, 8, 64, alignof(uint8_t));
    ticl_assert_eq(grown.err, TiclAllocError_OOM, "realloc beyond cap errors");

    // old allocation is untouched and still readable
    uint8_t *p = res.ptr;
    *p = 7;
    ticl_assert_eq(*p, 7, "original allocation survives failed realloc");
}

TICL_TEST_MAIN()
{
    TICL_RUN_TEST_CASE(libc_alloc_single);
    TICL_RUN_TEST_CASE(libc_alloc_array);
    TICL_RUN_TEST_CASE(libc_alloc_zero_size);
    TICL_RUN_TEST_CASE(libc_alloc_n_overflow);
    TICL_RUN_TEST_CASE(libc_realloc_grow);
    TICL_RUN_TEST_CASE(libc_realloc_zero_size);
    TICL_RUN_TEST_CASE(bump_alloc_single);
    TICL_RUN_TEST_CASE(bump_alloc_array);
    TICL_RUN_TEST_CASE(bump_allocs_do_not_overlap);
    TICL_RUN_TEST_CASE(bump_alignment);
    TICL_RUN_TEST_CASE(bump_misaligned_buffer);
    TICL_RUN_TEST_CASE(bump_alloc_zero_size);
    TICL_RUN_TEST_CASE(bump_oom);
    TICL_RUN_TEST_CASE(bump_realloc_last_inplace);
    TICL_RUN_TEST_CASE(bump_realloc_copies);
    TICL_RUN_TEST_CASE(bump_realloc_zero_size);
    TICL_RUN_TEST_CASE(bump_realloc_oom);
}
