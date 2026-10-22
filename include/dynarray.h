/* ticl/dynarray.h
 * Version: v0.1.0
 *
 * Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

/* USAGE:
 * Header template for a dynamic array, stb-style: the array is a plain
 * TICL_ARRAY_T* whose length and capacity live in a header just before the
 * pointer. Design copied from https://www.davidpriver.com/ctemplates.html
 *
 * Define TICL_ARRAY_T before including; the header pastes it into the
 * generated function names:
 *
 *   #define TICL_ARRAY_T int
 *   #include "ticl/dynarray.h"   // generates array_int_init, ...
 *
 *   int *xs = nullptr;           // nullptr is a valid empty array
 *   array_int_init(&xs, 0, 8, allocator);
 *   array_int_push_back(&xs, 42, allocator);
 *   uint64_t n = ticl_array_len(xs);
 *
 * init, ensure_capacity, ensure_capacity_exact and push_back take a
 * TICL_ARRAY_T** because they may (re)allocate and move the buffer; the other
 * functions take the plain pointer.
 *
 * Optional defines before including:
 *   TICL_ARRAY_NAME       base name, default array_<TICL_ARRAY_T>; the default
 *                         only works when TICL_ARRAY_T is a single identifier
 *                         (for e.g. struct foo, define TICL_ARRAY_NAME
 *                         yourself)
 *   TICL_ARRAY_PREFIX     function prefix, default <TICL_ARRAY_NAME>_
 *   TICL_ARRAY_LINKAGE    default static inline
 *   TICL_ARRAY_DECLS_ONLY emit declarations only
 *
 * Redefinition rules: each include pastes real functions, so a given
 * TICL_ARRAY_NAME may be instantiated only once per translation unit.
 * Different names in one TU are fine. The same name in several TUs is fine
 * with the default static inline linkage; with external linkage, include once
 * normally (definitions) and with TICL_ARRAY_DECLS_ONLY everywhere else.
 */

#ifndef DYN_ARRAY_HEADER_H
#define DYN_ARRAY_HEADER_H

#include "allocator.h"
#include <assert.h>
#include <stddef.h>
#include <stdint.h>

typedef struct
{
    uint64_t len;
    uint64_t cap;
} TiclArrayHeader;

// ticl_array_header doesn't perform a null check, so be careful.
// ticl_array_len/cap evaluate `a` multiple times: only pass plain variables,
// never expressions with side effects (function calls, i++, ...)
#define ticl_array_header(a) ((TiclArrayHeader *)(a) - 1)
#define ticl_array_len(a) ((a) != nullptr ? ticl_array_header((a))->len : 0)
#define ticl_array_cap(a) ((a) != nullptr ? ticl_array_header((a))->cap : 0)

// Why three COMB macros: you need exactly that much indirection. Arguments
// adjacent to ## are not macro-expanded, so pre##word can only live in the
// innermost macro (COMB2). COMB1 exists to force TICL_ARRAY_PREFIX to expand to
// array_int_ before the paste. IMPL is just the public alias so call sites read
// nicely. Minimal form is IMPL → COMB1 → COMB2, which is what you have.
#define TICL_ARRAY_IMPL(word) TICL_ARRAY_COMB1(TICL_ARRAY_PREFIX, word)
#define TICL_ARRAY_COMB1(pre, word) TICL_ARRAY_COMB2(pre, word)
#define TICL_ARRAY_COMB2(pre, word) pre##word

static inline uint8_t *_ticl_array_set_header_and_array(
    uint8_t *base_ptr, uint64_t offset, uint64_t len, uint64_t cap)
{
    TiclArrayHeader *header =
        (TiclArrayHeader *)(base_ptr + offset - sizeof(TiclArrayHeader));
    header->len = len;
    header->cap = cap;
    return base_ptr + offset;
}

