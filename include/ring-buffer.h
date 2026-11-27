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
 *       T *_items;     // the primary mapping; _items[_cap..2_cap) mirrors it
 *       uint64_t _cap;
 *       uint64_t len;  // live elements; the size query
 *       uint64_t _head; // read offset; the tail is (_head + len) % _cap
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
 * Feature-test macro: the mapping helpers need POSIX 2008 (shm_open,
 * ftruncate). This header defines _POSIX_C_SOURCE 200809L itself if unset,
 * but that only works when no libc header was included before this one;
 * otherwise define it at the top of your TU, before the first libc include.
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
 * Convention: struct fields starting with _ are internal bookkeeping
 * (moving _head by hand breaks the mirror indexing); len is the size
 * query. Everything else goes through the functions.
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

// needs POSIX 2008 for shm_open/ftruncate; must be defined before the first
// libc include in the TU, so TUs that include libc headers before this
// header must define it themselves
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
// macOS hides MAP_ANONYMOUS when _POSIX_C_SOURCE is set without this;
// harmless elsewhere. feature-test macros are the sanctioned exception
// pi-lens-ignore: no-reserved-identifiers
#ifndef _DARWIN_C_SOURCE
// pi-lens-ignore: no-reserved-identifiers
#define _DARWIN_C_SOURCE
#endif

#ifndef RING_BUFFER_HEADER_H
#define RING_BUFFER_HEADER_H

#include "allocator.h"
#include <assert.h>
#include <fcntl.h> // O_RDWR, O_CREAT, O_EXCL for shm_open
#include <stdio.h>
#include <string.h>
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

