#include <stdint.h>

#include "../include/allocator.h"
#include "../include/test.h"

static int ticl_test_all_zero(const void *ptr, size_t n)
{
    const uint8_t *p = ptr;
    for (size_t i = 0; i < n; i++) {
        if (p[i] != 0) {
            return 0;
        }
    }
    return 1;
}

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

    ticl_free(a, (int *)res.ptr);
}

// libc realloc does not preserve alignment beyond alignof(max_align_t), so
// the allocator moves memory manually for over-aligned requests; this is the
// sanity layer for that path (alignof(max_align_t) is 8 on aarch64-darwin,
// so align=32 always exercises it)
TICL_TEST_CASE(libc_overaligned_alloc_realloc)
{
    TiclAllocator a = ticl_allocator_libc_init();
    const uint64_t align = 32;

    TiclAllocResult res = a.m->alloc(a.self, 64, align);
    ticl_assert_eq(res.err, TiclAllocError_None, "over-aligned alloc succeeds");
    ticl_assert_eq((uintptr_t)res.ptr % align, 0, "alloc is 32-aligned");
    ticl_assert(
        ticl_test_all_zero(res.ptr, 64), "over-aligned alloc is zeroed");

    memset(res.ptr, 0xAB, 64);

    TiclAllocResult grown = a.m->realloc(a.self, res.ptr, 64, 256, align);
    ticl_assert_eq(
        grown.err, TiclAllocError_None, "over-aligned grow succeeds");
    ticl_assert_eq((uintptr_t)grown.ptr % align, 0, "grow stays 32-aligned");
    const uint8_t *p = grown.ptr;
    int ok = 1;
    for (int i = 0; i < 64; i++) {
        ok = ok && p[i] == 0xAB;
    }
    ticl_assert(ok, "grow preserves old contents");

    TiclAllocResult shrunk = a.m->realloc(a.self, grown.ptr, 256, 16, align);
    ticl_assert_eq(
        shrunk.err, TiclAllocError_None, "over-aligned shrink succeeds");
    ticl_assert_eq((uintptr_t)shrunk.ptr % align, 0, "shrink stays 32-aligned");
    p = shrunk.ptr;
    ok = 1;
    for (int i = 0; i < 16; i++) {
        ok = ok && p[i] == 0xAB;
    }
    ticl_assert(ok, "shrink preserves contents prefix");

    TiclAllocResult zeroed = a.m->realloc(a.self, shrunk.ptr, 16, 0, align);
    ticl_assert_eq(zeroed.err, TiclAllocError_Overflow, "realloc to 0 errors");
    ticl_assert_eq(zeroed.ptr, shrunk.ptr, "original ptr preserved on error");

    a.m->free(a.self, shrunk.ptr, 16, align);
}

TICL_TEST_CASE(libc_alloc_zeroed)
{
    TiclAllocator a = ticl_allocator_libc_init();
    TiclAllocResult res = ticl_alloc_n(a, uint8_t, 64);
    ticl_assert_eq(res.err, TiclAllocError_None, "alloc succeeds");
    ticl_assert(ticl_test_all_zero(res.ptr, 64), "fresh alloc is zeroed");

    ticl_free_n(a, (uint8_t *)res.ptr, 64);
}

TICL_TEST_CASE(bump_alloc_zeroed)
{
    static uint8_t buf[64];
    // a dirty caller-provided buffer must still yield zeroed allocations
    memset(buf, 0xFF, sizeof(buf));
    TiclAllocatorBump state;
    TiclAllocator a = ticl_allocator_bump_init(&state, buf, sizeof(buf));

    TiclAllocResult res = ticl_alloc_n(a, uint8_t, 32);
    ticl_assert_eq(res.err, TiclAllocError_None, "alloc succeeds");
    ticl_assert(
        ticl_test_all_zero(res.ptr, 32), "alloc from dirty buffer is zeroed");
}