// the [pad][header][items] layout shared by init and ensure_capacity_exact.
// the padding sits in front of the header, so the header always ends up
// immediately before the items and ticl_array_header keeps working
typedef struct
{
    // where the items start, relative to the base pointer of the allocation
    uint64_t offset;
    // the alignment to request from the allocator
    uint64_t align;
} TiclArrayLayout;

static inline TiclArrayLayout _ticl_array_layout(uint64_t type_align)
{
    TiclArrayLayout layout;
    layout.offset = type_align > sizeof(TiclArrayHeader)
                        ? type_align
                        : sizeof(TiclArrayHeader);
    layout.align =
        type_align > alignof(uint64_t) ? type_align : alignof(uint64_t);
    return layout;
}

// this endif is intentional here. this is a template header, so the point is
// including it multiple times for different types.
#endif

#ifndef TICL_ARRAY_T
#error "TICL_ARRAY_T must be defined when including this header."
#endif

// the name of the generated data type. by default, this will just be
// array_<TICL_ARRAY_T>, so for an array of ints this is array_int.
#ifndef TICL_ARRAY_NAME
#define TICL_ARRAY_NAME                                                        \
    TICL_ARRAY_COMB1(TICL_ARRAY_COMB1(array, _), TICL_ARRAY_T)
#endif

// prefix for generated functions
#ifndef TICL_ARRAY_PREFIX
#define TICL_ARRAY_PREFIX TICL_ARRAY_COMB1(TICL_ARRAY_NAME, _)
#endif

// customize the linkage of the functions
#ifndef TICL_ARRAY_LINKAGE
#define TICL_ARRAY_LINKAGE static inline
#endif

#define TICL_ARRAY_init TICL_ARRAY_IMPL(init)
#define TICL_ARRAY_clear TICL_ARRAY_IMPL(clear)
#define TICL_ARRAY_clear_zeroed TICL_ARRAY_IMPL(clear_zeroed)
#define TICL_ARRAY_ensure_capacity TICL_ARRAY_IMPL(ensure_capacity)
#define TICL_ARRAY_ensure_capacity_exact TICL_ARRAY_IMPL(ensure_capacity_exact)
#define TICL_ARRAY_push_back TICL_ARRAY_IMPL(push_back)
#define TICL_ARRAY_pop_back TICL_ARRAY_IMPL(pop_back)
#define TICL_ARRAY_remove_stable_at_idx TICL_ARRAY_IMPL(remove_stable_at_idx)
#define TICL_ARRAY_swap_remove_at_idx TICL_ARRAY_IMPL(swap_remove_at_idx)

#ifdef TICL_ARRAY_DECLS_ONLY

TICL_ARRAY_LINKAGE
TiclAllocResult TICL_ARRAY_init(
    TICL_ARRAY_T **a, uint64_t len, uint64_t cap, TiclAllocator allocator);

TICL_ARRAY_LINKAGE
void TICL_ARRAY_clear(TICL_ARRAY_T *a);

TICL_ARRAY_LINKAGE
void TICL_ARRAY_clear_zeroed(TICL_ARRAY_T *a);

TICL_ARRAY_LINKAGE
TiclAllocResult TICL_ARRAY_ensure_capacity(
    TICL_ARRAY_T **a, uint64_t min_capacity, TiclAllocator allocator);

TICL_ARRAY_LINKAGE
TiclAllocResult TICL_ARRAY_ensure_capacity_exact(
    TICL_ARRAY_T **a, uint64_t capacity, TiclAllocator allocator);

TICL_ARRAY_LINKAGE
TiclAllocResult TICL_ARRAY_push_back(
    TICL_ARRAY_T **a, TICL_ARRAY_T item, TiclAllocator allocator);

TICL_ARRAY_LINKAGE
TICL_ARRAY_T TICL_ARRAY_pop_back(TICL_ARRAY_T *a);

TICL_ARRAY_LINKAGE
TICL_ARRAY_T TICL_ARRAY_remove_stable_at_idx(TICL_ARRAY_T *a, uint64_t i);

