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

// dynarray.h undefs its name macros at the bottom, so capture the prefix the
// include will use; push and pop need it to call the generated array functions
#ifdef TICL_ARRAY_NAME
#define TICL_HEAP_ARRAY_PREFIX TICL_HEAP_COMB1(TICL_ARRAY_NAME, _)
#else
#define TICL_HEAP_ARRAY_PREFIX                                                 \
    TICL_HEAP_COMB1(TICL_HEAP_COMB1(TICL_HEAP_COMB1(array, _), TICL_HEAP_T), _)
#endif

#include "dynarray.h"

#define TICL_HEAP_ARRAY_push_back                                              \
    TICL_HEAP_COMB1(TICL_HEAP_ARRAY_PREFIX, push_back)
#define TICL_HEAP_ARRAY_pop_back                                               \
    TICL_HEAP_COMB1(TICL_HEAP_ARRAY_PREFIX, pop_back)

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
void TICL_HEAP_IMPL(_sift_down)(TICL_HEAP_T *x, uint64_t len, uint64_t i)
{
    // instead of doing the swap with a temp var at the end of each loop
    // iteration, we use the "hole optimization" for sifting. we start by
    // saving the value we want to sift, and we now treat that slot as a hole.
    // now, when we decide we cannot break out of the loop yet, we just copy
    // the child we want to move up into the hole, and then treat that child
    // slot as a new "hole". once we're done iterating, `i` holds the position
    // of the latest hole, which is where the element we originally wanted to
    // sift down needs to end up, so we move that value we saved into the hole
    // and we're done. this saves us copying values around at the end of each
    // iteration such that we only do the one `x[i] = x[child]` assignment
    // instead of the three you would need with a regular swap using a temp var.
    TICL_HEAP_T hole = x[i];
    while (true) {
        uint64_t left = 2 * i + 1;
        if (left >= len) {
            // no children left
            break;
        }

        // pick the smaller child to swap with
        uint64_t child = left;
        uint64_t right = left + 1;
        if (right < len && TICL_HEAP_CMP(x[right], x[left]) < 0) {
            child = right;
        }

        // compare against the saved hole, not x[i]: after the first move the
        // slot at i is stale garbage, the sifting element lives in `hole`
        if (TICL_HEAP_CMP(x[child], hole) >= 0) {
            // parent already <= both children, so heap invariant is fulfilled
            break;
        }

        x[i] = x[child];
        i = child; // keep sinking from where the child was
    }
    x[i] = hole;
}

TICL_HEAP_LINKAGE
void TICL_HEAP_IMPL(_sift_up)(TICL_HEAP_T *x, uint64_t i)
{
    // this uses the same optimization for skipping element swapping that
    // _sift_down also uses, with the only difference being that the hole now
    // travels up the heap.
    TICL_HEAP_T hole = x[i];
    while (i > 0) {
        uint64_t parent = (i - 1) / 2;
        // compare against the saved hole, not x[i] (stale after the first move)
        if (TICL_HEAP_CMP(hole, x[parent]) >= 0) {
            // parent already <= node, so heap invariant fulfilled
            break;
        }

        x[i] = x[parent];
        i = parent;
    }
    x[i] = hole;
}

/// Appends data and sifts it up, restoring the heap invariant. Takes a
/// TICL_HEAP_T** because the underlying dynarray may realloc and move.
TICL_HEAP_LINKAGE
TiclAllocResult TICL_HEAP_push(
    TICL_HEAP_T **x, TICL_HEAP_T data, TiclAllocator allocator)
{
    assert(x && *x);

    TiclAllocResult res = TICL_HEAP_ARRAY_push_back(x, data, allocator);
    if (res.err != TiclAllocError_None) {
        return res;
    }

    TICL_HEAP_IMPL(_sift_up)(*x, ticl_array_len(*x) - 1);
    return res;
}

/// Removes and returns the root (the element cmp ranks lowest), sifting
/// the new root down. Popping an empty heap traps via assert.
TICL_HEAP_LINKAGE
TICL_HEAP_T TICL_HEAP_pop(TICL_HEAP_T *x)
{
    assert(x);
    uint64_t len = ticl_array_len(x);
    assert(len > 0);

    // swap root and tail, pop what was previously the root, then sift the new
    // root down. sift_down must see the shrunk len, which is the old tail idx.
    uint64_t tail = len - 1;
    TICL_HEAP_T tmp = x[0];
    x[0] = x[tail];
    x[tail] = tmp;

    TICL_HEAP_T root = TICL_HEAP_ARRAY_pop_back(x);
    TICL_HEAP_IMPL(_sift_down)(x, tail, 0);
    return root;
}

/// Returns a pointer to the root without removing it, or nullptr when the
/// heap is empty. Invalidated by push/pop.
TICL_HEAP_LINKAGE
TICL_HEAP_T *TICL_HEAP_peek(TICL_HEAP_T *x)
{
    assert(x);
    return ticl_array_len(x) > 0 ? &x[0] : nullptr;
}

/// Turns any dynarray of the same T into a heap in O(n). Unordered fills
/// via push_back are fine as input.
TICL_HEAP_LINKAGE
void TICL_HEAP_heapify(TICL_HEAP_T *x)
{
    assert(x);
    uint64_t len = ticl_array_len(x);
    if (len < 2) {
        return;
    }

    for (uint64_t i = len / 2; i-- > 0;) {
        TICL_HEAP_IMPL(_sift_down)(x, len, i);
    }
}

#endif

#undef TICL_HEAP_ARRAY_push_back
#undef TICL_HEAP_ARRAY_pop_back
#undef TICL_HEAP_ARRAY_PREFIX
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