TICL_TEST_CASE(bump_reset_rezeroes)
{
    static uint8_t buf[64];
    TiclAllocatorBump state;
    TiclAllocator a = ticl_allocator_bump_init(&state, buf, sizeof(buf));

    TiclAllocResult first = ticl_alloc_n(a, uint8_t, 32);
    ticl_assert_eq(first.err, TiclAllocError_None, "alloc succeeds");
    memset(first.ptr, 0xFF, 32);

    ticl_allocator_bump_reset(&state);
    TiclAllocResult second = ticl_alloc_n(a, uint8_t, 32);
    ticl_assert_eq(second.ptr, first.ptr, "reset reuses the same memory");
    ticl_assert(ticl_test_all_zero(second.ptr, 32),
        "memory reclaimed by reset is re-zeroed");
}

TICL_TEST_CASE(bump_realloc_shrink_rezeroes_tail)
{
    static uint8_t buf[64];
    TiclAllocatorBump state;
    TiclAllocator a = ticl_allocator_bump_init(&state, buf, sizeof(buf));

    TiclAllocResult res = ticl_alloc_n(a, uint8_t, 32);
    ticl_assert_eq(res.err, TiclAllocError_None, "alloc succeeds");
    memset(res.ptr, 0xFF, 32);

    // shrinking the last allocation in place releases a dirty tail
    TiclAllocResult shrunk =
        a.m->realloc(a.self, res.ptr, 32, 8, alignof(uint8_t));
    ticl_assert_eq(shrunk.err, TiclAllocError_None, "shrink succeeds");

    TiclAllocResult tail = ticl_alloc_n(a, uint8_t, 24);
    ticl_assert_eq(tail.err, TiclAllocError_None, "tail alloc succeeds");
    ticl_assert(ticl_test_all_zero(tail.ptr, 24),
        "tail released by shrink is re-zeroed");
}