// maps `bytes` of memory twice, back to back: a "magic ring buffer". both
// views are backed by the same physical pages, so writing through the first
// view at [0, bytes) is visible at [bytes, 2*bytes) and vice versa. This
// makes wrap-around reads/writes linear: data that would straddle the end
// of the buffer simply continues into the mirror half.
//
// how it works: reserve 2*bytes of address space, then MAP_FIXED-map the same
// POSIX shared memory object (a named, RAM-backed "file"; see shm_open) over
// both halves with MAP_SHARED. two mappings of one object share its pages.
//
// `bytes` must be page-aligned. Returns the base of the first view, or
// nullptr on failure.
[[maybe_unused, nodiscard]] static inline void *ticl__ring_map_mirrored(
    uint64_t bytes)
{
    // 1. reserve 2*bytes of address space
    // explanation for the args:
    //    nullptr:
    //      the kernel picks the address
    //    PROT_NONE:
    //      no access; this only carves out address space, the real mappings
    //      in step 3 replace it
    //    MAP_PRIVATE|MAP_ANONYMOUS:
    //      not backed by any file, so pure reservation; fd and offset are
    //      unused (-1, 0)
    uint8_t *base =
        mmap(nullptr, 2 * bytes, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (base == MAP_FAILED)
        return nullptr;

    // 2. create a backing object
    int fd = -1;

    static const int MAX_ATTEMPTS = 16;
    for (int attempt = 0; attempt < MAX_ATTEMPTS; attempt++) {
        // NOTE: shms are POSIX shared memory objects, which are named chunks of
        // memory. we create this chunk, give it a name, and attach it to our
        // file handle fd.
        // these objects behave like a file in a lot of ways, but they live in
        // RAM instead of on disk.
        char name[32];
        // NOTE: this is thread-safe. O_EXCL makes name creation atomic in the
        // kernel, so racing threads in this process (same pid) can't both win
        // one name; the loser retries under the next attempt number
        snprintf(
            name, sizeof(name), "/ticl-ring-%d-%d", (int)getpid(), attempt);
        // shm_open creates the memory object and returns a file descriptor
        fd = shm_open(name,
            // create the shm, but fail in case it already exists
            O_RDWR | O_CREAT | O_EXCL, 0600);
        if (fd >= 0) {
            // removes the name from the name namespace, but the memory behind
            // it survives until the file handle is closed.
            shm_unlink(name);
            break;
        }
    }
    if (fd < 0 || ftruncate(fd, (off_t)bytes) != 0) {
        goto cleanup;
    }

    // 3. map both halves onto the reserved space
    for (int half = 0; half < 2; half++) {
        // explanation for the args:
        //   base + half*bytes + MAP_FIXED: land exactly on this half of the
        //     reservation, replacing that part of the PROT_NONE mapping
        //   PROT_READ|PROT_WRITE: the usable view of the data
        //   MAP_SHARED: writes go to the backing object, which is what makes
        //     both halves alias the same physical pages
        //   fd, 0: both halves map the same object from offset 0
        void *p = mmap(base + (size_t)half * bytes, bytes,
            PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, fd, 0);
        if (p == MAP_FAILED) {
            goto cleanup;
        }
    }

exit:
    // NOTE: close(-1) is a harmless no-op when shm_open failed
    close(fd);
    return base;
cleanup:
    ticl__ring_unmap_mirrored(base, bytes);
    base = nullptr;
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

/// The buffer wrapper; the struct sketch in the USAGE block above names
/// the fields.
typedef struct
{
    TICL_RING_T *_items; // the primary mapping
    uint64_t _cap;
    uint64_t len;
    uint64_t _head; // read offset; the tail is (_head + len) % _cap
} TICL_RING_NAME;

/// A contiguous borrowed window into the buffer, returned by
/// write_slice/read_slice. Invalidated by anything that moves the data.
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

/// mmaps the mirrored buffer with room for at least min_cap elements
/// (page-rounded). Optional: push_* and reserve mmap lazily without it.
/// Reports mmap failure as TiclAllocError_OOM.
TICL_RING_LINKAGE
TiclAllocError TICL_RING_init(TICL_RING_NAME *rb, uint64_t min_cap)
{
    uint64_t page = (uint64_t)sysconf(_SC_PAGESIZE);
    uint64_t bytes = ticl_calc_size(sizeof(TICL_RING_T), min_cap);

    if (bytes == 0) {
        return min_cap == 0 ? TiclAllocError_None : TiclAllocError_Overflow;
    }

    // round up to a whole page
    bytes = (bytes + page - 1) & ~(page - 1);

    TICL_RING_T *items = ticl__ring_map_mirrored(bytes);
    if (items == nullptr)
        return TiclAllocError_OOM;

    rb->_items = items;
    rb->_cap = bytes / sizeof(TICL_RING_T);
    rb->len = 0;
    rb->_head = 0;
    return TiclAllocError_None;
}

/// Unmaps both views and resets the buffer to zero-init. No-op on a
/// zero-init buffer.
TICL_RING_LINKAGE
void TICL_RING_deinit(TICL_RING_NAME *rb)
{
    // zero-init is still a valid empty buffer
    if (rb->_items != nullptr) {
        ticl__ring_unmap_mirrored(rb->_items, rb->_cap * sizeof(TICL_RING_T));
        *rb = (TICL_RING_NAME){0};
    }
}

/// len == 0.
TICL_RING_LINKAGE
bool TICL_RING_is_empty(TICL_RING_NAME *rb) { return rb->len == 0; }

/// len == cap; the next push would grow. Pre-check with this if you'd
/// rather avoid the growth.
TICL_RING_LINKAGE
bool TICL_RING_is_full(TICL_RING_NAME *rb) { return rb->len == rb->_cap; }

/// Ensures room for n more elements, growing (doubling, page-rounded)
/// when needed. Sizes near UINT64_MAX report TiclAllocError_Overflow.
TICL_RING_LINKAGE
TiclAllocError TICL_RING_reserve(TICL_RING_NAME *rb, uint64_t n)
{
    // reject absurd sizes up front: if either operand is >= UINT64_MAX/2,
    // then len + n, cap * 2, or the doubling loop below could wrap around
    // and grow to a *smaller* capacity. Capping both below half keeps every
    // addition and doubling in this function below the overflow point, so
    // ticl_calc_size only has to catch the final new_cap * sizeof(T).
    if (rb->len >= UINT64_MAX / 2 || n >= UINT64_MAX / 2)
        return TiclAllocError_Overflow;

    // enough space already?
    if (n <= rb->_cap - rb->len)
        return TiclAllocError_None;

    // zero-init buffer: just init
    if (rb->_items == nullptr)
        return TICL_RING_init(rb, n);

    // grow: double the current capacity, but at least fit len + n
    uint64_t new_cap = rb->_cap * 2;
    while (new_cap < rb->len + n)
        new_cap *= 2;

    static uint64_t page_size = 0;
    if (page_size == 0)
        page_size = (uint64_t)sysconf(_SC_PAGESIZE);

    uint64_t bytes = ticl_calc_size(sizeof(TICL_RING_T), new_cap);
    if (bytes == 0)
        return TiclAllocError_Overflow;

    bytes = (bytes + page_size - 1) & ~(page_size - 1);

    TICL_RING_T *new_items = ticl__ring_map_mirrored(bytes);
    if (new_items == nullptr)
        return TiclAllocError_OOM;

    // the mirror makes the live window contiguous at _items[_head.._head+len),
    // so one memcpy moves everything. _head resets to 0 in the new buffer
    memcpy(new_items, rb->_items + rb->_head, rb->len * sizeof(TICL_RING_T));
    ticl__ring_unmap_mirrored(rb->_items, rb->_cap * sizeof(TICL_RING_T));

    rb->_items = new_items;
    rb->_cap = bytes / sizeof(TICL_RING_T);
    rb->_head = 0;
    return TiclAllocError_None;
}

/// Pushes data at the front (new oldest element), O(1); grows when full.
TICL_RING_LINKAGE
TiclAllocError TICL_RING_push_front(TICL_RING_NAME *rb, TICL_RING_T data)
{
    assert(rb);
    TiclAllocError err = TICL_RING_reserve(rb, 1);
    if (err != TiclAllocError_None)
        return err;

    // move head one slot back; reserve ensure that cap > 0;
    rb->_head = rb->_head == 0 ? rb->_cap - 1 : rb->_head - 1;
    rb->_items[rb->_head] = data;
    rb->len++;
    return TiclAllocError_None;
}

/// Pushes data at the back (new newest element), O(1); grows when full.
TICL_RING_LINKAGE
TiclAllocError TICL_RING_push_back(TICL_RING_NAME *rb, TICL_RING_T data)
{
    assert(rb);
    TiclAllocError err = TICL_RING_reserve(rb, 1);
    if (err != TiclAllocError_None)
        return err;

    rb->_items[rb->_head + rb->len] = data;
    rb->len++;
    return TiclAllocError_None;
}

/// Removes and returns the oldest element, O(1). Popping an empty buffer
/// traps via assert.
TICL_RING_LINKAGE
TICL_RING_T TICL_RING_pop_front(TICL_RING_NAME *rb)
{
    assert(!TICL_RING_is_empty(rb));
    TICL_RING_T data = rb->_items[rb->_head];
    // keep head within [0, cap)
    rb->_head = (rb->_head + 1) % rb->_cap;
    rb->len--;
    return data;
}

/// Removes and returns the newest element, O(1). Popping an empty buffer
/// traps via assert.
TICL_RING_LINKAGE
TICL_RING_T TICL_RING_pop_back(TICL_RING_NAME *rb)
{
    assert(!TICL_RING_is_empty(rb));
    // just decrement len and return the item there; don't zero it.
    rb->len--;
    return rb->_items[rb->_head + rb->len];
}

/// The oldest element without removing it. Empty buffer traps via assert.
TICL_RING_LINKAGE
TICL_RING_T TICL_RING_peek_front(TICL_RING_NAME *rb)
{
    assert(!TICL_RING_is_empty(rb));
    return rb->_items[rb->_head];
}

/// The newest element without removing it. Empty buffer traps via assert.
TICL_RING_LINKAGE
TICL_RING_T TICL_RING_peek_back(TICL_RING_NAME *rb)
{
    assert(!TICL_RING_is_empty(rb));
    return rb->_items[rb->_head + rb->len - 1];
}

/// The element at logical idx (0 is the oldest). Out-of-bounds idx traps
/// via assert.
TICL_RING_LINKAGE
TICL_RING_T TICL_RING_get_at_idx(TICL_RING_NAME *rb, uint64_t idx)
{
    assert(idx < rb->len);
    return rb->_items[rb->_head + idx];
}

/// Overwrites the element at logical idx (0 is the oldest). Out-of-bounds
/// idx traps via assert.
TICL_RING_LINKAGE
void TICL_RING_set_at_idx(TICL_RING_NAME *rb, TICL_RING_T data, uint64_t idx)
{
    assert(idx < rb->len);
    rb->_items[rb->_head + idx] = data;
}

/// Removes the element at logical idx, keeping the order of the rest,
/// O(n). Out-of-bounds idx traps via assert.
TICL_RING_LINKAGE
TICL_RING_T TICL_RING_remove_stable_at_idx(TICL_RING_NAME *rb, uint64_t idx)
{
    assert(idx < rb->len);
    TICL_RING_T data = rb->_items[rb->_head + idx];
    memmove(rb->_items + rb->_head + idx, rb->_items + rb->_head + idx + 1,
        (rb->len - idx - 1) * sizeof(TICL_RING_T));
    rb->len--;
    return data;
}

/// Removes the element at logical idx in O(1) by moving the newest
/// element into the gap (does not keep order). Out-of-bounds idx traps.
TICL_RING_LINKAGE
TICL_RING_T TICL_RING_swap_remove_at_idx(TICL_RING_NAME *rb, uint64_t idx)
{
    assert(idx < rb->len);
    TICL_RING_T data = rb->_items[rb->_head + idx];
    rb->len--;
    rb->_items[rb->_head + idx] = rb->_items[rb->_head + rb->len];
    return data;
}

/// Bulk-write entry point, the producer side of the slice API. Returns the
/// buffer's free window as one contiguous span: reserve() enough space,
/// write up to slice.len elements into slice.data, then call commit(n) to
/// make the first n of them visible to readers. Writing without reserving
/// first is fine as long as you stay within the returned len; reserve()
/// merely guarantees the window is big enough.
///
/// Typical producer loop:
///   ringbuf_T_reserve(&rb, want);
///   ringbuf_T_slice w = ringbuf_T_write_slice(&rb);
///   ... fill w.data[0..produced), produced <= w.len ...
///   ringbuf_T_commit(&rb, produced);
///
/// The slice is borrowed, not owned: it is invalidated by anything that
/// moves the data (push/pop, reserve-triggered growth), so fill it and
/// commit immediately instead of holding on to it.
TICL_RING_LINKAGE
TICL_RING_SLICE_NAME TICL_RING_write_slice(TICL_RING_NAME *rb)
{
    // the free window _items[_head+len .. _head+_cap) is always contiguous,
    // no matter where the head is actually sitting
    return (TICL_RING_SLICE_NAME){
        .data = rb->_items + rb->_head + rb->len,
        .len = rb->_cap - rb->len,
    };
}

/// Publishes n elements written through a write_slice(), making them the
/// n newest elements of the buffer (readable via read_slice/get_at_idx and
/// poppable from the back). n must not exceed the free window at the time
/// of the matching write_slice() call; committing more is a bug and traps.
/// commit(0) is a legal no-op. Does not allocate: reserve() ahead of time
/// if you need the space.
TICL_RING_LINKAGE
void TICL_RING_commit(TICL_RING_NAME *rb, uint64_t n)
{
    assert(n <= rb->_cap - rb->len);
    rb->len += n;
}

/// Bulk-read entry point, the consumer half of the slice API. Returns the
/// buffer's live data as one contiguous span, oldest element first
/// (slice.data[0] == peek_front()). Read up to slice.len elements, then
/// call consume(n) to drop the first n of them from the buffer.
///
/// Typical consumer loop:
///   ringbuf_T_slice r = ringbuf_T_read_slice(&rb);
///   ... process r.data[0..consumed), consumed <= r.len ...
///   ringbuf_T_consume(&rb, consumed);
///
/// Like write_slice, the slice is borrowed: it aliases the live buffer and
/// is invalidated by any push/pop/reserve, so read it and consume right
/// away.
TICL_RING_LINKAGE
TICL_RING_SLICE_NAME TICL_RING_read_slice(TICL_RING_NAME *rb)
{
    return (TICL_RING_SLICE_NAME){
        .data = rb->_items + rb->_head,
        .len = rb->len,
    };
}

/// Drops the n oldest elements after they were processed through a
/// read_slice(). n must not exceed the buffer's len; consuming more is a
/// bug and traps. consume(0) is a legal no-op, but note it still requires
/// an initialized buffer (cap > 0): with no mapping there is no valid head
/// to advance, so consuming from a zero-init buffer traps as well.
TICL_RING_LINKAGE
void TICL_RING_consume(TICL_RING_NAME *rb, uint64_t n)
{
    assert(n <= rb->len);
    assert(rb->_cap > 0);
    rb->_head = (rb->_head + n) % rb->_cap;
    rb->len -= n;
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
