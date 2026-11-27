/* ticl/dynarray.h
 * Version: v0.1.0
 *
 * Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

/* USAGE:
 * Header template for a dynamic array, stb-style: the array is a plain
 * TICL_ARRAY_T* whose length and capacity live in a header just before the
 * pointer.
 *
 * Template header design was copied from:
 * https://www.davidpriver.com/ctemplates.html
 *
 * Define TICL_ARRAY_T before including; the header pastes it into the
 * generated function names:
 *
 *   #define TICL_ARRAY_T int
 *   #include "ticl/dynarray.h"   // generates array_int_init, ...
 *
 *   int *xs = nullptr; // nullptr is a valid empty array
 *   array_int_init(&xs, 0, 8, allocator);
 *   array_int_push_back(&xs, 42, allocator);
 *   int last = array_int_pop_back(xs);
 *   // keeps order, O(n)
 *   int gone = array_int_remove_stable_at_idx(xs, 0);
 *   // O(1), moves the last element into the gap
 *   gone = array_int_swap_remove_at_idx(xs, 0);
 *   array_int_clear(xs); // len = 0, keeps capacity
 *   // frees the memory and nulls the pointer
 *   array_int_deinit(&xs, allocator);
 *   uint64_t n = ticl_array_len(xs);
 *
 *   // slices are non-owning {data, len} views into the buffer, for
 *   // splitting an array into ranges without tracking offsets by hand
 *   array_int_slice head = array_int_slice_of(xs, 0, 2);
 *   array_int_slice tail = array_int_slice_of(xs, 2, UINT64_MAX);
 *   array_int_slice rest = array_int_slice_sub(head, 1, UINT64_MAX);
 *   int first = array_int_slice_at(head, 0); // asserts on out of range
 *
 * init, ensure_capacity, ensure_capacity_exact and push_back take a
 * TICL_ARRAY_T** because they may (re)allocate and move the buffer; deinit
 * takes one as well, to null the caller's pointer. The other functions take
 * the plain pointer.
 *
 * Semantics: pop_back and the remove functions return the removed element and
 * zero the vacated slot; popping an empty array or removing an out-of-range
 * index is a bug and traps via assert (compiled out under NDEBUG).
 * ensure_capacity grows geometrically (doubling) but at least to the given
 * minimum; ensure_capacity_exact grows to exactly the given capacity and
 * never shrinks. Element types with an alignment beyond 16 are supported via
 * padding in front of the header (see _ticl_array_layout).
 *
 * Slices alias the array's buffer: any operation that may reallocate it
 * (push_back, ensure_capacity, deinit) invalidates every slice taken from
 * it. Slices own nothing and never touch the allocator.
 *
 * Lifetime: with the libc allocator you MUST call deinit to release the
 * memory (it computes the base pointer through the padding, which callers
 * cannot do by hand). With bump and arena allocators free is a no-op, so
 * deinit only nulls the pointer; their memory is reclaimed wholesale via
 * their reset/deinit functions.
 *
 * Convention: struct fields starting with _ (the array header) are
 * internal; read len/cap through the ticl_array_len/cap macros.
 *
 * Optional defines before including:
 *   TICL_ARRAY_NAME       base name, default array_<TICL_ARRAY_T>; the default
 *                         only works when TICL_ARRAY_T is a single identifier
 *                         (for e.g. struct foo, define TICL_ARRAY_NAME
 *                         yourself)
 *   TICL_ARRAY_PREFIX     function prefix, default <TICL_ARRAY_NAME>_
 *   TICL_SLICE_NAME       slice type name, default <TICL_ARRAY_NAME>_slice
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
#include <string.h>

/// The bookkeeping header living immediately before an array's items;
/// accessed via ticl_array_header (never allocated by hand).
typedef struct
{
    uint64_t _len;
    uint64_t _cap;
} TiclArrayHeader;

/// Header of array `a`. No null check; `a` must be a live array.
/// len/cap evaluate `a` multiple times: only pass plain variables, never
/// expressions with side effects (function calls, i++, ...)
#define ticl_array_header(a) ((TiclArrayHeader *)(a) - 1)
/// Number of elements in `a`; 0 for nullptr.
#define ticl_array_len(a) ((a) != nullptr ? ticl_array_header((a))->_len : 0)
/// Capacity of `a`; 0 for nullptr.
#define ticl_array_cap(a) ((a) != nullptr ? ticl_array_header((a))->_cap : 0)

#define TICL_ARRAY_IMPL(word) TICL_ARRAY_COMB1(TICL_ARRAY_PREFIX, word)
#define TICL_ARRAY_COMB1(pre, word) TICL_ARRAY_COMB2(pre, word)
#define TICL_ARRAY_COMB2(pre, word) pre##word

static inline uint8_t *_ticl_array_set_header_and_array(
    uint8_t *base_ptr, uint64_t offset, uint64_t len, uint64_t cap)
{
    TiclArrayHeader *header =
        (TiclArrayHeader *)(base_ptr + offset - sizeof(TiclArrayHeader));
    header->_len = len;
    header->_cap = cap;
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

// name of the generated slice type
#ifndef TICL_SLICE_NAME
#define TICL_SLICE_NAME TICL_ARRAY_COMB1(TICL_ARRAY_NAME, _slice)
#endif

/// A non-owning view into an array's buffer as a fat pointer making it cheap to
/// copy.
/// WARNING: any operation that may reallocate the array (push_back,
/// ensure_capacity, deinit) invalidates all slices taken from it.
typedef struct
{
    TICL_ARRAY_T *data;
    uint64_t len;
} TICL_SLICE_NAME;

#define TICL_ARRAY_init TICL_ARRAY_IMPL(init)
#define TICL_ARRAY_deinit TICL_ARRAY_IMPL(deinit)
#define TICL_ARRAY_clear TICL_ARRAY_IMPL(clear)
#define TICL_ARRAY_clear_zeroed TICL_ARRAY_IMPL(clear_zeroed)
#define TICL_ARRAY_ensure_capacity TICL_ARRAY_IMPL(ensure_capacity)
#define TICL_ARRAY_ensure_capacity_exact TICL_ARRAY_IMPL(ensure_capacity_exact)
#define TICL_ARRAY_push_back TICL_ARRAY_IMPL(push_back)
#define TICL_ARRAY_pop_back TICL_ARRAY_IMPL(pop_back)
#define TICL_ARRAY_remove_stable_at_idx TICL_ARRAY_IMPL(remove_stable_at_idx)
#define TICL_ARRAY_swap_remove_at_idx TICL_ARRAY_IMPL(swap_remove_at_idx)
#define TICL_ARRAY_slice_of TICL_ARRAY_IMPL(slice_of)
#define TICL_ARRAY_slice_sub TICL_ARRAY_IMPL(slice_sub)
#define TICL_ARRAY_slice_at TICL_ARRAY_IMPL(slice_at)

#ifdef TICL_ARRAY_DECLS_ONLY

TICL_ARRAY_LINKAGE
TiclAllocResult TICL_ARRAY_init(
    TICL_ARRAY_T **a, uint64_t len, uint64_t cap, TiclAllocator allocator);

TICL_ARRAY_LINKAGE
void TICL_ARRAY_deinit(TICL_ARRAY_T **a, TiclAllocator allocator);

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

TICL_ARRAY_LINKAGE
TICL_SLICE_NAME TICL_ARRAY_slice_of(
    TICL_ARRAY_T *a, uint64_t offset, uint64_t len);

TICL_ARRAY_LINKAGE
TICL_SLICE_NAME TICL_ARRAY_slice_sub(
    TICL_SLICE_NAME s, uint64_t offset, uint64_t len);

TICL_ARRAY_LINKAGE
TICL_ARRAY_T TICL_ARRAY_slice_at(TICL_SLICE_NAME s, uint64_t i);

#else

/// Allocates an array with the given len and cap. Takes a TICL_ARRAY_T**
/// because it writes the new buffer pointer through it. len > cap is an
/// error (Overflow).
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

/// Frees the whole allocation (header included) and nulls *a. No-op on
/// nullptr. With bump/arena allocators free is a no-op, so this only nulls
/// the pointer.
TICL_ARRAY_LINKAGE
void TICL_ARRAY_deinit(TICL_ARRAY_T **a, TiclAllocator allocator)
{
    if (*a == nullptr) {
        return;
    }

    // free the whole allocation starting from its base pointer, which lives
    // (layout.offset - sizeof(TiclArrayHeader)) bytes in front of the header
    TiclArrayHeader *header = ticl_array_header(*a);
    TiclArrayLayout layout = _ticl_array_layout(alignof(TICL_ARRAY_T));
    uint8_t *base =
        (uint8_t *)header - (layout.offset - sizeof(TiclArrayHeader));
    uint64_t size = header->_cap * sizeof(TICL_ARRAY_T) + layout.offset;
    allocator.m->free(allocator.self, base, size, layout.align);
    *a = nullptr;
}

/// Sets len to 0, keeping the capacity for reuse. Items are not wiped.
TICL_ARRAY_LINKAGE
void TICL_ARRAY_clear(TICL_ARRAY_T *a)
{
    TiclArrayHeader *header = ticl_array_header(a);
    header->_len = 0;
}

/// Like clear, but also zeroes the items (for types holding pointers, you
/// will have to make sure you're not leaking memory here).
TICL_ARRAY_LINKAGE
void TICL_ARRAY_clear_zeroed(TICL_ARRAY_T *a)
{
    TiclArrayHeader *header = ticl_array_header(a);
    memset(a, 0, header->_len * sizeof(TICL_ARRAY_T));
    header->_len = 0;
}

/// Grows to exactly the given capacity; never shrinks and is a no-op when
/// the capacity already suffices. May realloc and move the buffer.
TICL_ARRAY_LINKAGE
TiclAllocResult TICL_ARRAY_ensure_capacity_exact(
    TICL_ARRAY_T **a, uint64_t capacity, TiclAllocator allocator)
{
    if (*a == nullptr) {
        return (TiclAllocResult){*a, TiclAllocError_Overflow};
    }

    TiclArrayHeader *header = ticl_array_header(*a);
    if (capacity <= header->_cap) {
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
    uint64_t len = header->_len;

    // realloc the whole allocation starting from its base pointer, which
    // lives (layout.offset - sizeof(TiclArrayHeader)) bytes in front of the
    // header
    uint8_t *base =
        (uint8_t *)header - (layout.offset - sizeof(TiclArrayHeader));
    uint64_t old_size = header->_cap * sizeof(TICL_ARRAY_T) + layout.offset;
    TiclAllocResult res = allocator.m->realloc(allocator.self, base, old_size,
        items_size + layout.offset, layout.align);

    if (res.err != TiclAllocError_None) {
        return (TiclAllocResult){*a, res.err};
    }

    *a = (TICL_ARRAY_T *)_ticl_array_set_header_and_array(
        (uint8_t *)res.ptr, layout.offset, len, capacity);
    return (TiclAllocResult){*a, TiclAllocError_None};
}

/// Grows geometrically (doubling) but at least to min_capacity. May
/// realloc and move the buffer, invalidating slices and saved pointers.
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

/// Appends item, growing (doubling) when full. Takes a TICL_ARRAY_T**
/// because growth may realloc and move the buffer.
TICL_ARRAY_LINKAGE
TiclAllocResult TICL_ARRAY_push_back(
    TICL_ARRAY_T **a, TICL_ARRAY_T item, TiclAllocator allocator)
{
    if (*a == nullptr) {
        return (TiclAllocResult){*a, TiclAllocError_Overflow};
    }

    TiclArrayHeader *header = ticl_array_header(*a);
    if (header->_len >= header->_cap) {
        // double the capacity, but start at 1 for empty arrays
        uint64_t new_cap = header->_cap > 0 ? header->_cap * 2 : 1;
        TiclAllocResult res =
            TICL_ARRAY_ensure_capacity_exact(a, new_cap, allocator);
        if (res.err != TiclAllocError_None) {
            return res;
        }
        // since a has been reallocated, the header probably moved as well.
        header = ticl_array_header(*a);
    }

    (*a)[header->_len] = item;
    header->_len += 1;
    return (TiclAllocResult){*a, TiclAllocError_None};
}

/// Removes and returns the last element, zeroing the vacated slot.
/// Popping an empty array is a bug and traps via assert.
TICL_ARRAY_LINKAGE
TICL_ARRAY_T TICL_ARRAY_pop_back(TICL_ARRAY_T *a)
{
    TiclArrayHeader *header = ticl_array_header(a);
    assert(header->_len > 0);
    TICL_ARRAY_T current_item = a[header->_len - 1];

    memset(&a[--header->_len], 0, sizeof(TICL_ARRAY_T));

    return current_item;
}

/// Removes the element at i, keeping the order of the rest, O(n). Returns
/// it and zeroes the vacated tail slot. Out-of-bounds idx traps via assert.
TICL_ARRAY_LINKAGE
TICL_ARRAY_T TICL_ARRAY_remove_stable_at_idx(TICL_ARRAY_T *a, uint64_t idx)
{
    TiclArrayHeader *header = ticl_array_header(a);
    assert(idx < header->_len);
    TICL_ARRAY_T current_item = a[idx];

    memmove(
        &a[idx], &a[idx + 1], (header->_len - idx - 1) * sizeof(TICL_ARRAY_T));
    memset(&a[--header->_len], 0, sizeof(TICL_ARRAY_T));

    return current_item;
}

/// Removes the element at i in O(1) by moving the last element into the
/// gap (does not keep order). Returns it and zeroes the tail slot.
/// Out-of-bounds idx traps via assert.
TICL_ARRAY_LINKAGE
TICL_ARRAY_T TICL_ARRAY_swap_remove_at_idx(TICL_ARRAY_T *a, uint64_t idx)
{
    TiclArrayHeader *header = ticl_array_header(a);
    assert(idx < header->_len);
    TICL_ARRAY_T current_item = a[idx];

    a[idx] = a[header->_len - 1];
    memset(&a[--header->_len], 0, sizeof(TICL_ARRAY_T));

    return current_item;
}

/// Returns a slice over a[offset .. offset+len); len is clamped to the
/// array end, so UINT64_MAX means "to the end". An offset past the end
/// yields an empty slice.
TICL_ARRAY_LINKAGE
TICL_SLICE_NAME TICL_ARRAY_slice_of(
    TICL_ARRAY_T *a, uint64_t offset, uint64_t len)
{
    uint64_t array_len = ticl_array_len(a);
    if (offset >= array_len) {
        return (TICL_SLICE_NAME){
            .data = a != nullptr ? a + array_len : nullptr, .len = 0};
    }
    uint64_t actual_len = array_len - offset;
    if (len < actual_len) {
        actual_len = len;
    }
    return (TICL_SLICE_NAME){.data = a + offset, .len = actual_len};
}

/// Like slice_of, but relative to an existing slice.
TICL_ARRAY_LINKAGE
TICL_SLICE_NAME TICL_ARRAY_slice_sub(
    TICL_SLICE_NAME s, uint64_t offset, uint64_t len)
{
    if (offset >= s.len) {
        return (TICL_SLICE_NAME){
            .data = s.data != nullptr ? s.data + s.len : nullptr, .len = 0};
    }
    uint64_t actual_len = s.len - offset;
    if (len < actual_len) {
        actual_len = len;
    }
    return (TICL_SLICE_NAME){.data = s.data + offset, .len = actual_len};
}

/// The i-th element of a slice. Out-of-bounds idx traps via assert.
TICL_ARRAY_LINKAGE
TICL_ARRAY_T TICL_ARRAY_slice_at(TICL_SLICE_NAME s, uint64_t idx)
{
    assert(idx < s.len);
    return s.data[idx];
}

#endif

#undef TICL_ARRAY_init
#undef TICL_ARRAY_deinit
#undef TICL_ARRAY_clear
#undef TICL_ARRAY_clear_zeroed
#undef TICL_ARRAY_ensure_capacity
#undef TICL_ARRAY_ensure_capacity_exact
#undef TICL_ARRAY_push_back
#undef TICL_ARRAY_pop_back
#undef TICL_ARRAY_remove_stable_at_idx
#undef TICL_ARRAY_swap_remove_at_idx
#undef TICL_ARRAY_slice_of
#undef TICL_ARRAY_slice_sub
#undef TICL_ARRAY_slice_at
#undef TICL_ARRAY_LINKAGE
#undef TICL_ARRAY_PREFIX
#undef TICL_ARRAY_NAME
#undef TICL_SLICE_NAME
#undef TICL_ARRAY_T

#ifdef TICL_ARRAY_DECLS_ONLY
#undef TICL_ARRAY_DECLS_ONLY
#endif

/* REFERENCES:
 * templates in C
 * https://www.davidpriver.com/ctemplates.html
 *
 * dynamic arrays in C
 * https://www.bytesbeneath.com/p/dynamic-arrays-in-c
 */
