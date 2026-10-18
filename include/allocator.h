/* ticl/allocator.h
 * Version: v0.1.0
 *
 * Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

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
 * magicalbat: whats better than one arena:
 * https://youtu.be/xuODcuVR_ZE?si=o-gUHfinAdjiCaeX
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

#ifndef TICL_ALLOCATOR_H
#define TICL_ALLOCATOR_H

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

// TODO: make it configurable which allocators to include and then only include
// what we actually need

// needed for allocators that use memcpy and/or memmove
#include <string.h>

// needed for arenas to use mmap and munmap
#include <sys/mman.h>

// needed for getpagesize
#include <unistd.h>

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

struct __TiclAllocatorInterface
{
    TiclAllocResult (*alloc)(void *self, size_t size, size_t align);
    TiclAllocResult (*realloc)(
        void *self, void *ptr, size_t old_size, size_t new_size, size_t align);
    void (*free)(void *self, void *ptr, size_t size, size_t align);
};

typedef struct
{
    const struct __TiclAllocatorInterface *m;
    void *self;
} TiclAllocator;

[[maybe_unused]] static inline size_t ticl_calc_size(size_t size, size_t count)
{
    if (count > 0 && size > SIZE_MAX / count) {
        return 0;
    }
    return size * count;
}

/// Allocates an item of type T, and returns a TiclAllocResult
#define ticl_alloc(a, T) ((a).m->alloc((a).self, sizeof(T), alignof(T)))

/// Allocates n items of type T, and returns a TiclAllocResult
#define ticl_alloc_n(a, T, n)                                                  \
    ((a).m->alloc((a).self, ticl_calc_size(sizeof(T), (n)), alignof(T)))

/// Free an item allocated with ticl_alloc.
#define ticl_free(a, ptr)                                                      \
    ((a).m->free((a).self, (ptr), sizeof(*(ptr)), alignof(typeof(*(ptr)))))

/// Free n item allocated with ticl_alloc_n.
#define ticl_free_n(a, ptr, n)                                                 \
    ((a).m->free((a).self, (ptr), ticl_calc_size(sizeof(*(ptr)), (n)),         \
        alignof(typeof(*(ptr)))))

// >>> LIBC-ALLOCATOR
// for when you just want to run malloc and free under the hood
[[nodiscard]] static inline TiclAllocResult ticl_allocator_libc_alloc(
    [[maybe_unused]] void *self, size_t size, [[maybe_unused]] size_t align)
{
    if (size == 0) {
        return (TiclAllocResult){nullptr, TiclAllocError_Overflow};
    }

    void *ptr = malloc(size);
    if (!ptr) {
        return (TiclAllocResult){nullptr, TiclAllocError_OOM};
    }

    return (TiclAllocResult){ptr, TiclAllocError_None};
}

[[nodiscard]] static inline TiclAllocResult ticl_allocator_libc_realloc(
    [[maybe_unused]] void *self, void *ptr, [[maybe_unused]] size_t old_size,
    size_t new_size, [[maybe_unused]] size_t align)
{
    if (new_size == 0) {
        return (TiclAllocResult){ptr, TiclAllocError_Overflow};
    }

    void *new_ptr = realloc(ptr, new_size);
    if (!new_ptr) {
        return (TiclAllocResult){ptr, TiclAllocError_OOM};
    }

    return (TiclAllocResult){new_ptr, TiclAllocError_None};
}

static inline void ticl_allocator_libc_free([[maybe_unused]] void *self,
    void *ptr, [[maybe_unused]] size_t size, [[maybe_unused]] size_t align)
{
    free(ptr);
}

[[nodiscard, maybe_unused]] static inline TiclAllocator
ticl_allocator_libc_init(void)
{
    static const struct __TiclAllocatorInterface mtab = {
        .alloc = ticl_allocator_libc_alloc,
        .realloc = ticl_allocator_libc_realloc,
        .free = ticl_allocator_libc_free,
    };
    return (TiclAllocator){.m = &mtab, .self = nullptr};
}

// >>> BUMP ALLOCATOR

// Simple bump allocator over a caller-provided buffer; the buffer may have
// any storage duration (static, stack, heap) and any alignment
typedef struct
{
    uint8_t *buf;
    size_t cap;
    size_t used;
} TiclAllocatorBump;

[[nodiscard]] static inline TiclAllocResult ticl_allocator_bump_alloc(
    void *self, size_t size, size_t align)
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
    size_t offset = (size_t)(start - (uintptr_t)a->buf);
    if (offset > a->cap || size > a->cap - offset) {
        return (TiclAllocResult){nullptr, TiclAllocError_OOM};
    }

    a->used = offset + size;
    return (TiclAllocResult){(void *)start, TiclAllocError_None};
}

[[nodiscard]] static inline TiclAllocResult ticl_allocator_bump_realloc(
    void *self, void *ptr, size_t old_size, size_t new_size, size_t align)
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
        size_t start = a->used - old_size;
        if (new_size > a->cap - start) {
            return (TiclAllocResult){nullptr, TiclAllocError_OOM};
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
    [[maybe_unused]] void *ptr, [[maybe_unused]] size_t size,
    [[maybe_unused]] size_t align)
{
    // NO OP
}

/// Resets the allocator so the whole buffer can be reused. All pointers
/// previously handed out are invalidated.
[[maybe_unused]] static inline void ticl_allocator_bump_reset(
    TiclAllocatorBump *self)
{
    self->used = 0;
}

[[nodiscard, maybe_unused]] static inline TiclAllocator
ticl_allocator_bump_init(
    TiclAllocatorBump *state, uint8_t *buf, size_t capacity)
{
    static const struct __TiclAllocatorInterface mtab = {
        .alloc = ticl_allocator_bump_alloc,
        .realloc = ticl_allocator_bump_realloc,
        .free = ticl_allocator_bump_free,
    };

    state->buf = buf;
    state->cap = capacity;
    state->used = 0;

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
typedef struct
{
    TiclAllocatorBump *backing_allocator;
    size_t checkpoint_used;
} TiclAllocatorBumpScratch;

[[nodiscard]] static inline TiclAllocResult ticl_allocator_bump_scratch_alloc(
    void *self, size_t size, size_t align)
{
    TiclAllocatorBumpScratch *a = (TiclAllocatorBumpScratch *)self;
    return ticl_allocator_bump_alloc(a->backing_allocator, size, align);
}

[[nodiscard]] static inline TiclAllocResult ticl_allocator_bump_scratch_realloc(
    void *self, void *ptr, size_t old_size, size_t new_size, size_t align)
{
    TiclAllocatorBumpScratch *a = (TiclAllocatorBumpScratch *)self;
    return ticl_allocator_bump_realloc(
        a->backing_allocator, ptr, old_size, new_size, align);
}

static inline void ticl_allocator_bump_scratch_free([[maybe_unused]] void *self,
    [[maybe_unused]] void *ptr, [[maybe_unused]] size_t size,
    [[maybe_unused]] size_t align)
{
    // NO OP
}

/// Resets the backing allocator to the checkpoint taken at init. Pointers
/// handed out through the scratch since init are invalidated; allocations
/// made before init remain valid.
[[maybe_unused]] static inline void ticl_allocator_bump_scratch_reset(
    TiclAllocatorBumpScratch *self)
{
    self->backing_allocator->used = self->checkpoint_used;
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

// >>> ARENA ALLOCATOR

// Growable arena allocator based on the bump allocator. This allocator creates
// a linked list of instances of its backing allocator. By default, the initial
// node contains a full memory page of backing memory. The growth factor for
// each new node is 2.
typedef struct TiclAllocatorArenaNode
{
    TiclAllocatorBump backing_allocator;
    struct TiclAllocatorArenaNode *next;
} TiclAllocatorArenaNode;

[[nodiscard]] static inline TiclAllocatorArenaNode *
ticl_allocator_arena_node_init(size_t capacity)
{
    // TODO: this only works on macos and linux; needs VirtualAlloc on windows
    // don't know what to use on openbsd, freebsd and netbsd
    uint8_t *buf = mmap(nullptr, capacity, PROT_READ | PROT_WRITE,
        MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);

    TiclAllocatorArenaNode *node = (TiclAllocatorArenaNode *)buf;
    buf += sizeof(TiclAllocatorArenaNode);

    TiclAllocatorBump state = {};
    (void)ticl_allocator_bump_init(&state, buf, capacity);

    node->backing_allocator = state;
    node->next = nullptr;
    return node;
}

typedef struct
{
    TiclAllocatorArenaNode *head;
    TiclAllocatorArenaNode *tail;
} TiclAllocatorArena;

[[nodiscard]] static inline TiclAllocResult ticl_allocator_arena_alloc(
    void *self, size_t size, size_t align)
{
    TiclAllocatorArena *a = (TiclAllocatorArena *)self;
    TiclAllocResult res =
        ticl_allocator_bump_alloc(&a->tail->backing_allocator, size, align);

    if (res.err != TiclAllocError_OOM) {
        return res;
    }

    // backing allocator is full, so need to add a new node
    TiclAllocatorArenaNode *new_tail =
        ticl_allocator_arena_node_init(a->tail->backing_allocator.cap * 2);
    a->tail->next = new_tail;
    a->tail = new_tail;

    res = ticl_allocator_bump_alloc(a->tail, size, align);

    return (TiclAllocResult){.ptr = res.ptr, res.err};
}

[[nodiscard]] static inline TiclAllocResult ticl_allocator_arena_realloc(
    void *self, void *ptr, size_t old_size, size_t new_size, size_t align)
{
    TiclAllocatorArena *a = (TiclAllocatorArena *)self;
    TiclAllocResult res = ticl_allocator_bump_realloc(
        &a->tail->backing_allocator, ptr, old_size, new_size, align);

    if (res.err != TiclAllocError_OOM) {
        return res;
    }

    // // backing allocator is full, so need to add a new node
    TiclAllocatorArenaNode *new_tail =
        ticl_allocator_arena_node_init(a->tail->backing_allocator.cap * 2);
    a->tail->next = new_tail;
    a->tail = new_tail;

    res = ticl_allocator_bump_alloc(a->tail, new_size, align);
    if (res.err != TiclAllocError_None) {
        return res;
    }

    memcpy(res.ptr, ptr, old_size < new_size ? old_size : new_size);
    return res;
}

static inline void ticl_allocator_arena_free([[maybe_unused]] void *self,
    [[maybe_unused]] void *ptr, [[maybe_unused]] size_t size,
    [[maybe_unused]] size_t align)
{
    // NO OP
}

/// Resets the backing allocator to the checkpoint taken at init. Pointers
/// handed out through the scratch since init are invalidated; allocations
/// made before init remain valid.
[[maybe_unused]] static inline void ticl_allocator_arena_reset(
    TiclAllocatorArena *self)
{
    TiclAllocatorArenaNode *current = self->head;
    while (current->next) {
        // TODO: this only works on macos and linux; needs VirtualFree on
        // windows; don't know what to use on openbsd, freebsd and netbsd
        munmap(current, current->backing_allocator.cap);
        current = current->next;
    }
}

[[nodiscard, maybe_unused]] static inline TiclAllocator
ticl_allocator_arena_init(TiclAllocatorArena *state, size_t capacity)
{
    static const struct __TiclAllocatorInterface mtab = {
        .alloc = ticl_allocator_arena_alloc,
        .realloc = ticl_allocator_arena_realloc,
        .free = ticl_allocator_arena_free,
    };

    if (capacity == 0) {
        // TODO: don't know which platforms actually support this function
        capacity = getpagesize();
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
typedef struct
{
    TiclAllocatorArena *backing_allocator;
    TiclAllocatorArenaNode *checkpoint_node;
    size_t checkpoint_used;
} TiclAllocatorArenaScratch;

[[nodiscard]] static inline TiclAllocResult ticl_allocator_arena_scratch_alloc(
    void *self, size_t size, size_t align)
{
    TiclAllocatorArenaScratch *a = (TiclAllocatorArenaScratch *)self;
    return ticl_allocator_arena_alloc(a->backing_allocator, size, align);
}

[[nodiscard]] static inline TiclAllocResult
ticl_allocator_arena_scratch_realloc(
    void *self, void *ptr, size_t old_size, size_t new_size, size_t align)
{
    TiclAllocatorArenaScratch *a = (TiclAllocatorArenaScratch *)self;
    return ticl_allocator_arena_realloc(
        a->backing_allocator, ptr, old_size, new_size, align);
}

static inline void ticl_allocator_arena_scratch_free(
    [[maybe_unused]] void *self, [[maybe_unused]] void *ptr,
    [[maybe_unused]] size_t size, [[maybe_unused]] size_t align)
{
    // NO OP
}

/// Resets the backing allocator to the checkpoint taken at init. Pointers
/// handed out through the scratch since init are invalidated; allocations
/// made before init remain valid.
[[maybe_unused]] static inline void ticl_allocator_arena_scratch_reset(
    TiclAllocatorArenaScratch *self)
{
    self->backing_allocator->tail = self->checkpoint_node;
    self->backing_allocator->tail->backing_allocator.used =
        self->checkpoint_used;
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

#endif
