/* ticl/ring-buffer.h
 * Version: v0.1.0
 *
 * Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

/* USAGE:
 * Header template for a growable ring buffer, built on a "magic ring
 * buffer": the data array is an mmap'd region mapped twice, end to end,
 * both virtual mappings backed by the same physical pages. The mirror makes
 * wrap-around reads and writes linear.
 *
 * The buffer is a plain array plus a thin wrapper struct:
 *
 *   typedef struct {
 *       T *items;      // the primary mapping; items[cap..2cap) mirrors it
 *       uint64_t cap;
 *       uint64_t len;
 *       uint64_t head; // read offset; the tail is (head + len) % cap
 *   } ringbuf_<T>;
 *
 * Template header design was copied from:
 * https://www.davidpriver.com/ctemplates.html
 *
 * Define TICL_RING_T before including; the header pastes it into the
 * generated function names:
 *
 *   #define TICL_RING_T int
 *   #include "ticl/ring-buffer.h" // generates ringbuf_int_push_back, ...
 *
 *   ringbuf_int rb = {0}; // zero-init is a valid empty buffer
 *   ringbuf_int_push_back(&rb, 42);  // mmaps lazily on first use
 *   ringbuf_int_push_front(&rb, 7);  // both ends are O(1): it's a deque
 *   int oldest = ringbuf_int_peek_front(&rb);
 *   oldest = ringbuf_int_pop_front(&rb);
 *   int newest = ringbuf_int_pop_back(&rb);
 *   int third = ringbuf_int_get_at_idx(&rb, 2); // idx 0 is the oldest
 *   ringbuf_int_set_at_idx(&rb, 99, 2);
 *   ringbuf_int_deinit(&rb);         // unmaps both views
 *
 * Bulk layer, the magic mapping's payoff. Slices are always contiguous,
 * no matter where head sits:
 *
 *   ringbuf_int_reserve(&rb, 128);              // ensure free space, may grow
 *   ringbuf_int_slice w = ringbuf_int_write_slice(&rb);
 *   for (uint64_t i = 0; i < w.len; i++) w.data[i] = i;
 *   ringbuf_int_commit(&rb, produced);
 *   ringbuf_int_slice r = ringbuf_int_read_slice(&rb);
 *   ringbuf_int_consume(&rb, consumed);
 *
 * No allocator: the double mapping must be page-aligned mmap memory backed
 * by one shm file; memory from any TiclAllocator is already mapped and
 * cannot be remapped aliased and contiguous. init/reserve/push_* return
 * TiclAllocError and report mmap failure as TiclAllocError_OOM. POSIX only
 * (Linux + macOS); Windows would need its own code path.
 *
 * Semantics: FIFO when pushing back and popping front, but both ends
 * support push/pop/peek, so it works as a deque. Indices are logical:
 * idx 0 is the oldest element. push_* grows the buffer (doubling,
 * page-rounded) when full; is_full lets you pre-check (len == cap) if
 * you'd rather avoid the growth. remove_stable_at_idx keeps the order of
 * the remaining elements, O(n); swap_remove_at_idx is O(1) but moves the
 * newest element into the gap. peek/pop on an empty buffer, out-of-range
 * indices, and consuming more than len are bugs and trap via assert
 * (compiled out under NDEBUG). Not thread-safe.
 *
 * Optional defines before including:
 *   TICL_RING_NAME       wrapper type name, default ringbuf_<TICL_RING_T>;
 *                        the default only works when TICL_RING_T is a
 *                        single identifier (for e.g. struct foo, define
 *                        TICL_RING_NAME yourself)
 *   TICL_RING_SLICE_NAME slice type name, default <TICL_RING_NAME>_slice
 *   TICL_RING_PREFIX     function prefix, default <TICL_RING_NAME>_
 *   TICL_RING_LINKAGE    default static inline
 *   TICL_RING_DECLS_ONLY emit declarations only
 *
 * Redefinition rules: each include pastes real functions, so a given
 * TICL_RING_NAME may be instantiated only once per translation unit.
 * Different names in one TU are fine. The same name in several TUs is fine
 * with the default static inline linkage; with external linkage, include
 * once normally (definitions) and with TICL_RING_DECLS_ONLY everywhere
 * else.
 */