TICL_ARRAY_LINKAGE
TICL_ARRAY_T TICL_ARRAY_swap_remove_at_idx(TICL_ARRAY_T *a, uint64_t i);

#else

TICL_ARRAY_LINKAGE
TiclAllocResult TICL_ARRAY_init(
    TICL_ARRAY_T **a, uint64_t len, uint64_t cap, TiclAllocator allocator)
{
    static_assert(sizeof(TiclArrayHeader) == 16);
    if (len > cap) {
        return (TiclAllocResult){nullptr, TiclAllocError_Overflow};
    }

    // offset/align of the [pad][header][items] layout; the padding sits in
    // front of the header for over-aligned item types (see _ticl_array_layout)
    TiclArrayLayout layout = _ticl_array_layout(alignof(TICL_ARRAY_T));

    uint64_t items_size = ticl_calc_size(sizeof(TICL_ARRAY_T), cap);

    if ((cap > 0 && items_size == 0) ||
        items_size > UINT64_MAX - layout.offset) {
        return (TiclAllocResult){nullptr, TiclAllocError_Overflow};
    }

    // ticl_alloc_bytes aligns to 2, which is too weak for the uint64_t header
    // and for most element types, so call the allocator directly
    TiclAllocResult res = allocator.m->alloc(
        allocator.self, items_size + layout.offset, layout.align);

    if (res.err != TiclAllocError_None) {
        return res;
    }

    // calculate the header placement by starting from the base pointer, adding
    // the offset to where the actual array will start, and subtracting the size
    // of the header.
    *a = (TICL_ARRAY_T *)_ticl_array_set_header_and_array(
        (uint8_t *)res.ptr, layout.offset, len, cap);
    return (TiclAllocResult){*a, TiclAllocError_None};
}

TICL_ARRAY_LINKAGE
void TICL_ARRAY_clear(TICL_ARRAY_T *a)
{ // TODO
}

TICL_ARRAY_LINKAGE
void TICL_ARRAY_clear_zeroed(TICL_ARRAY_T *a)
{ // TODO
}

TICL_ARRAY_LINKAGE
TiclAllocResult TICL_ARRAY_ensure_capacity_exact(
    TICL_ARRAY_T **a, uint64_t capacity, TiclAllocator allocator)
{
    if (*a == nullptr) {
        return (TiclAllocResult){*a, TiclAllocError_Overflow};
    }

    TiclArrayHeader *header = ticl_array_header(*a);
    if (capacity <= header->cap) {
        // never shrinks; shrinking would be a separate operation
        return (TiclAllocResult){*a, TiclAllocError_None};
    }

    // the layout must match init
    TiclArrayLayout layout = _ticl_array_layout(alignof(TICL_ARRAY_T));
    uint64_t items_size = ticl_calc_size(sizeof(TICL_ARRAY_T), capacity);
    if (items_size == 0 || items_size > UINT64_MAX - layout.offset) {
        return (TiclAllocResult){*a, TiclAllocError_Overflow};
    }

    // the len must be saved before the realloc since the header may move
    uint64_t len = header->len;

    // realloc the whole allocation starting from its base pointer, which
    // lives (layout.offset - sizeof(TiclArrayHeader)) bytes in front of the
    // header
    uint8_t *base =
        (uint8_t *)header - (layout.offset - sizeof(TiclArrayHeader));
    uint64_t old_size = header->cap * sizeof(TICL_ARRAY_T) + layout.offset;
    TiclAllocResult res = allocator.m->realloc(allocator.self, base, old_size,
        items_size + layout.offset, layout.align);

    if (res.err != TiclAllocError_None) {
        return (TiclAllocResult){*a, res.err};
    }

    *a = (TICL_ARRAY_T *)_ticl_array_set_header_and_array(
        (uint8_t *)res.ptr, layout.offset, len, capacity);
    return (TiclAllocResult){*a, TiclAllocError_None};
}

