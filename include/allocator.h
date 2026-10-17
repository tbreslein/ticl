/* ticl/allocator.h
 * Version: v0.1.0
 *
 * Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

/* REFERENCES:
 * [interfaces in
 * C](https://terramorpha.github.io/doing-encapsulation-in-c.html) [ryan fleury:
 * untangling
 * lifetimes](https://www.rfleury.com/p/untangling-lifetimes-the-arena-allocator)
 * [magicalbat: i hate malloc and
 * free](https://youtu.be/jgiMagdjA1s?si=uxtKGn8coIbk1nNW) [magicalbat: whats
 * better than one arena](https://youtu.be/xuODcuVR_ZE?si=o-gUHfinAdjiCaeX)
 * [reddit: Implemented a simple Arena
 * allocator](https://www.reddit.com/r/cprogramming/comments/1pk0cu2/new_to_c_my_first_c_project_implemented_a_simple/?utm_source=share&utm_medium=mweb3x&utm_name=mweb3xcss&utm_term=1)
 * [ginger bill: memory allocation
 * strategies](https://www.gingerbill.org/series/memory-allocation-strategies/)
 * [antonz: allocators](https://antonz.org/allocators/)
 * [antonz: interfaces in C](https://antonz.org/interfaces-in-c/)
 * [libcaffeine](https://codeberg.org/SMicucci/libcaffeine)
 * [sorber: getting memory using
 * mmap](https://youtu.be/XV5sRaSVtXQ?si=sGrvhyWvJ1u_2nCx) [sorber: map files
 * into memory](https://youtu.be/m7E9piHcfr4?si=mPusmfMLbgLtoPuh) [sorber:
 * shared memory using mmap](https://youtu.be/rPV6b8BUwxM?si=p5I0b0PFzbtnLs-1)
 * [presentation on "understanding
 * mmap"](https://youtu.be/8hVLcyBkSXY?si=bIsC7S6-zCVZF_Qz)
 */

#ifndef TICL_ALLOCATOR_H
#define TICL_ALLOCATOR_H

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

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

// >>> STACK BUMP ALLOCATOR
// Simple bump allocator on a static array

// >>> HEAP BUMP ALLOCATOR
// Simple bump allocator on dynamically allocated memory

// >>> BUMP SCRATCH ALLOCATOR
// Scratch allocator based on a bump allocator

// >>> ARENA ALLOCATOR
// Growable arena allocator based on the heap bump allocator

// >>> ARENA SCRATCH ALLOCATOR
// Scratch allocator based on an arena allocator

#endif