TICL_TEST_CASE(bump_scratch_reset_rezeroes)
{
    static uint8_t buf[64];
    TiclAllocatorBump backing;
    TiclAllocator bump = ticl_allocator_bump_init(&backing, buf, sizeof(buf));

    TiclAllocatorBumpScratch scratch_state;
    TiclAllocator scratch =
        ticl_allocator_bump_scratch_init(&scratch_state, &backing);

    TiclAllocResult inner = ticl_alloc_n(scratch, uint8_t, 32);
    ticl_assert_eq(inner.err, TiclAllocError_None, "scratch alloc succeeds");
    memset(inner.ptr, 0xFF, 32);

    ticl_allocator_bump_scratch_reset(&scratch_state);
    TiclAllocResult reuse = ticl_alloc_n(bump, uint8_t, 32);
    ticl_assert_eq(reuse.ptr, inner.ptr, "reset reuses the scratch span");
    ticl_assert(ticl_test_all_zero(reuse.ptr, 32),
        "span reclaimed by scratch reset is re-zeroed");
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

TICL_TEST_CASE(bump_reset)
{
    static uint8_t buf[64];
    TiclAllocatorBump state;
    TiclAllocator a = ticl_allocator_bump_init(&state, buf, sizeof(buf));

    TiclAllocResult first = ticl_alloc_n(a, int, 8);
    ticl_assert_eq(first.err, TiclAllocError_None, "initial alloc succeeds");
    ticl_assert_gt(state.used, 0, "bump pointer has advanced");

    ticl_allocator_bump_reset(&state);
    ticl_assert_eq(state.used, 0, "reset zeroes the bump pointer");

    // the whole buffer is reusable, starting from the front
    TiclAllocResult second = ticl_alloc_n(a, int, 8);
    ticl_assert_eq(
        second.err, TiclAllocError_None, "post-reset alloc succeeds");
    ticl_assert_eq(second.ptr, first.ptr, "post-reset alloc reuses the front");

    // and the full capacity is available again
    ticl_allocator_bump_reset(&state);
    TiclAllocResult fill = ticl_alloc_n(a, uint8_t, sizeof(buf));
    ticl_assert_eq(
        fill.err, TiclAllocError_None, "full capacity available after reset");
}

TICL_TEST_CASE(bump_scratch_alloc)
{
    static uint8_t buf[64];
    TiclAllocatorBump backing;
    TiclAllocator bump = ticl_allocator_bump_init(&backing, buf, sizeof(buf));

    TiclAllocResult outer = ticl_alloc(bump, int);
    ticl_assert_eq(outer.err, TiclAllocError_None, "outer alloc succeeds");
    *(int *)outer.ptr = 42;

    TiclAllocatorBumpScratch scratch_state;
    TiclAllocator scratch =
        ticl_allocator_bump_scratch_init(&scratch_state, &backing);

    TiclAllocResult inner = ticl_alloc_n(scratch, int, 4);
    ticl_assert_eq(inner.err, TiclAllocError_None, "scratch alloc succeeds");

    int *p = inner.ptr;
    for (int i = 0; i < 4; i++) {
        p[i] = i + 1;
    }
    ticl_assert((*(int *)outer.ptr == 42),
        "scratch allocations do not clobber outer allocations");
    ticl_assert_gt(backing.used, sizeof(int), "scratch advances the backing");
}

TICL_TEST_CASE(bump_scratch_reset_restores)
{
    static uint8_t buf[64];
    TiclAllocatorBump backing;
    TiclAllocator bump = ticl_allocator_bump_init(&backing, buf, sizeof(buf));

    TiclAllocResult outer = ticl_alloc_n(bump, int, 4);
    ticl_assert_eq(outer.err, TiclAllocError_None, "outer alloc succeeds");
    int *o = outer.ptr;
    for (int i = 0; i < 4; i++) {
        o[i] = i + 1;
    }
    size_t checkpoint = backing.used;

    TiclAllocatorBumpScratch scratch_state;
    TiclAllocator scratch =
        ticl_allocator_bump_scratch_init(&scratch_state, &backing);

    TiclAllocResult inner = ticl_alloc_n(scratch, int, 8);
    ticl_assert_eq(inner.err, TiclAllocError_None, "scratch alloc succeeds");

    ticl_allocator_bump_scratch_reset(&scratch_state);
    ticl_assert_eq(backing.used, checkpoint, "reset restores the checkpoint");

    int ok = 1;
    for (int i = 0; i < 4; i++) {
        ok = ok && o[i] == i + 1;
    }
    ticl_assert(ok, "pre-checkpoint allocations survive the reset");

    // the reclaimed space is reused from the checkpoint on
    TiclAllocResult reuse = ticl_alloc_n(bump, int, 8);
    ticl_assert_eq(reuse.err, TiclAllocError_None, "post-reset alloc succeeds");
    ticl_assert_eq(
        reuse.ptr, inner.ptr, "reclaimed space is reused from the checkpoint");
}

TICL_TEST_CASE(bump_scratch_nested)
{
    static uint8_t buf[128];
    TiclAllocatorBump backing;
    TiclAllocator bump = ticl_allocator_bump_init(&backing, buf, sizeof(buf));

    TiclAllocResult outer = ticl_alloc(bump, int);
    ticl_assert_eq(outer.err, TiclAllocError_None, "outer alloc succeeds");

    TiclAllocatorBumpScratch s1_state;
    TiclAllocator s1 = ticl_allocator_bump_scratch_init(&s1_state, &backing);
    size_t cp1 = backing.used;

    TiclAllocResult a1 = ticl_alloc_n(s1, int, 4);
    ticl_assert_eq(a1.err, TiclAllocError_None, "first scratch alloc succeeds");

    TiclAllocatorBumpScratch s2_state;
    TiclAllocator s2 = ticl_allocator_bump_scratch_init(&s2_state, &backing);
    size_t cp2 = backing.used;

    TiclAllocResult a2 = ticl_alloc_n(s2, int, 4);
    ticl_assert_eq(
        a2.err, TiclAllocError_None, "second scratch alloc succeeds");

    // unwinding must happen in reverse order: innermost scratch first
    ticl_allocator_bump_scratch_reset(&s2_state);
    ticl_assert_eq(backing.used, cp2, "inner reset restores its checkpoint");

    ticl_allocator_bump_scratch_reset(&s1_state);
    ticl_assert_eq(backing.used, cp1, "outer reset restores its checkpoint");
}

TICL_TEST_CASE(bump_scratch_realloc)
{
    static uint8_t buf[64];
    TiclAllocatorBump backing;
    (void)ticl_allocator_bump_init(&backing, buf, sizeof(buf));

    TiclAllocatorBumpScratch scratch_state;
    TiclAllocator scratch =
        ticl_allocator_bump_scratch_init(&scratch_state, &backing);

    TiclAllocResult res = ticl_alloc_n(scratch, int, 4);
    ticl_assert_eq(res.err, TiclAllocError_None, "initial alloc succeeds");

    int *p = res.ptr;
    for (int i = 0; i < 4; i++) {
        p[i] = i + 1;
    }

    // realloc forwards to the backing allocator; the scratch allocation is
    // the last one, so it extends in place
    TiclAllocResult grown = scratch.m->realloc(
        scratch.self, p, 4 * sizeof(int), 8 * sizeof(int), alignof(int));
    ticl_assert_eq(grown.err, TiclAllocError_None, "realloc succeeds");
    ticl_assert_eq(grown.ptr, res.ptr, "realloc extends in place");

    int *q = grown.ptr;
    int ok = 1;
    for (int i = 0; i < 4; i++) {
        ok = ok && q[i] == i + 1;
    }
    ticl_assert(ok, "realloc preserves old contents");

    ticl_allocator_bump_scratch_reset(&scratch_state);
    ticl_assert_eq(backing.used, 0, "reset reclaims the grown allocation");
}

TICL_TEST_CASE(bump_scratch_oom)
{
    static uint8_t buf[16];
    TiclAllocatorBump backing;
    TiclAllocator bump = ticl_allocator_bump_init(&backing, buf, sizeof(buf));

    TiclAllocResult outer = ticl_alloc_n(bump, uint8_t, 8);
    ticl_assert_eq(outer.err, TiclAllocError_None, "outer alloc succeeds");

    TiclAllocatorBumpScratch scratch_state;
    TiclAllocator scratch =
        ticl_allocator_bump_scratch_init(&scratch_state, &backing);

    TiclAllocResult res = ticl_alloc_n(scratch, uint8_t, 9);
    ticl_assert_eq(
        res.err, TiclAllocError_OOM, "scratch sees the remaining capacity");

    TiclAllocResult fits = ticl_alloc_n(scratch, uint8_t, 8);
    ticl_assert_eq(fits.err, TiclAllocError_None, "alloc that fits succeeds");
}

TICL_TEST_CASE(arena_alloc_single)
{
    TiclAllocatorArena arena;
    TiclAllocator a = ticl_allocator_arena_init(&arena, 0);

    TiclAllocResult res = ticl_alloc(a, int);
    ticl_assert_eq(res.err, TiclAllocError_None, "alloc succeeds");
    ticl_assert_neq(res.ptr, NULL, "alloc returns non-null ptr");

    int *p = res.ptr;
    *p = 42;
    ticl_assert_eq(*p, 42, "allocated memory is writable and readable");

    ticl_allocator_arena_deinit(&arena);
}

TICL_TEST_CASE(arena_alloc_zero_size)
{
    TiclAllocatorArena arena;
    TiclAllocator a = ticl_allocator_arena_init(&arena, 0);

    TiclAllocResult res = a.m->alloc(a.self, 0, 8);
    ticl_assert_eq(res.err, TiclAllocError_Overflow, "zero-size alloc errors");
    ticl_assert_eq(res.ptr, NULL, "zero-size alloc returns null ptr");

    ticl_allocator_arena_deinit(&arena);
}

TICL_TEST_CASE(arena_growth)
{
    // small capacity forces the arena to add nodes
    TiclAllocatorArena arena;
    TiclAllocator a = ticl_allocator_arena_init(&arena, 256);

    TiclAllocResult first = ticl_alloc_n(a, uint8_t, 200);
    ticl_assert_eq(first.err, TiclAllocError_None, "first alloc succeeds");
    ticl_assert_eq(arena.head, arena.tail, "one node suffices initially");

    uint8_t *p = first.ptr;
    for (int i = 0; i < 200; i++) {
        p[i] = (uint8_t)i;
    }

    TiclAllocResult second = ticl_alloc_n(a, uint8_t, 200);
    ticl_assert_eq(second.err, TiclAllocError_None, "growing alloc succeeds");
    ticl_assert_neq(
        arena.head, arena.tail, "a second node was added on growth");

    int ok = 1;
    for (int i = 0; i < 200; i++) {
        ok = ok && p[i] == (uint8_t)i;
    }
    ticl_assert(ok, "old node contents survive growth");

    ticl_allocator_arena_deinit(&arena);
}

TICL_TEST_CASE(arena_big_alloc)
{
    // an allocation larger than the doubled capacity must still succeed:
    // the new node grows to fit
    TiclAllocatorArena arena;
    TiclAllocator a = ticl_allocator_arena_init(&arena, 256);

    TiclAllocResult res = ticl_alloc_n(a, uint8_t, 4096);
    ticl_assert_eq(res.err, TiclAllocError_None, "oversized alloc succeeds");

    uint8_t *p = res.ptr;
    for (int i = 0; i < 4096; i++) {
        p[i] = (uint8_t)(i % 251);
    }
    int ok = 1;
    for (int i = 0; i < 4096; i++) {
        ok = ok && p[i] == (uint8_t)(i % 251);
    }
    ticl_assert(ok, "oversized allocation is fully usable");

    ticl_allocator_arena_deinit(&arena);
}

TICL_TEST_CASE(arena_big_alloc_aligned)
{
    // grow-to-fit must reserve worst-case alignment padding: the node header
    // is 40 bytes, so the usable region inside a fresh mapping is not
    // 16-aligned, and an exactly-sized node would fail to fit the padding
    struct Aligned16
    {
        alignas(16) uint8_t b;
    };
    ticl_assert_eq(alignof(struct Aligned16), 16, "test type is 16-aligned");

    TiclAllocatorArena arena;
    TiclAllocator a = ticl_allocator_arena_init(&arena, 256);

    // 512 + header exceeds the doubled capacity (2 * 216), forcing a
    // grow-to-fit node whose usable size is barely the allocation size
    TiclAllocResult res = ticl_alloc_n(a, struct Aligned16, 32);
    ticl_assert_eq(
        res.err, TiclAllocError_None, "aligned grow-to-fit alloc succeeds");
    ticl_assert_eq((uintptr_t)res.ptr % 16, 0, "returned ptr is 16-aligned");

    ticl_allocator_arena_deinit(&arena);
}

TICL_TEST_CASE(arena_realloc)
{
    TiclAllocatorArena arena;
    TiclAllocator a = ticl_allocator_arena_init(&arena, 512);

    TiclAllocResult res = ticl_alloc_n(a, int, 25);
    ticl_assert_eq(res.err, TiclAllocError_None, "initial alloc succeeds");

    int *p = res.ptr;
    for (int i = 0; i < 25; i++) {
        p[i] = i + 1;
    }

    // growing the last allocation within the node extends it in place
    TiclAllocResult grown = a.m->realloc(
        a.self, p, 25 * sizeof(int), 50 * sizeof(int), alignof(int));
    ticl_assert_eq(grown.err, TiclAllocError_None, "in-place realloc succeeds");
    ticl_assert_eq(grown.ptr, res.ptr, "in-place realloc keeps the pointer");

    // growing beyond the node moves the allocation to a new node and copies
    grown = a.m->realloc(
        a.self, p, 50 * sizeof(int), 2000 * sizeof(int), alignof(int));
    ticl_assert_eq(grown.err, TiclAllocError_None, "growing realloc succeeds");

    int *q = grown.ptr;
    int ok = 1;
    for (int i = 0; i < 25; i++) {
        ok = ok && q[i] == i + 1;
    }
    ticl_assert(ok, "moved realloc preserves old contents");

    ticl_allocator_arena_deinit(&arena);
}

TICL_TEST_CASE(arena_reset)
{
    TiclAllocatorArena arena;
    TiclAllocator a = ticl_allocator_arena_init(&arena, 256);

    TiclAllocResult first = ticl_alloc_n(a, uint8_t, 200);
    ticl_assert_eq(first.err, TiclAllocError_None, "first alloc succeeds");
    TiclAllocResult second = ticl_alloc_n(a, uint8_t, 200);
    ticl_assert_eq(second.err, TiclAllocError_None, "growing alloc succeeds");
    ticl_assert_neq(arena.head, arena.tail, "arena has grown");

    size_t head_cap = arena.head->backing_allocator.cap;
    TiclAllocatorArenaNode *largest = arena.tail;
    ticl_allocator_arena_reset(&arena);

    ticl_assert_eq(arena.head, largest, "reset keeps the largest node");
    ticl_assert_eq(arena.tail, largest, "reset collapses to a single node");
    ticl_assert_eq(largest->backing_allocator.used, 0, "node is emptied");
    ticl_assert_eq(largest->next, NULL, "smaller nodes are unmapped");
    ticl_assert_gt(
        largest->backing_allocator.cap, head_cap, "kept node is the largest");

    TiclAllocResult again = ticl_alloc_n(a, uint8_t, 200);
    ticl_assert_eq(again.err, TiclAllocError_None, "alloc after reset works");
    ticl_assert(ticl_test_all_zero(again.ptr, 200),
        "memory reclaimed by arena reset is re-zeroed");

    ticl_allocator_arena_deinit(&arena);
}

TICL_TEST_CASE(arena_scratch_reset_restores)
{
    TiclAllocatorArena arena;
    TiclAllocator a = ticl_allocator_arena_init(&arena, 256);

    TiclAllocResult outer = ticl_alloc_n(a, int, 25);
    ticl_assert_eq(outer.err, TiclAllocError_None, "outer alloc succeeds");
    int *o = outer.ptr;
    for (int i = 0; i < 25; i++) {
        o[i] = i + 1;
    }

    TiclAllocatorArenaScratch scratch_state;
    TiclAllocator scratch =
        ticl_allocator_arena_scratch_init(&scratch_state, &arena);
    TiclAllocatorArenaNode *checkpoint_node = arena.tail;
    size_t checkpoint_used = arena.tail->backing_allocator.used;

    // force the scratch to grow the arena
    TiclAllocResult inner = ticl_alloc_n(scratch, uint8_t, 2000);
    ticl_assert_eq(inner.err, TiclAllocError_None, "scratch alloc succeeds");
    ticl_assert_neq(arena.tail, checkpoint_node, "scratch grew the arena");
    TiclAllocatorArenaNode *grown_node = arena.tail;

    ticl_allocator_arena_scratch_reset(&scratch_state);
    ticl_assert_eq(arena.tail, checkpoint_node, "reset restores the tail");
    ticl_assert_eq(arena.tail->backing_allocator.used, checkpoint_used,
        "reset restores the bump pointer");
    ticl_assert_neq(
        arena.tail->next, NULL, "scratch nodes are retained, not unmapped");

    int ok = 1;
    for (int i = 0; i < 25; i++) {
        ok = ok && o[i] == i + 1;
    }
    ticl_assert(ok, "pre-checkpoint allocations survive the reset");

    // growth reuses retained nodes before mapping new memory
    TiclAllocResult again = ticl_alloc_n(a, uint8_t, 2000);
    ticl_assert_eq(again.err, TiclAllocError_None, "re-alloc succeeds");
    ticl_assert_eq(arena.tail, grown_node, "growth reuses the retained node");

    ticl_allocator_arena_deinit(&arena);
}

TICL_TEST_CASE(arena_scratch_reset_rezeroes_retained)
{
    TiclAllocatorArena arena;
    TiclAllocator a = ticl_allocator_arena_init(&arena, 256);

    TiclAllocatorArenaScratch scratch_state;
    TiclAllocator scratch =
        ticl_allocator_arena_scratch_init(&scratch_state, &arena);

    // force growth so the dirty memory lives in a retained node
    TiclAllocResult inner = ticl_alloc_n(scratch, uint8_t, 2000);
    ticl_assert_eq(inner.err, TiclAllocError_None, "scratch alloc succeeds");
    memset(inner.ptr, 0xFF, 2000);

    ticl_allocator_arena_scratch_reset(&scratch_state);

    // growth reuses the retained node; its dirty contents must be re-zeroed
    TiclAllocResult again = ticl_alloc_n(a, uint8_t, 2000);
    ticl_assert_eq(again.err, TiclAllocError_None, "re-alloc succeeds");
    ticl_assert(ticl_test_all_zero(again.ptr, 2000),
        "reused retained node is re-zeroed");

    ticl_allocator_arena_deinit(&arena);
}

TICL_TEST_CASE(arena_scratch_nested)
{
    TiclAllocatorArena arena;
    TiclAllocator a = ticl_allocator_arena_init(&arena, 512);

    TiclAllocResult outer = ticl_alloc(a, int);
    ticl_assert_eq(outer.err, TiclAllocError_None, "outer alloc succeeds");

    TiclAllocatorArenaScratch s1_state;
    TiclAllocator s1 = ticl_allocator_arena_scratch_init(&s1_state, &arena);
    size_t cp1 = arena.tail->backing_allocator.used;

    TiclAllocResult a1 = ticl_alloc_n(s1, int, 4);
    ticl_assert_eq(a1.err, TiclAllocError_None, "first scratch alloc succeeds");

    TiclAllocatorArenaScratch s2_state;
    TiclAllocator s2 = ticl_allocator_arena_scratch_init(&s2_state, &arena);
    size_t cp2 = arena.tail->backing_allocator.used;

    TiclAllocResult a2 = ticl_alloc_n(s2, int, 4);
    ticl_assert_eq(
        a2.err, TiclAllocError_None, "second scratch alloc succeeds");

    // unwinding must happen in reverse order: innermost scratch first
    ticl_allocator_arena_scratch_reset(&s2_state);
    ticl_assert_eq(arena.tail->backing_allocator.used, cp2,
        "inner reset restores its checkpoint");

    ticl_allocator_arena_scratch_reset(&s1_state);
    ticl_assert_eq(arena.tail->backing_allocator.used, cp1,
        "outer reset restores its checkpoint");

    ticl_allocator_arena_deinit(&arena);
}

TICL_TEST_CASE(bump_scratch_scoped_macro)
{
    static uint8_t buf[64];
    TiclAllocatorBump backing;
    TiclAllocator bump = ticl_allocator_bump_init(&backing, buf, sizeof(buf));

    TiclAllocResult outer = ticl_alloc(bump, int);
    ticl_assert_eq(outer.err, TiclAllocError_None, "outer alloc succeeds");
    size_t checkpoint = backing.used;

    {
        ticl_bump_scratch_scoped(scratch, &backing);
        TiclAllocResult inner = ticl_alloc_n(scratch, int, 4);
        ticl_assert_eq(
            inner.err, TiclAllocError_None, "scratch alloc succeeds");
        ticl_assert_gt(
            backing.used, checkpoint, "scratch advances the backing");
    }

    ticl_assert_eq(backing.used, checkpoint,
        "scoped scratch resets automatically at scope exit");
}

TICL_TEST_CASE(arena_scratch_scoped_macro)
{
    TiclAllocatorArena arena;
    TiclAllocator a = ticl_allocator_arena_init(&arena, 256);

    TiclAllocResult outer = ticl_alloc(a, int);
    ticl_assert_eq(outer.err, TiclAllocError_None, "outer alloc succeeds");
    TiclAllocatorArenaNode *checkpoint_node = arena.tail;
    size_t checkpoint_used = arena.tail->backing_allocator.used;

    {
        ticl_arena_scratch_scoped(scratch, &arena);
        // force growth so the scoped reset must also restore the tail
        TiclAllocResult inner = ticl_alloc_n(scratch, uint8_t, 2000);
        ticl_assert_eq(
            inner.err, TiclAllocError_None, "scratch alloc succeeds");
        ticl_assert_neq(arena.tail, checkpoint_node, "scratch grew the arena");
    }

    ticl_assert_eq(arena.tail, checkpoint_node,
        "scoped scratch restores the tail at scope exit");
    ticl_assert_eq(arena.tail->backing_allocator.used, checkpoint_used,
        "scoped scratch restores the bump pointer at scope exit");

    ticl_allocator_arena_deinit(&arena);
}

TICL_TEST_SUITE(allocator)
{
    TICL_RUN_TEST_CASE(libc_alloc_single);
    TICL_RUN_TEST_CASE(libc_alloc_array);
    TICL_RUN_TEST_CASE(libc_alloc_zero_size);
    TICL_RUN_TEST_CASE(libc_alloc_n_overflow);
    TICL_RUN_TEST_CASE(libc_realloc_grow);
    TICL_RUN_TEST_CASE(libc_realloc_zero_size);
    TICL_RUN_TEST_CASE(libc_overaligned_alloc_realloc);
    TICL_RUN_TEST_CASE(libc_alloc_zeroed);
    TICL_RUN_TEST_CASE(bump_alloc_single);
    TICL_RUN_TEST_CASE(bump_alloc_array);
    TICL_RUN_TEST_CASE(bump_allocs_do_not_overlap);
    TICL_RUN_TEST_CASE(bump_alignment);
    TICL_RUN_TEST_CASE(bump_misaligned_buffer);
    TICL_RUN_TEST_CASE(bump_alloc_zero_size);
    TICL_RUN_TEST_CASE(bump_alloc_zeroed);
    TICL_RUN_TEST_CASE(bump_reset_rezeroes);
    TICL_RUN_TEST_CASE(bump_realloc_shrink_rezeroes_tail);
    TICL_RUN_TEST_CASE(bump_scratch_reset_rezeroes);
    TICL_RUN_TEST_CASE(bump_oom);
    TICL_RUN_TEST_CASE(bump_realloc_last_inplace);
    TICL_RUN_TEST_CASE(bump_realloc_copies);
    TICL_RUN_TEST_CASE(bump_realloc_zero_size);
    TICL_RUN_TEST_CASE(bump_realloc_oom);
    TICL_RUN_TEST_CASE(bump_reset);
    TICL_RUN_TEST_CASE(bump_scratch_alloc);
    TICL_RUN_TEST_CASE(bump_scratch_reset_restores);
    TICL_RUN_TEST_CASE(bump_scratch_nested);
    TICL_RUN_TEST_CASE(bump_scratch_realloc);
    TICL_RUN_TEST_CASE(bump_scratch_oom);
    TICL_RUN_TEST_CASE(bump_scratch_scoped_macro);
    TICL_RUN_TEST_CASE(arena_alloc_single);
    TICL_RUN_TEST_CASE(arena_alloc_zero_size);
    TICL_RUN_TEST_CASE(arena_growth);
    TICL_RUN_TEST_CASE(arena_big_alloc);
    TICL_RUN_TEST_CASE(arena_big_alloc_aligned);
    TICL_RUN_TEST_CASE(arena_realloc);
    TICL_RUN_TEST_CASE(arena_reset);
    TICL_RUN_TEST_CASE(arena_scratch_reset_restores);
    TICL_RUN_TEST_CASE(arena_scratch_reset_rezeroes_retained);
    TICL_RUN_TEST_CASE(arena_scratch_nested);
    TICL_RUN_TEST_CASE(arena_scratch_scoped_macro);
}
