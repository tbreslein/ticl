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

TICL_TEST_MAIN()
{
    TICL_RUN_TEST_CASE(libc_alloc_single);
    TICL_RUN_TEST_CASE(libc_alloc_array);
    TICL_RUN_TEST_CASE(libc_alloc_zero_size);
    TICL_RUN_TEST_CASE(libc_alloc_n_overflow);
    TICL_RUN_TEST_CASE(libc_realloc_grow);
    TICL_RUN_TEST_CASE(libc_realloc_zero_size);
}