TICL_ARRAY_LINKAGE
TiclAllocResult TICL_ARRAY_ensure_capacity(
    TICL_ARRAY_T **a, uint64_t min_capacity, TiclAllocator allocator)
{
    if (*a == nullptr) {
        return (TiclAllocResult){*a, TiclAllocError_Overflow};
    }

    uint64_t current_cap = ticl_array_cap(*a);
    if (current_cap < min_capacity) {
        // grow geometrically from the current capacity, but at least up to
        // the requested minimum
        uint64_t new_cap = min_capacity;
        if (current_cap <= UINT64_MAX / 2 && current_cap * 2 > new_cap) {
            new_cap = current_cap * 2;
        }
        TiclAllocResult res =
            TICL_ARRAY_ensure_capacity_exact(a, new_cap, allocator);

        if (res.err != TiclAllocError_None) {
            return res;
        }
    }

    return (TiclAllocResult){*a, TiclAllocError_None};
}

TICL_ARRAY_LINKAGE
TiclAllocResult TICL_ARRAY_push_back(
    TICL_ARRAY_T **a, TICL_ARRAY_T item, TiclAllocator allocator)
{
    if (*a == nullptr) {
        return (TiclAllocResult){*a, TiclAllocError_Overflow};
    }

    TiclArrayHeader *header = ticl_array_header(*a);
    if (header->len >= header->cap) {
        // double the capacity, but start at 1 for empty arrays
        uint64_t new_cap = header->cap > 0 ? header->cap * 2 : 1;
        TiclAllocResult res =
            TICL_ARRAY_ensure_capacity_exact(a, new_cap, allocator);
        if (res.err != TiclAllocError_None) {
            return res;
        }
        // since a has been reallocated, the header probably moved as well.
        header = ticl_array_header(*a);
    }

    (*a)[header->len] = item;
    header->len += 1;
    return (TiclAllocResult){*a, TiclAllocError_None};
}

TICL_ARRAY_LINKAGE
TICL_ARRAY_T TICL_ARRAY_pop_back(TICL_ARRAY_T *a)
{
    // TODO
}

TICL_ARRAY_LINKAGE
TICL_ARRAY_T TICL_ARRAY_remove_stable_at_idx(TICL_ARRAY_T *a, uint64_t i)
{
    // TODO
}

TICL_ARRAY_LINKAGE
TICL_ARRAY_T TICL_ARRAY_swap_remove_at_idx(TICL_ARRAY_T *a, uint64_t i)
{
    // TODO
}

#endif

#undef TICL_ARRAY_init
#undef TICL_ARRAY_clear
#undef TICL_ARRAY_clear_zeroed
#undef TICL_ARRAY_ensure_capacity
#undef TICL_ARRAY_ensure_capacity_exact
#undef TICL_ARRAY_push_back
#undef TICL_ARRAY_pop_back
#undef TICL_ARRAY_remove_stable_at_idx
#undef TICL_ARRAY_swap_remove_at_idx
#undef TICL_ARRAY_LINKAGE
#undef TICL_ARRAY_PREFIX
#undef TICL_ARRAY_NAME
#undef TICL_ARRAY_T

#ifdef TICL_ARRAY_DECLS_ONLY
#undef TICL_ARRAY_DECLS_ONLY
#endif

/* TESTING (when test/dynarray.c gets written):
 * Use the bump allocator as the primary test allocator: its fixed buffer
 * lets us control available memory exactly, so functions that may reallocate
 * can be checked to grow precisely when expected (allocations past the
 * budget fail with OOM instead of silently succeeding). Add sanity checks
 * with the libc and arena allocators on top.
 */

/* REFERENCES:
 * templates in C
 * https://www.davidpriver.com/ctemplates.html
 *
 * dynamic arrays in C
 * https://www.bytesbeneath.com/p/dynamic-arrays-in-c
 */
