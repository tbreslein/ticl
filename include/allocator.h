/* ticl/allocator.h
 * Version: v0.1.0
 *
 * Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#ifndef TICL_ALLOCATOR_H
#define TICL_ALLOCATOR_H

/* USAGE:
 * All allocators share the TiclAllocator interface (a vtable plus state
 * pointer); call sites use the ticl_alloc / ticl_alloc_n / ticl_free macros
 * and never see the concrete type:
 *
 *   TiclAllocatorArena arena_state;
 *   TiclAllocator a = ticl_allocator_arena_init(&arena_state, 0);
 *   TiclAllocResult r = ticl_alloc(a, MyStruct);
 *   if (r.err != TiclAllocError_None) { ... }
 *   MyStruct *s = r.ptr;
 *
 * Available allocators: libc (malloc/free), bump (caller-provided buffer),
 * bump scratch, arena (growable, via mmap/VirtualAlloc), arena scratch.
 *
 * Contract for custom implementations of the interface: alloc must return
 * zero-initialized memory, and realloc must zero any bytes it grows by
 * while preserving the old bytes; free may be a no-op. ticl's own
 * allocators honor the zeroing: bump and arena keep their unused span
 * zeroed (fresh OS mappings are already zero, init and resets memset)
 * instead of zeroing per allocation, so a reset pays one memset over the
 * reclaimed span.
 *
 * Configuration: define any of these before including this header to leave
 * sections out. The arena is built on the bump allocator, so excluding bump
 * excludes the arena too:
 *   TICL_ALLOCATOR_NO_LIBC   - libc allocator
 *   TICL_ALLOCATOR_NO_BUMP   - bump allocator and bump scratch
 *   TICL_ALLOCATOR_NO_ARENA  - arena allocator, arena scratch, OS layer
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef enum
{
    TiclAllocError_None = 0,
    TiclAllocError_OOM,
    TiclAllocError_Overflow,
} TiclAllocError;

typedef struct
{
    void *ptr;
    TiclAllocError err;
} TiclAllocResult;

// implementers: alloc must return zero-initialized memory, and realloc
// must zero any bytes it grows by; free may be a no-op (see bump/arena)
struct __TiclAllocatorInterface
{
    TiclAllocResult (*alloc)(void *self, uint64_t size, uint64_t align);
    TiclAllocResult (*realloc)(void *self, void *ptr, uint64_t old_size,
        uint64_t new_size, uint64_t align);
    void (*free)(void *self, void *ptr, uint64_t size, uint64_t align);
};

typedef struct
{
    const struct __TiclAllocatorInterface *m;
    void *self;
} TiclAllocator;

/// Calculate the effective size for `count` items of size `size` while
/// accounting for size limits.
[[maybe_unused]] static inline uint64_t ticl_calc_size(
    uint64_t size, uint64_t count)
{
    if (count > 0 && size > UINT64_MAX / count) {
        return 0;
    }
    return size * count;
}

/// Allocates a zero-initialized item of type T, and returns a TiclAllocResult
#define ticl_alloc(a, T) ((a).m->alloc((a).self, sizeof(T), alignof(T)))

/// Allocates n zero-initialized items of type T, and returns a TiclAllocResult
#define ticl_alloc_n(a, T, n)                                                  \
    ((a).m->alloc((a).self, ticl_calc_size(sizeof(T), (n)), alignof(T)))

/// Allocated size bytes, and returns a TiclAllocResult
#define ticl_alloc_bytes(a, size) ((a).m->alloc((a).self, (size), 2))

/// Reallocates ptr from old_size to new_size (units are the size of the type
/// behind the pointer), and returns a TiclAllocResult
#define ticl_realloc(a, ptr, old_size, new_size)                               \
    ((a).m->realloc((a).self, (ptr),                                           \
        ticl_calc_size(sizeof(typeof(*(ptr))), old_size),                      \
        ticl_calc_size(sizeof(typeof(*(ptr))), new_size),                      \
        alignof(typeof(*(ptr)))))

/// Free an item allocated with ticl_alloc. Note that bump and arena
/// allocators implement free as a no-op: their memory is reclaimed all at
/// once via their reset functions, not per allocation.
#define ticl_free(a, ptr)                                                      \
    ((a).m->free((a).self, (ptr), sizeof(*(ptr)), alignof(typeof(*(ptr)))))

/// Free n item allocated with ticl_alloc_n. Note that bump and arena
/// allocators implement free as a no-op: their memory is reclaimed all at
/// once via their reset functions, not per allocation.
#define ticl_free_n(a, ptr, n)                                                 \
    ((a).m->free((a).self, (ptr), ticl_calc_size(sizeof(*(ptr)), (n)),         \
        alignof(typeof(*(ptr)))))

// >>> LIBC-ALLOCATOR
#ifndef TICL_ALLOCATOR_NO_LIBC
// for when you just want to run malloc and free under the hood
[[nodiscard]] static inline TiclAllocResult ticl_allocator_libc_alloc(
    [[maybe_unused]] void *self, uint64_t size, [[maybe_unused]] uint64_t align)
{
    TiclAllocResult res = {nullptr, TiclAllocError_None};

    if (size == 0) {
        res.err = TiclAllocError_Overflow;
    } else if (align > alignof(max_align_t)) {
        // aligned_alloc wants the size of the allocation to be rounded up to
        // the alignment
        size_t rounded_size = (size + align - 1) & ~(align - 1);
        res.ptr = aligned_alloc(align, rounded_size);
        if (res.ptr) {
            // aligned_alloc doesn't garantuee zeroed memory
            memset(res.ptr, 0, size);
        } else {
            res.err = TiclAllocError_OOM;
        }
    } else {
        res.ptr = calloc(1, size);
        if (!res.ptr) {
            res.err = TiclAllocError_OOM;
        }
    }

    return res;
}

[[nodiscard]] static inline TiclAllocResult ticl_allocator_libc_realloc(
    void *self, void *ptr, uint64_t old_size, uint64_t new_size, uint64_t align)
{
    if (new_size == 0) {
        return (TiclAllocResult){ptr, TiclAllocError_Overflow};
    }

    if (align > alignof(max_align_t)) {
        // realloc does not preserve over-alignment, so move manually
        TiclAllocResult res = ticl_allocator_libc_alloc(self, new_size, align);
        if (res.err != TiclAllocError_None) {
            return (TiclAllocResult){ptr, res.err};
        }
        if (ptr != nullptr) {
            memcpy(res.ptr, ptr, old_size < new_size ? old_size : new_size);
            free(ptr);
        }
        return res;
    }

    void *new_ptr = realloc(ptr, new_size);
    if (new_ptr == nullptr) {
        return (TiclAllocResult){ptr, TiclAllocError_OOM};
    }
    // realloc does not zero the grown tail; the interface contract does
    if (new_size > old_size) {
        memset((uint8_t *)new_ptr + old_size, 0, new_size - old_size);
    }
    return (TiclAllocResult){new_ptr, TiclAllocError_None};
}

static inline void ticl_allocator_libc_free([[maybe_unused]] void *self,
    void *ptr, [[maybe_unused]] uint64_t size, [[maybe_unused]] uint64_t align)
{
    free(ptr);
}

[[nodiscard, maybe_unused]] static inline TiclAllocator
ticl_allocator_libc_init(void)
// pi-lens-ignore: c-no-malloc-free
{
    static const struct __TiclAllocatorInterface mtab = {
        .alloc = ticl_allocator_libc_alloc,
        .realloc = ticl_allocator_libc_realloc,
        .free = ticl_allocator_libc_free,
    };
    return (TiclAllocator){.m = &mtab, .self = nullptr};
}
#endif // TICL_ALLOCATOR_NO_LIBC

// >>> BUMP ALLOCATOR
#ifndef TICL_ALLOCATOR_NO_BUMP

// Simple bump allocator over a caller-provided buffer; the buffer may have
// any storage duration (static, stack, heap) and any alignment.
// Not thread-safe: use one instance per thread.
typedef struct
{
    uint8_t *buf;
    uint64_t cap;
    // invariant: used <= cap. alloc and realloc only commit after checking,
    // which is what makes the `cap - offset` subtractions safe
    uint64_t used;
    // invariant: all bytes in [buf + used, buf + cap) are zero, so alloc
    // never zeroes. Maintained by init, reset and realloc; if you touch
    // those, keep this true
} TiclAllocatorBump;

[[nodiscard]] static inline TiclAllocResult ticl_allocator_bump_alloc(
    void *self, uint64_t size, uint64_t align)
{
    if (size == 0) {
        return (TiclAllocResult){nullptr, TiclAllocError_Overflow};
    }

    TiclAllocatorBump *a = (TiclAllocatorBump *)self;
    // round the actual pointer up for alignment (align is a power of two);
    // aligning the address, not the offset, keeps this correct for buffers
    // that are not themselves aligned
    uintptr_t start =
        ((uintptr_t)(a->buf + a->used) + align - 1) & ~(uintptr_t)(align - 1);
    uint64_t offset = (uint64_t)(start - (uintptr_t)a->buf);
    if (offset > a->cap || size > a->cap - offset) {
        return (TiclAllocResult){nullptr, TiclAllocError_OOM};
    }

    a->used = offset + size;
    return (TiclAllocResult){(void *)start, TiclAllocError_None};
}

[[nodiscard]] static inline TiclAllocResult ticl_allocator_bump_realloc(
    void *self, void *ptr, uint64_t old_size, uint64_t new_size, uint64_t align)
{
    if (new_size == 0) {
        return (TiclAllocResult){ptr, TiclAllocError_Overflow};
    }

    if (ptr == nullptr) {
        return ticl_allocator_bump_alloc(self, new_size, align);
    }

    TiclAllocatorBump *a = (TiclAllocatorBump *)self;

    // in case the last allocation was for the same memory chunk, we can reuse
    // it and just grow or shrink it in place
    if ((uint8_t *)ptr + old_size == a->buf + a->used) {
        uint64_t start = a->used - old_size;
        if (new_size > a->cap - start) {
            return (TiclAllocResult){nullptr, TiclAllocError_OOM};
        }
        // on shrink, re-zero the released tail to keep the zero invariant
        if (new_size < old_size) {
            memset(a->buf + start + new_size, 0, old_size - new_size);
        }
        a->used = start + new_size;
        return (TiclAllocResult){ptr, TiclAllocError_None};
    }

    TiclAllocResult res = ticl_allocator_bump_alloc(self, new_size, align);
    if (res.err != TiclAllocError_None) {
        return res;
    }
    memcpy(res.ptr, ptr, old_size < new_size ? old_size : new_size);
    return res;
}

static inline void ticl_allocator_bump_free([[maybe_unused]] void *self,
    [[maybe_unused]] void *ptr, [[maybe_unused]] uint64_t size,
    [[maybe_unused]] uint64_t align)
{
    // NO OP
}

/// Resets the allocator so the whole buffer can be reused. All pointers
/// previously handed out are invalidated.
[[maybe_unused]] static inline void ticl_allocator_bump_reset(
    TiclAllocatorBump *self)
{
    // re-zero the reclaimed span; alloc relies on [used, cap) being zero
    memset(self->buf, 0, self->used);
    self->used = 0;
}

[[nodiscard, maybe_unused]] static inline TiclAllocator
ticl_allocator_bump_init(
    TiclAllocatorBump *state, uint8_t *buf, uint64_t capacity)
{
    static const struct __TiclAllocatorInterface mtab = {
        .alloc = ticl_allocator_bump_alloc,
        .realloc = ticl_allocator_bump_realloc,
        .free = ticl_allocator_bump_free,
    };

    state->buf = buf;
    state->cap = capacity;
    state->used = 0;
    // caller-provided buffers are dirty; establish the zero invariant once
    if (capacity > 0) {
        memset(buf, 0, capacity);
    }

    return (TiclAllocator){.m = &mtab, .self = state};
}

// >>> BUMP SCRATCH ALLOCATOR

// Scratch allocator on top of a bump allocator. Saves the backing
// allocator's state at init as a checkpoint, so a scope can allocate
// temporary memory and release it all at once.
//
// Usage contract:
// - While the scratch is in use, do NOT alloc/realloc through the backing
//   allocator directly: the scratch is a checkpoint, and interleaved use
//   corrupts data.
// - When the scratch is no longer needed, you MUST call
//   ticl_allocator_bump_scratch_reset before using the backing allocator
//   again. Without it, the scratch's allocations stay consumed and the
//   backing allocator cannot hand that space out again.
// - Nested scratches must be reset in reverse order of creation.
// - realloc of a pointer allocated BEFORE the checkpoint may consume
//   post-checkpoint memory for the copy (or, if it was the last pre-
//   checkpoint allocation, grow it in place past the checkpoint). The
//   scratch reset then either reclaims that copy or truncates the grown
//   tail. Don't realloc outer allocations through a scratch.
typedef struct
{
    TiclAllocatorBump *backing_allocator;
    uint64_t checkpoint_used;
} TiclAllocatorBumpScratch;

[[nodiscard]] static inline TiclAllocResult ticl_allocator_bump_scratch_alloc(
    void *self, uint64_t size, uint64_t align)
{
    TiclAllocatorBumpScratch *a = (TiclAllocatorBumpScratch *)self;
    return ticl_allocator_bump_alloc(a->backing_allocator, size, align);
}

[[nodiscard]] static inline TiclAllocResult ticl_allocator_bump_scratch_realloc(
    void *self, void *ptr, uint64_t old_size, uint64_t new_size, uint64_t align)
{
    TiclAllocatorBumpScratch *a = (TiclAllocatorBumpScratch *)self;
    return ticl_allocator_bump_realloc(
        a->backing_allocator, ptr, old_size, new_size, align);
}

static inline void ticl_allocator_bump_scratch_free([[maybe_unused]] void *self,
    [[maybe_unused]] void *ptr, [[maybe_unused]] uint64_t size,
    [[maybe_unused]] uint64_t align)
{
    // NO OP
}

/// Resets the backing allocator to the checkpoint taken at init. Pointers
/// handed out through the scratch since init are invalidated; allocations
/// made before init remain valid.
[[maybe_unused]] static inline void ticl_allocator_bump_scratch_reset(
    TiclAllocatorBumpScratch *self)
{
    TiclAllocatorBump *b = self->backing_allocator;
    // re-zero only the span the scratch consumed
    memset(b->buf + self->checkpoint_used, 0, b->used - self->checkpoint_used);
    b->used = self->checkpoint_used;
}

/// Creates a scratch allocator over `backing_allocator`, checkpointing its
/// current state. You MUST pair this with ticl_allocator_bump_scratch_reset
/// once the scratch allocations are no longer needed.
[[nodiscard, maybe_unused]] static inline TiclAllocator
ticl_allocator_bump_scratch_init(
    TiclAllocatorBumpScratch *state, TiclAllocatorBump *backing_allocator)
{
    static const struct __TiclAllocatorInterface mtab = {
        .alloc = ticl_allocator_bump_scratch_alloc,
        .realloc = ticl_allocator_bump_scratch_realloc,
        .free = ticl_allocator_bump_scratch_free,
    };

    state->backing_allocator = backing_allocator;
    state->checkpoint_used = backing_allocator->used;

    return (TiclAllocator){.m = &mtab, .self = state};
}

#if defined(__GNUC__) || defined(__clang__)
/// Declares a bump scratch allocator named `name` over `backing_ptr`, plus
/// its state as `name##_state`. The scratch reset runs automatically when
/// the enclosing scope is left (gcc/clang cleanup attribute; not standard C,
/// hence opt-in). Must be used at block scope with a trailing semicolon.
#define ticl_bump_scratch_scoped(name, backing_ptr)                            \
    TiclAllocatorBumpScratch name##_state                                      \
        __attribute__((cleanup(ticl_allocator_bump_scratch_reset)));           \
    TiclAllocator name =                                                       \
        ticl_allocator_bump_scratch_init(&name##_state, (backing_ptr))
#endif
#endif // TICL_ALLOCATOR_NO_BUMP

// >>> OS ABSTRACTION
// the arena is built on the bump allocator, so both must be included
#if !defined(TICL_ALLOCATOR_NO_ARENA) && !defined(TICL_ALLOCATOR_NO_BUMP)
// platform-specific virtual memory operations used by the arena allocator
#if !defined(_WIN32) && !defined(__unix__) && !defined(__APPLE__)
#error "ticl's arena allocator requires a Unix-like OS or Windows"
#endif

#if defined(_WIN32)
#include <windows.h>
#else
#include <sys/mman.h>
#include <unistd.h>
#endif

[[nodiscard, maybe_unused]] static inline void *ticl__os_mem_map(uint64_t size)
{
#if defined(_WIN32)
    return VirtualAlloc(
        nullptr, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
#else
    void *p = mmap(nullptr, size, PROT_READ | PROT_WRITE,
        MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    return p == MAP_FAILED ? nullptr : p;
#endif
}

[[maybe_unused]] static inline void ticl__os_mem_unmap(
    void *ptr, [[maybe_unused]] uint64_t size)
{
#if defined(_WIN32)
    // VirtualFree releases the whole region; size is ignored
    VirtualFree(ptr, 0, MEM_RELEASE);
#else
    munmap(ptr, size);
#endif
}

[[nodiscard, maybe_unused]] static inline uint64_t ticl__os_page_size(void)
{
    // the page size cannot change while the process runs, so ask the OS once
    // (a racing second call would just write the same value anyway)
    static uint64_t cached = 0;
    if (cached == 0) {
#if defined(_WIN32)
        SYSTEM_INFO info;
        GetSystemInfo(&info);
        cached = info.dwPageSize;
#else
        cached = (uint64_t)sysconf(_SC_PAGESIZE);
#endif
    }
    return cached;
}

// >>> ARENA ALLOCATOR

// Growable arena allocator based on the bump allocator. This allocator
// creates a linked list of instances of its backing allocator. By default,
// the initial node contains a full memory page of backing memory. The growth
// factor for each new node is TICL_ARENA_GROWTH_FACTOR (default 2).
//
// Scratch resets retain nodes created after the checkpoint instead of
// unmapping them: they stay linked past the tail and growth reuses them
// before mapping new memory. ticl_allocator_arena_reset and
// ticl_allocator_arena_deinit do unmap.
//
// Not thread-safe: use one instance per thread.
#ifndef TICL_ARENA_GROWTH_FACTOR
#define TICL_ARENA_GROWTH_FACTOR 2
#endif

typedef struct TiclAllocatorArenaNode
{
    TiclAllocatorBump backing_allocator;
    struct TiclAllocatorArenaNode *next;
    // total size of the underlying OS mapping, header included
    uint64_t mapped_size;
} TiclAllocatorArenaNode;

[[nodiscard]] static inline TiclAllocatorArenaNode *
ticl_allocator_arena_node_init(uint64_t capacity)
{
    uint8_t *buf = ticl__os_mem_map(capacity);
    if (buf == nullptr) {
        return nullptr;
    }
    // fresh OS mappings are already zeroed, so the zero invariant of the
    // backing bump allocator holds without a memset

    TiclAllocatorArenaNode *node = (TiclAllocatorArenaNode *)buf;
    buf += sizeof(TiclAllocatorArenaNode);

    // the node header lives inside the mapping, so the bump allocator only
    // gets what's left
    TiclAllocatorBump state = {};
    (void)ticl_allocator_bump_init(
        &state, buf, capacity - sizeof(TiclAllocatorArenaNode));

    node->backing_allocator = state;
    node->next = nullptr;
    node->mapped_size = capacity;
    return node;
}

// unmaps the node and every node linked after it
static inline void ticl_allocator_arena_node_unmap_chain(
    TiclAllocatorArenaNode *node)
{
    while (node) {
        TiclAllocatorArenaNode *next = node->next;
        ticl__os_mem_unmap(node, node->mapped_size);
        node = next;
    }
}

typedef struct
{
    TiclAllocatorArenaNode *head;
    TiclAllocatorArenaNode *tail;
} TiclAllocatorArena;

// allocates size bytes from the tail; on OOM, advances the tail through
// nodes retained by scratch resets before mapping a new one
[[nodiscard]] static inline TiclAllocResult ticl_allocator_arena_alloc_grow(
    TiclAllocatorArena *a, uint64_t size, uint64_t align)
{
    // reuse retained nodes (kept linked past the tail by scratch resets)
    // before mapping new memory
    while (a->tail->next) {
        a->tail = a->tail->next;
        // retained nodes are dirty; restore the zero invariant before reuse
        memset(
            a->tail->backing_allocator.buf, 0, a->tail->backing_allocator.used);
        a->tail->backing_allocator.used = 0;
        TiclAllocResult res =
            ticl_allocator_bump_alloc(&a->tail->backing_allocator, size, align);
        if (res.err != TiclAllocError_OOM) {
            return res;
        }
    }

    // map a new node; it must be able to fit the allocation plus the
    // worst-case alignment padding (the node header is not aligned to
    // anything beyond alignof(uint64_t))
    uint64_t min_cap = size + (align - 1) + sizeof(TiclAllocatorArenaNode);
    uint64_t new_cap =
        a->tail->backing_allocator.cap * TICL_ARENA_GROWTH_FACTOR;
    if (new_cap < min_cap) {
        new_cap = min_cap;
    }
    TiclAllocatorArenaNode *new_tail = ticl_allocator_arena_node_init(new_cap);
    if (new_tail == nullptr) {
        return (TiclAllocResult){nullptr, TiclAllocError_OOM};
    }
    a->tail->next = new_tail;
    a->tail = new_tail;

    return ticl_allocator_bump_alloc(&a->tail->backing_allocator, size, align);
}

[[nodiscard]] static inline TiclAllocResult ticl_allocator_arena_alloc(
    void *self, uint64_t size, uint64_t align)
{
    TiclAllocatorArena *a = (TiclAllocatorArena *)self;
    if (a->tail == nullptr) {
        // init failed to map any memory
        return (TiclAllocResult){nullptr, TiclAllocError_OOM};
    }

    TiclAllocResult res =
        ticl_allocator_bump_alloc(&a->tail->backing_allocator, size, align);
    if (res.err != TiclAllocError_OOM) {
        return res;
    }

    return ticl_allocator_arena_alloc_grow(a, size, align);
}

[[nodiscard]] static inline TiclAllocResult ticl_allocator_arena_realloc(
    void *self, void *ptr, uint64_t old_size, uint64_t new_size, uint64_t align)
{
    TiclAllocatorArena *a = (TiclAllocatorArena *)self;
    if (a->tail == nullptr) {
        // init failed to map any memory
        return (TiclAllocResult){nullptr, TiclAllocError_OOM};
    }

    TiclAllocResult res = ticl_allocator_bump_realloc(
        &a->tail->backing_allocator, ptr, old_size, new_size, align);
    if (res.err != TiclAllocError_OOM) {
        return res;
    }

    res = ticl_allocator_arena_alloc_grow(a, new_size, align);
    if (res.err != TiclAllocError_None) {
        return res;
    }

    if (ptr != nullptr) {
        memcpy(res.ptr, ptr, old_size < new_size ? old_size : new_size);
    }
    return res;
}

static inline void ticl_allocator_arena_free([[maybe_unused]] void *self,
    [[maybe_unused]] void *ptr, [[maybe_unused]] uint64_t size,
    [[maybe_unused]] uint64_t align)
{
    // NO OP
}

/// Resets the arena: every node except the last one is unmapped; the last
/// node is emptied and becomes the new head. All pointers previously handed
/// out are invalidated, and all live scratch checkpoints with them.
///
/// Node capacities grow monotonically along the chain, so the last node is
/// the largest. Keeping it lets grow/reset loops (e.g. resetting at the end
/// of every loop iteration) settle into a single node instead of regrowing
/// from a small head every time.
[[maybe_unused]] static inline void ticl_allocator_arena_reset(
    TiclAllocatorArena *self)
{
    if (self->head == nullptr) {
        return;
    }
    TiclAllocatorArenaNode *last = self->head;
    while (last->next) {
        last = last->next;
    }
    TiclAllocatorArenaNode *current = self->head;
    while (current != last) {
        TiclAllocatorArenaNode *next = current->next;
        ticl__os_mem_unmap(current, current->mapped_size);
        current = next;
    }
    last->next = nullptr;
    // re-zero the reclaimed span; alloc relies on [used, cap) being zero
    memset(last->backing_allocator.buf, 0, last->backing_allocator.used);
    last->backing_allocator.used = 0;
    self->head = last;
    self->tail = last;
}

/// Unmaps the entire arena, head included. The arena must not be used
/// afterwards.
[[maybe_unused]] static inline void ticl_allocator_arena_deinit(
    TiclAllocatorArena *self)
{
    ticl_allocator_arena_node_unmap_chain(self->head);
    self->head = nullptr;
    self->tail = nullptr;
}

[[nodiscard, maybe_unused]] static inline TiclAllocator
ticl_allocator_arena_init(TiclAllocatorArena *state, uint64_t capacity)
{
    static const struct __TiclAllocatorInterface mtab = {
        .alloc = ticl_allocator_arena_alloc,
        .realloc = ticl_allocator_arena_realloc,
        .free = ticl_allocator_arena_free,
    };

    if (capacity <= sizeof(TiclAllocatorArenaNode)) {
        capacity = ticl__os_page_size();
    }

    state->head = ticl_allocator_arena_node_init(capacity);
    state->tail = state->head;

    return (TiclAllocator){.m = &mtab, .self = state};
}

// >>> ARENA SCRATCH ALLOCATOR
// Scratch allocator on top of an arena allocator. Saves the backing
// allocator's state at init as a checkpoint, so a scope can allocate
// temporary memory and release it all at once.
//
// Usage contract:
// - While the scratch is in use, do NOT alloc/realloc through the backing
//   allocator directly: the scratch is a checkpoint, and interleaved use
//   corrupts data.
// - When the scratch is no longer needed, you MUST call
//   ticl_allocator_arena_scratch_reset before using the backing allocator
//   again. Without it, the scratch's allocations stay consumed and the
//   backing allocator cannot hand that space out again.
// - Nested scratches must be reset in reverse order of creation.
// - realloc of a pointer allocated BEFORE the checkpoint may consume
//   post-checkpoint memory for the copy (or grow the last pre-checkpoint
//   allocation in place past the checkpoint). Don't realloc outer
//   allocations through a scratch.
typedef struct
{
    TiclAllocatorArena *backing_allocator;
    TiclAllocatorArenaNode *checkpoint_node;
    uint64_t checkpoint_used;
} TiclAllocatorArenaScratch;

[[nodiscard]] static inline TiclAllocResult ticl_allocator_arena_scratch_alloc(
    void *self, uint64_t size, uint64_t align)
{
    TiclAllocatorArenaScratch *a = (TiclAllocatorArenaScratch *)self;
    return ticl_allocator_arena_alloc(a->backing_allocator, size, align);
}

[[nodiscard]] static inline TiclAllocResult
ticl_allocator_arena_scratch_realloc(
    void *self, void *ptr, uint64_t old_size, uint64_t new_size, uint64_t align)
{
    TiclAllocatorArenaScratch *a = (TiclAllocatorArenaScratch *)self;
    return ticl_allocator_arena_realloc(
        a->backing_allocator, ptr, old_size, new_size, align);
}

static inline void ticl_allocator_arena_scratch_free(
    [[maybe_unused]] void *self, [[maybe_unused]] void *ptr,
    [[maybe_unused]] uint64_t size, [[maybe_unused]] uint64_t align)
{
    // NO OP
}

/// Resets the backing allocator to the checkpoint taken at init. Pointers
/// handed out through the scratch since init are invalidated; allocations
/// made before init remain valid.
[[maybe_unused]] static inline void ticl_allocator_arena_scratch_reset(
    TiclAllocatorArenaScratch *self)
{
    // nodes created since the checkpoint stay mapped and linked past the
    // tail; growth reuses them before mapping new memory. Only the span the
    // scratch consumed is re-zeroed here; the retained nodes are re-zeroed
    // lazily when growth reuses them
    self->backing_allocator->tail = self->checkpoint_node;
    TiclAllocatorBump *b = &self->checkpoint_node->backing_allocator;
    memset(b->buf + self->checkpoint_used, 0, b->used - self->checkpoint_used);
    b->used = self->checkpoint_used;
}

/// Creates a scratch allocator over `backing_allocator`, checkpointing its
/// current state. You MUST pair this with ticl_allocator_arena_scratch_reset
/// once the scratch allocations are no longer needed.
[[nodiscard, maybe_unused]] static inline TiclAllocator
ticl_allocator_arena_scratch_init(
    TiclAllocatorArenaScratch *state, TiclAllocatorArena *backing_allocator)
{
    static const struct __TiclAllocatorInterface mtab = {
        .alloc = ticl_allocator_arena_scratch_alloc,
        .realloc = ticl_allocator_arena_scratch_realloc,
        .free = ticl_allocator_arena_scratch_free,
    };

    state->backing_allocator = backing_allocator;
    state->checkpoint_used = backing_allocator->tail->backing_allocator.used;
    state->checkpoint_node = backing_allocator->tail;

    return (TiclAllocator){.m = &mtab, .self = state};
}

#if defined(__GNUC__) || defined(__clang__)
/// Declares an arena scratch allocator named `name` over `backing_ptr`, plus
/// its state as `name##_state`. The scratch reset runs automatically when
/// the enclosing scope is left (gcc/clang cleanup attribute; not standard C,
/// hence opt-in). Must be used at block scope with a trailing semicolon.
#define ticl_arena_scratch_scoped(name, backing_ptr)                           \
    TiclAllocatorArenaScratch name##_state                                     \
        __attribute__((cleanup(ticl_allocator_arena_scratch_reset)));          \
    TiclAllocator name =                                                       \
        ticl_allocator_arena_scratch_init(&name##_state, (backing_ptr))
#endif
#endif // !TICL_ALLOCATOR_NO_ARENA && !TICL_ALLOCATOR_NO_BUMP

#endif

/* REFERENCES:
 * interfaces in C:
 * https://terramorpha.github.io/doing-encapsulation-in-c.html
 *
 * ryan fluery - untangling lifetimes:
 * https://www.rfleury.com/p/untangling-lifetimes-the-arena-allocator
 *
 * magicalbat - i hate malloc and free:
 * https://youtu.be/jgiMagdjA1s?si=uxtKGn8coIbk1nNW
 *
 * reddit: Implemented a simple Arena allocator:
 * https://www.reddit.com/r/cprogramming/comments/1pk0cu2/new_to_c_my_first_c_project_implemented_a_simple/?utm_source=share&utm_medium=mweb3x&utm_name=mweb3xcss&utm_term=1
 *
 * ginger bill: memory allocation strategies
 * https://www.gingerbill.org/series/memory-allocation-strategies/
 *
 * antonz: allocators
 * https://antonz.org/allocators/
 *
 * antonz: interfaces in C
 * https://antonz.org/interfaces-in-c/
 *
 * libcaffeine
 * https://codeberg.org/SMicucci/libcaffeine
 *
 * sorber: getting memory using mmap
 * https://youtu.be/XV5sRaSVtXQ?si=sGrvhyWvJ1u_2nCx
 *
 * sorber: map files into memory
 * https://youtu.be/m7E9piHcfr4?si=mPusmfMLbgLtoPuh
 *
 * sorber: shared memory using mmap
 * https://youtu.be/rPV6b8BUwxM?si=p5I0b0PFzbtnLs-1
 *
 * presentation on "understanding mmap"
 * https://youtu.be/8hVLcyBkSXY?si=bIsC7S6-zCVZF_Qz
 */