#ifndef RING_BUFFER_HEADER_H
#define RING_BUFFER_HEADER_H

#include "allocator.h"
#include <assert.h>
#include <sys/mman.h> // POSIX-only module: the magic ring buffer needs mmap
#include <unistd.h>

#define TICL_RING_IMPL(word) TICL_RING_COMB1(TICL_RING_PREFIX, word)
#define TICL_RING_COMB1(pre, word) TICL_RING_COMB2(pre, word)
#define TICL_RING_COMB2(pre, word) pre##word

[[maybe_unused]] static inline void ticl__ring_unmap_mirrored(
    void *base, uint64_t bytes)
{
    munmap(base, 2 * bytes);
}

// maps `bytes` of memory twice, back to back. both maps are backed by the same
// physical pages such that writing through the first map at [0, bytes) is
// visible at [bytes, 2*bytes) and vice versa. `bytes` must be page-aligned.
// returns the base of the first view, or nullptr on failure.
[[maybe_unused, nodiscard]] static inline void *ticl__ring_map_mirrored(
    uint64_t bytes)
{
    // 1. reserve 2*byes of address space
    // TODO: explain each mmap argument we chose
    uint8_t *base =
        mmap(nullptr, 2 * bytes, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (base == MAP_FAILED)
        return nullptr;

    // 2. create a backing array
    int fd = -1;
    for (int attempt = 0; attempt < 16; attempt++) {
        char name[32];
        // snprintf(name, sizeof(name), "/ticl-ring-%d-%d", (int)getpid(),
        // attempt); fd = shm_open(name, O_RDWR | O_CREAT | O_EXCL, 0600); if
        // (fd >= 0)
    }

    // 3. map both halves onto the reserved space
    for (int half = 0; half < 2; half++) {
        // TODO: explain each mmap argument we chose
        void *p = mmap(base + (size_t)half * bytes, bytes,
            PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, fd, 0);
        if (p == MAP_FAILED) {
            goto cleanup;
        }
    }

exit:
    close(fd);
    return base;
cleanup:
    ticl__ring_unmap_mirrored(base, bytes);
    goto exit;
}

#endif

#ifndef TICL_RING_T
#error "TICL_RING_T must be defined when including this header."
#endif

// the name of the generated wrapper type. by default ringbuf_<TICL_RING_T>,
// so for a buffer of ints this is ringbuf_int.
#ifndef TICL_RING_NAME
#define TICL_RING_NAME TICL_RING_COMB1(TICL_RING_COMB1(ringbuf, _), TICL_RING_T)
#endif

// slice type name, default ringbuf_<TICL_RING_T>_slice
#ifndef TICL_RING_SLICE_NAME
#define TICL_RING_SLICE_NAME TICL_RING_COMB1(TICL_RING_NAME, _slice)
#endif

// prefix for generated functions
#ifndef TICL_RING_PREFIX
#define TICL_RING_PREFIX TICL_RING_COMB1(TICL_RING_NAME, _)
#endif

// customize the linkage of the functions
#ifndef TICL_RING_LINKAGE
#define TICL_RING_LINKAGE static inline
#endif

#define TICL_RING_init TICL_RING_IMPL(init)
#define TICL_RING_deinit TICL_RING_IMPL(deinit)
#define TICL_RING_is_empty TICL_RING_IMPL(is_empty)
#define TICL_RING_is_full TICL_RING_IMPL(is_full)
#define TICL_RING_push_front TICL_RING_IMPL(push_front)
#define TICL_RING_push_back TICL_RING_IMPL(push_back)
#define TICL_RING_pop_front TICL_RING_IMPL(pop_front)
#define TICL_RING_pop_back TICL_RING_IMPL(pop_back)
#define TICL_RING_peek_front TICL_RING_IMPL(peek_front)
#define TICL_RING_peek_back TICL_RING_IMPL(peek_back)
#define TICL_RING_get_at_idx TICL_RING_IMPL(get_at_idx)
#define TICL_RING_set_at_idx TICL_RING_IMPL(set_at_idx)
#define TICL_RING_remove_stable_at_idx TICL_RING_IMPL(remove_stable_at_idx)
#define TICL_RING_swap_remove_at_idx TICL_RING_IMPL(swap_remove_at_idx)
#define TICL_RING_reserve TICL_RING_IMPL(reserve)
#define TICL_RING_write_slice TICL_RING_IMPL(write_slice)
#define TICL_RING_commit TICL_RING_IMPL(commit)
#define TICL_RING_read_slice TICL_RING_IMPL(read_slice)
#define TICL_RING_consume TICL_RING_IMPL(consume)

typedef struct
{
    TICL_RING_T *items; // the primary mapping
    uint64_t cap;
    uint64_t len;
    uint64_t head; // read offset; the tail is (head + len) % cap
} TICL_RING_NAME;

typedef struct
{
    TICL_RING_T *data;
    uint64_t len;
} TICL_RING_SLICE_NAME;

#ifdef TICL_RING_DECLS_ONLY

TICL_RING_LINKAGE
TiclAllocError TICL_RING_init(TICL_RING_NAME *rb, uint64_t min_cap);

TICL_RING_LINKAGE
void TICL_RING_deinit(TICL_RING_NAME *rb);

TICL_RING_LINKAGE
bool TICL_RING_is_empty(TICL_RING_NAME *rb);

TICL_RING_LINKAGE
bool TICL_RING_is_full(TICL_RING_NAME *rb);

TICL_RING_LINKAGE
TiclAllocError TICL_RING_push_front(TICL_RING_NAME *rb, TICL_RING_T data);

TICL_RING_LINKAGE
TiclAllocError TICL_RING_push_back(TICL_RING_NAME *rb, TICL_RING_T data);

TICL_RING_LINKAGE
TICL_RING_T TICL_RING_pop_front(TICL_RING_NAME *rb);

TICL_RING_LINKAGE
TICL_RING_T TICL_RING_pop_back(TICL_RING_NAME *rb);

TICL_RING_LINKAGE
TICL_RING_T TICL_RING_peek_front(TICL_RING_NAME *rb);

TICL_RING_LINKAGE
TICL_RING_T TICL_RING_peek_back(TICL_RING_NAME *rb);

TICL_RING_LINKAGE
TICL_RING_T TICL_RING_get_at_idx(TICL_RING_NAME *rb, uint64_t idx);

TICL_RING_LINKAGE
void TICL_RING_set_at_idx(TICL_RING_NAME *rb, TICL_RING_T data, uint64_t idx);

TICL_RING_LINKAGE
TICL_RING_T TICL_RING_remove_stable_at_idx(TICL_RING_NAME *rb, uint64_t idx);

TICL_RING_LINKAGE
TICL_RING_T TICL_RING_swap_remove_at_idx(TICL_RING_NAME *rb, uint64_t idx);

TICL_RING_LINKAGE
TiclAllocError TICL_RING_reserve(TICL_RING_NAME *rb, uint64_t n);

TICL_RING_LINKAGE
TICL_RING_SLICE_NAME TICL_RING_write_slice(TICL_RING_NAME *rb);

TICL_RING_LINKAGE
void TICL_RING_commit(TICL_RING_NAME *rb, uint64_t n);

TICL_RING_LINKAGE
TICL_RING_SLICE_NAME TICL_RING_read_slice(TICL_RING_NAME *rb);

TICL_RING_LINKAGE
void TICL_RING_consume(TICL_RING_NAME *rb, uint64_t n);

#else

TICL_RING_LINKAGE
TiclAllocError TICL_RING_init(TICL_RING_NAME *rb, uint64_t min_cap)
{
    // TODO
}

TICL_RING_LINKAGE
void TICL_RING_deinit(TICL_RING_NAME *rb)
{
    // TODO
}

TICL_RING_LINKAGE
bool TICL_RING_is_empty(TICL_RING_NAME *rb)
{
    // TODO
}

TICL_RING_LINKAGE
bool TICL_RING_is_full(TICL_RING_NAME *rb)
{
    // TODO
}

TICL_RING_LINKAGE
TiclAllocError TICL_RING_push_front(TICL_RING_NAME *rb, TICL_RING_T data)
{
    // TODO
}

TICL_RING_LINKAGE
TiclAllocError TICL_RING_push_back(TICL_RING_NAME *rb, TICL_RING_T data)
{
    // TODO
}

TICL_RING_LINKAGE
TICL_RING_T TICL_RING_pop_front(TICL_RING_NAME *rb)
{
    // TODO
}

TICL_RING_LINKAGE
TICL_RING_T TICL_RING_pop_back(TICL_RING_NAME *rb)
{
    // TODO
}

TICL_RING_LINKAGE
TICL_RING_T TICL_RING_peek_front(TICL_RING_NAME *rb)
{
    // TODO
}

TICL_RING_LINKAGE
TICL_RING_T TICL_RING_peek_back(TICL_RING_NAME *rb)
{
    // TODO
}

TICL_RING_LINKAGE
TICL_RING_T TICL_RING_get_at_idx(TICL_RING_NAME *rb, uint64_t idx)
{
    // TODO
}

TICL_RING_LINKAGE
void TICL_RING_set_at_idx(TICL_RING_NAME *rb, TICL_RING_T data, uint64_t idx)
{
    // TODO
}

TICL_RING_LINKAGE
TICL_RING_T TICL_RING_remove_stable_at_idx(TICL_RING_NAME *rb, uint64_t idx)
{
    // TODO
}

TICL_RING_LINKAGE
TICL_RING_T TICL_RING_swap_remove_at_idx(TICL_RING_NAME *rb, uint64_t idx)
{
    // TODO
}

TICL_RING_LINKAGE
TiclAllocError TICL_RING_reserve(TICL_RING_NAME *rb, uint64_t n)
{
    // TODO
}

TICL_RING_LINKAGE
TICL_RING_SLICE_NAME TICL_RING_write_slice(TICL_RING_NAME *rb)
{
    // TODO
}

TICL_RING_LINKAGE
void TICL_RING_commit(TICL_RING_NAME *rb, uint64_t n)
{
    // TODO
}

TICL_RING_LINKAGE
TICL_RING_SLICE_NAME TICL_RING_read_slice(TICL_RING_NAME *rb)
{
    // TODO
}

TICL_RING_LINKAGE
void TICL_RING_consume(TICL_RING_NAME *rb, uint64_t n)
{
    // TODO
}

#endif

#undef TICL_RING_init
#undef TICL_RING_deinit
#undef TICL_RING_is_empty
#undef TICL_RING_is_full
#undef TICL_RING_push_front
#undef TICL_RING_push_back
#undef TICL_RING_pop_front
#undef TICL_RING_pop_back
#undef TICL_RING_peek_front
#undef TICL_RING_peek_back
#undef TICL_RING_get_at_idx
#undef TICL_RING_set_at_idx
#undef TICL_RING_remove_stable_at_idx
#undef TICL_RING_swap_remove_at_idx
#undef TICL_RING_reserve
#undef TICL_RING_write_slice
#undef TICL_RING_commit
#undef TICL_RING_read_slice
#undef TICL_RING_consume
#undef TICL_RING_LINKAGE
#undef TICL_RING_PREFIX
#undef TICL_RING_SLICE_NAME
#undef TICL_RING_NAME
#undef TICL_RING_T

#ifdef TICL_RING_DECLS_ONLY
#undef TICL_RING_DECLS_ONLY
#endif
