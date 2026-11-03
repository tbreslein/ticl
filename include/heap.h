/* ticl/heap.h
 * Version: v0.1.0
 *
 * Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

/* USAGE:
 * Header template for a binary min-heap. The heap is a plain dynamic array (see
 * ticl/dynarray.h): a plain TICL_HEAP_T* with len and capacity in the
 * array's header, where the caller promises the heap invariant holds. All
 * dynarray functions (init, len, slices, deinit, ...) work on it directly.
 *
 * Template header design was copied from:
 * https://www.davidpriver.com/ctemplates.html
 *
 * Define TICL_HEAP_T and TICL_HEAP_CMP before including. TICL_HEAP_CMP names
 * a qsort-style comparison function you provide; it is pasted into the sift
 * loops at compile time, so the compiler can inline it:
 *
 *   static int cmp_int(int a, int b) { return (a > b) - (a < b); }
 *   #define TICL_HEAP_T int
 *   #define TICL_HEAP_CMP cmp_int
 *   #include "ticl/heap.h" // generates heap_int_push, ... and array_int_*
 *
 *   int *heap = nullptr; // nullptr is a valid empty heap
 *   array_int_init(&heap, 0, 8, allocator); // dynarray init, as usual
 *   heap_int_push(&heap, 42, allocator);
 *   int min = heap_int_peek(heap); // the smallest element per your cmp
 *   min = heap_int_pop(heap);      // removes and returns it
 *   uint64_t n = ticl_array_len(heap);
 *   array_int_deinit(&heap, allocator);
 *
 * heapify turns any dynarray of the same T into a heap in O(n):
 *
 *   array_int_push_back(&heap, 7, allocator); // unordered fills are fine
 *   heap_int_heapify(heap);
 *
 * Min-heap by convention: the element cmp ranks lowest sits at the root.
 * For a max-heap, flip the sign of your cmp.
 *
 * push takes a TICL_HEAP_T** because it may realloc and move the buffer;
 * pop, peek and heapify take the plain pointer. pop returns the root
 * element and zeroes the vacated tail slot, like dynarray's pop_back.
 * Peeking or popping an empty heap is a bug and traps via assert (compiled
 * out under NDEBUG).
 *
 * Including this header instantiates dynarray.h with TICL_ARRAY_T set to
 * TICL_HEAP_T, so do NOT also include dynarray.h for the same type in the
 * same translation unit; other types are fine.
 *
 * Optional defines before including:
 *   TICL_HEAP_NAME       base name, default heap_<TICL_HEAP_T>; the default
 *                        only works when TICL_HEAP_T is a single identifier
 *                        (for e.g. struct foo, define TICL_HEAP_NAME
 *                        yourself). Only used as the function prefix; the
 *                        heap's data type is plain TICL_HEAP_T*.
 *   TICL_HEAP_PREFIX     function prefix, default <TICL_HEAP_NAME>_
 *   TICL_HEAP_LINKAGE    default static inline
 *   TICL_HEAP_DECLS_ONLY emit declarations only
 *
 * Redefinition rules: each include pastes real functions, so a given
 * TICL_HEAP_NAME may be instantiated only once per translation unit.
 * Different names in one TU are fine. The same name in several TUs is fine
 * with the default static inline linkage; with external linkage, include
 * once normally (definitions) and with TICL_HEAP_DECLS_ONLY everywhere
 * else.
 */

#ifndef HEAP_HEADER_H
#define HEAP_HEADER_H

#define TICL_HEAP_IMPL(word) TICL_HEAP_COMB1(TICL_HEAP_PREFIX, word)
#define TICL_HEAP_COMB1(pre, word) TICL_HEAP_COMB2(pre, word)
#define TICL_HEAP_COMB2(pre, word) pre##word

#endif

#ifndef TICL_HEAP_T
#error "TICL_HEAP_T must be defined when including this header."
#endif

#ifndef TICL_HEAP_CMP
#error "TICL_HEAP_CMP must be defined when including this header."
#endif

// the heap is a dynarray of the same type; instantiate it
#define TICL_ARRAY_T TICL_HEAP_T
#include "dynarray.h"

// base name, only used for the function prefix. by default heap_<T>, so for
// a heap of ints the functions are heap_int_push etc.
#ifndef TICL_HEAP_NAME
#define TICL_HEAP_NAME TICL_HEAP_COMB1(TICL_HEAP_COMB1(heap, _), TICL_HEAP_T)
#endif

// prefix for generated functions
#ifndef TICL_HEAP_PREFIX
#define TICL_HEAP_PREFIX TICL_HEAP_COMB1(TICL_HEAP_NAME, _)
#endif

// customize the linkage of the functions
#ifndef TICL_HEAP_LINKAGE
#define TICL_HEAP_LINKAGE static inline
#endif

#define TICL_HEAP_push TICL_HEAP_IMPL(push)
#define TICL_HEAP_pop TICL_HEAP_IMPL(pop)
#define TICL_HEAP_peek TICL_HEAP_IMPL(peek)
#define TICL_HEAP_heapify TICL_HEAP_IMPL(heapify)

#ifdef TICL_HEAP_DECLS_ONLY

TICL_HEAP_LINKAGE
TiclAllocResult TICL_HEAP_push(
    TICL_HEAP_T **x, TICL_HEAP_T data, TiclAllocator allocator);

TICL_HEAP_LINKAGE
TICL_HEAP_T TICL_HEAP_pop(TICL_HEAP_T *x);

TICL_HEAP_LINKAGE
TICL_HEAP_T *TICL_HEAP_peek(TICL_HEAP_T *x);

TICL_HEAP_LINKAGE
void TICL_HEAP_heapify(TICL_HEAP_T *x);

#else

TICL_HEAP_LINKAGE
TiclAllocResult TICL_HEAP_push(
    TICL_HEAP_T **x, TICL_HEAP_T data, TiclAllocator allocator)
{
    // TODO
}

TICL_HEAP_LINKAGE
TICL_HEAP_T TICL_HEAP_pop(TICL_HEAP_T *x)
{
    // TODO
}

TICL_HEAP_LINKAGE
TICL_HEAP_T *TICL_HEAP_peek(TICL_HEAP_T *x)
{
    return ticl_array_len(x) > 0 ? &x[0] : nullptr;
}

TICL_HEAP_LINKAGE
void TICL_HEAP_heapify(TICL_HEAP_T *x)
{
    // TODO
}

#endif

#undef TICL_HEAP_push
#undef TICL_HEAP_pop
#undef TICL_HEAP_peek
#undef TICL_HEAP_heapify
#undef TICL_HEAP_LINKAGE
#undef TICL_HEAP_PREFIX
#undef TICL_HEAP_NAME
#undef TICL_HEAP_CMP
#undef TICL_HEAP_T

#ifdef TICL_HEAP_DECLS_ONLY
#undef TICL_HEAP_DECLS_ONLY
#endif
