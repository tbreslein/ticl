/* ticl/double-linked-list.h
 * Version: v0.1.0
 *
 * Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

/* USAGE:
 * Header template for a double linked list backed by a compact array with a
 * free list (design walkthrough: https://youtu.be/VW_NUH-6kv0?t=1574):
 *
 *   typedef struct {
 *       dlist_<T>_node *_data; // backing array, grows on demand
 *       int64_t _data_head_idx; // chain ends; both unspecified when the
 *       int64_t _data_tail_idx; // list is empty (emptiness is data_len == 0)
 *       uint64_t data_len;      // live nodes; the length query
 *       int64_t _free_head_idx; // free slots, chained via _next/_prev
 *       int64_t _free_tail_idx;
 *       uint64_t _free_len;    // invariant: data_len + _free_len == capacity
 *   } dlist_<T>;
 *
 * Nodes are indices into the backing array, not heap allocations: pushes
 * copy the payload into a slot taken from the free list, and pops and
 * removes return their slot to the free list for reuse. A zero-initialized
 * struct is a valid empty list whose backing array is allocated on the
 * first push; dlist_<T>_init_list preallocates a capacity up front. Node
 * pointers from the getters point into the backing array and are
 * invalidated when it grows.
 *
 * Node payloads should just be POD, same as the single linked list.
 *
 * Template header design was copied from:
 * https://www.davidpriver.com/ctemplates.html
 *
 * Define TICL_DLIST_T before including; the header pastes it into the
 * generated function names:
 *
 *   #define TICL_DLIST_T int
 *   #include "ticl/double-linked-list.h" // generates dlist_int_init_list, ...
 *
 *   dlist_int list = {0}; // zero-init is a valid empty list
 *   dlist_int_push_data_back(&list, 1, allocator);
 *   dlist_int_push_data_front(&list, 0, allocator);
 *   dlist_int_insert_at_idx(&list, 42, 1, allocator);
 *   int first = dlist_int_get_data_at_idx(&list, 0);
 *   dlist_int_set_at_idx(&list, 99, 2);
 *   dlist_int_reverse(&list);
 *   // pops and removes detach the node and return its data; the slot
 *   // returns to the free list for reuse
 *   int popped = dlist_int_pop_front(&list);
 *   // O(1) removal when you already hold the node
 *   int gone =
 *       dlist_int_remove_node(&list, dlist_int_get_node_ptr_back(&list));
 *   // frees the backing array and re-zeroes the list
 *   dlist_int_deinit(&list, allocator);
 *
 * The *_data_* functions copy the data into a slot taken from the free
 * list and report allocation failure through TiclAllocResult. The *_node_*
 * variants link a node value you provide and can still fail when the
 * backing array needs to grow.
 *
 * Semantics: insert_at_idx places the new node at idx, shifting the rest
 * back (idx == data_len appends); idx == 0 pushes front. Pops, remove_at_idx
 * and remove_node return the node's data. remove_node is O(1); everything
 * indexed is O(n), but walks start from the nearer end.
 * Out-of-range indices, removing a node that is not in the list, and
 * popping an empty list are bugs and trap via assert (compiled out under
 * NDEBUG).
 *
 * Convention: struct fields starting with _ are internal bookkeeping;
 * data_len is the length query. Everything else goes through the
 * functions.
 *
 * Optional defines before including:
 *   TICL_DLIST_NAME       list type name, default dlist_<TICL_DLIST_T>; the
 *                         default only works when TICL_DLIST_T is a single
 *                         identifier (for e.g. struct foo, define
 *                         TICL_DLIST_NAME yourself)
 *   TICL_DLIST_NODE_NAME  node type name, default <TICL_DLIST_NAME>_node
 *   TICL_DLIST_PREFIX     function prefix, default <TICL_DLIST_NAME>_
 *   TICL_DLIST_LINKAGE    default static inline
 *   TICL_DLIST_DECLS_ONLY emit declarations only
 *
 * Redefinition rules: each include pastes real functions, so a given
 * TICL_DLIST_NAME may be instantiated only once per translation unit.
 * Different names in one TU are fine. The same name in several TUs is fine
 * with the default static inline linkage; with external linkage, include
 * once normally (definitions) and with TICL_DLIST_DECLS_ONLY everywhere
 * else.
 */

#ifndef DOUBLE_LINKED_LIST_HEADER_H
#define DOUBLE_LINKED_LIST_HEADER_H

#include "allocator.h"
#include <assert.h>

#define TICL_DLIST_IMPL(word) TICL_DLIST_COMB1(TICL_DLIST_PREFIX, word)
#define TICL_DLIST_COMB1(pre, word) TICL_DLIST_COMB2(pre, word)
#define TICL_DLIST_COMB2(pre, word) pre##word

#endif

#ifndef TICL_DLIST_T
#error "TICL_DLIST_T must be defined when including this header."
#endif

// the name of the generated list type. by default, this will just be
// dlist_<TICL_DLIST_T>, so for a list of ints this is dlist_int.
#ifndef TICL_DLIST_NAME
#define TICL_DLIST_NAME                                                        \
    TICL_DLIST_COMB1(TICL_DLIST_COMB1(dlist, _), TICL_DLIST_T)
#endif

// the name of the generated node type, default dlist_<TICL_DLIST_T>_node
#ifndef TICL_DLIST_NODE_NAME
#define TICL_DLIST_NODE_NAME TICL_DLIST_COMB1(TICL_DLIST_NAME, _node)
#endif

// prefix for generated functions
#ifndef TICL_DLIST_PREFIX
#define TICL_DLIST_PREFIX TICL_DLIST_COMB1(TICL_DLIST_NAME, _)
#endif

// customize the linkage of the functions
#ifndef TICL_DLIST_LINKAGE
#define TICL_DLIST_LINKAGE static inline
#endif

#define TICL_DLIST_init_list TICL_DLIST_IMPL(init_list)
#define TICL_DLIST_grow_list TICL_DLIST_IMPL(grow_list)
#define TICL_DLIST_get_node_at_idx TICL_DLIST_IMPL(get_node_at_idx)
#define TICL_DLIST_get_real_idx TICL_DLIST_IMPL(get_real_idx)
#define TICL_DLIST_get_data_at_idx TICL_DLIST_IMPL(get_data_at_idx)
#define TICL_DLIST_get_data_front TICL_DLIST_IMPL(get_data_front)
#define TICL_DLIST_get_data_back TICL_DLIST_IMPL(get_data_back)
#define TICL_DLIST_get_data_ptr_at_idx TICL_DLIST_IMPL(get_data_ptr_at_idx)
#define TICL_DLIST_get_data_ptr_front TICL_DLIST_IMPL(get_data_ptr_front)
#define TICL_DLIST_get_data_ptr_back TICL_DLIST_IMPL(get_data_ptr_back)
#define TICL_DLIST_get_node_ptr_at_idx TICL_DLIST_IMPL(get_node_ptr_at_idx)
#define TICL_DLIST_get_node_ptr_front TICL_DLIST_IMPL(get_node_ptr_front)
#define TICL_DLIST_get_node_ptr_back TICL_DLIST_IMPL(get_node_ptr_back)
#define TICL_DLIST_set_at_idx TICL_DLIST_IMPL(set_at_idx)
#define TICL_DLIST_push_node_front TICL_DLIST_IMPL(push_node_front)
#define TICL_DLIST_push_data_front TICL_DLIST_IMPL(push_data_front)
#define TICL_DLIST_push_node_back TICL_DLIST_IMPL(push_node_back)
#define TICL_DLIST_push_data_back TICL_DLIST_IMPL(push_data_back)
#define TICL_DLIST_pop_front TICL_DLIST_IMPL(pop_front)
#define TICL_DLIST_pop_back TICL_DLIST_IMPL(pop_back)
#define TICL_DLIST_remove_at_idx TICL_DLIST_IMPL(remove_at_idx)
#define TICL_DLIST_remove_node TICL_DLIST_IMPL(remove_node)
#define TICL_DLIST_insert_at_idx TICL_DLIST_IMPL(insert_at_idx)
#define TICL_DLIST_reverse TICL_DLIST_IMPL(reverse)
#define TICL_DLIST_deinit TICL_DLIST_IMPL(deinit)

/// A node in the backing array. _next/_prev are array indices (-1 ends
/// the chain), also used to chain the free list when the slot is unused.
typedef struct TICL_DLIST_NODE_NAME TICL_DLIST_NODE_NAME;
struct TICL_DLIST_NODE_NAME
{
    TICL_DLIST_T data;
    int64_t _next;
    int64_t _prev;
};

/// The list: a compact backing array of nodes plus a free list threaded
/// through the unused slots. Zero-init is a valid empty list; the backing
/// array is allocated on the first push.
typedef struct
{
    TICL_DLIST_NODE_NAME *_data; // backing array, grows on demand

    // NOTE: data_len + _free_len must always == the capacity of the backing
    // array
    int64_t _data_head_idx;
    int64_t _data_tail_idx;
    uint64_t data_len;

    int64_t _free_head_idx;
    int64_t _free_tail_idx;
    uint64_t _free_len;
} TICL_DLIST_NAME;

#ifdef TICL_DLIST_DECLS_ONLY

TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_init_list(
    TICL_DLIST_NAME **x, uint64_t initial_capacity, TiclAllocator allocator);

TICL_DLIST_LINKAGE
uint64_t TICL_DLIST_get_real_idx(TICL_DLIST_NAME *x, uint64_t idx);

TICL_DLIST_LINKAGE
TICL_DLIST_NODE_NAME *TICL_DLIST_get_node_at_idx(
    TICL_DLIST_NAME *x, uint64_t idx);

TICL_DLIST_LINKAGE
TICL_DLIST_T TICL_DLIST_get_data_at_idx(TICL_DLIST_NAME *x, uint64_t idx);

TICL_DLIST_LINKAGE
TICL_DLIST_T TICL_DLIST_get_data_front(TICL_DLIST_NAME *x);

TICL_DLIST_LINKAGE
TICL_DLIST_T TICL_DLIST_get_data_back(TICL_DLIST_NAME *x);

TICL_DLIST_LINKAGE
TICL_DLIST_T *TICL_DLIST_get_data_ptr_at_idx(TICL_DLIST_NAME *x, uint64_t idx);

TICL_DLIST_LINKAGE
TICL_DLIST_T *TICL_DLIST_get_data_ptr_front(TICL_DLIST_NAME *x);

TICL_DLIST_LINKAGE
TICL_DLIST_T *TICL_DLIST_get_data_ptr_back(TICL_DLIST_NAME *x);

TICL_DLIST_LINKAGE
TICL_DLIST_NODE_NAME *TICL_DLIST_get_node_ptr_at_idx(
    TICL_DLIST_NAME *x, uint64_t idx);

TICL_DLIST_LINKAGE
TICL_DLIST_NODE_NAME *TICL_DLIST_get_node_ptr_front(TICL_DLIST_NAME *x);

TICL_DLIST_LINKAGE
TICL_DLIST_NODE_NAME *TICL_DLIST_get_node_ptr_back(TICL_DLIST_NAME *x);

TICL_DLIST_LINKAGE
void TICL_DLIST_set_at_idx(TICL_DLIST_NAME *x, TICL_DLIST_T data, uint64_t idx);

TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_push_node_front(
    TICL_DLIST_NAME *x, TICL_DLIST_NODE_NAME y, TiclAllocator allocator);

TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_push_data_front(
    TICL_DLIST_NAME *x, TICL_DLIST_T data, TiclAllocator allocator);

TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_push_node_back(
    TICL_DLIST_NAME *x, TICL_DLIST_NODE_NAME y, TiclAllocator allocator);

TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_push_data_back(
    TICL_DLIST_NAME *x, TICL_DLIST_T data, TiclAllocator allocator);

TICL_DLIST_LINKAGE
TICL_DLIST_T TICL_DLIST_pop_front(TICL_DLIST_NAME *x);

TICL_DLIST_LINKAGE
TICL_DLIST_T TICL_DLIST_pop_back(TICL_DLIST_NAME *x);

TICL_DLIST_LINKAGE
TICL_DLIST_T TICL_DLIST_remove_at_idx(TICL_DLIST_NAME *x, uint64_t idx);

TICL_DLIST_LINKAGE
TICL_DLIST_T TICL_DLIST_remove_node(
    TICL_DLIST_NAME *x, TICL_DLIST_NODE_NAME *node);

TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_insert_at_idx(TICL_DLIST_NAME *x, TICL_DLIST_T data,
    uint64_t idx, TiclAllocator allocator);

TICL_DLIST_LINKAGE
void TICL_DLIST_reverse(TICL_DLIST_NAME *x);

TICL_DLIST_LINKAGE
void TICL_DLIST_deinit(TICL_DLIST_NAME *x, TiclAllocator allocator);

#else

/// Preallocates the backing array with the given capacity (all of it
/// free-list). Optional: pushes allocate lazily without it.
TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_init_list(
    TICL_DLIST_NAME **x, uint64_t initial_capacity, TiclAllocator allocator)
{
    TiclAllocResult res =
        ticl_alloc_n(allocator, TICL_DLIST_NODE_NAME, initial_capacity);
    if (res.err != TiclAllocError_None) {
        return res;
    }

    (*x)->_data = res.ptr;

    (*x)->_data_head_idx = -1;
    (*x)->_data_tail_idx = -1;
    (*x)->data_len = 0;

    (*x)->_free_head_idx = 0;
    (*x)->_free_tail_idx = initial_capacity - 1;
    (*x)->_free_len = initial_capacity;

    for (int64_t i = 0; i < (*x)->_free_tail_idx; i++) {
        (*x)->_data[i]._prev = i - 1;
        (*x)->_data[i]._next = i + 1;
    }
    (*x)->_data[(*x)->_free_tail_idx]._prev = initial_capacity - 2;
    (*x)->_data[(*x)->_free_tail_idx]._next = -1;

    return res;
}

/// The backing-array index of the logical idx-th node, O(n) but walking
/// from the nearer end. Out-of-range idx traps via assert.
TICL_DLIST_LINKAGE
uint64_t TICL_DLIST_get_real_idx(TICL_DLIST_NAME *x, uint64_t idx)
{
    assert(x);
    assert(idx < x->data_len);

    uint64_t current_idx;
    if (idx < x->data_len / 2) {
        // if idx is in the first half, start the walk from the front
        current_idx = x->_data_head_idx;
        for (uint64_t i = 0; i < idx; i++) {
            current_idx = x->_data[current_idx]._next;
        }
    } else {
        // ...otherwise start from the back
        current_idx = x->_data_tail_idx;
        for (uint64_t i = x->data_len - 1; i > idx; i--) {
            current_idx = x->_data[current_idx]._prev;
        }
    }

    return current_idx;
}

/// The node at the logical idx, O(n). Points into the backing array, so that
/// returned pointer gets invalidated when the array grows. Traps when idx OOB.
TICL_DLIST_LINKAGE
TICL_DLIST_NODE_NAME *TICL_DLIST_get_node_at_idx(
    TICL_DLIST_NAME *x, uint64_t idx)
{
    // this call asserts idx < x->len
    uint64_t real_idx = TICL_DLIST_get_real_idx(x, idx);
    return &x->_data[real_idx];
}

/// The payload at the logical idx, O(n). Traps when idx OOB.
TICL_DLIST_LINKAGE
TICL_DLIST_T TICL_DLIST_get_data_at_idx(TICL_DLIST_NAME *x, uint64_t idx)
{
    // this call asserts idx < x->len
    uint64_t real_idx = TICL_DLIST_get_real_idx(x, idx);
    return x->_data[real_idx].data;
}

/// The payload of the first node, O(1). Empty list traps via assert.
TICL_DLIST_LINKAGE
TICL_DLIST_T TICL_DLIST_get_data_front(TICL_DLIST_NAME *x)
{
    assert(x->data_len > 0);
    return x->_data[x->_data_head_idx].data;
}

/// The payload of the last node, O(1). Empty list traps via assert.
TICL_DLIST_LINKAGE
TICL_DLIST_T TICL_DLIST_get_data_back(TICL_DLIST_NAME *x)
{
    assert(x->data_len > 0);
    return x->_data[x->_data_tail_idx].data;
}

/// Pointer to the payload at the logical idx, O(n). Points into the backing
/// array, so that returned pointer gets invalidated when the array grows. Traps
/// when idx OOB.
TICL_DLIST_LINKAGE
TICL_DLIST_T *TICL_DLIST_get_data_ptr_at_idx(TICL_DLIST_NAME *x, uint64_t idx)
{
    // this call asserts idx < x->len
    uint64_t real_idx = TICL_DLIST_get_real_idx(x, idx);
    return &x->_data[real_idx].data;
}

/// Pointer to the first node's payload, O(1). Points into the backing
/// array, so that returned pointer gets invalidated when the array grows.
/// Empty list traps via assert.
TICL_DLIST_LINKAGE
TICL_DLIST_T *TICL_DLIST_get_data_ptr_front(TICL_DLIST_NAME *x)
{
    assert(x->data_len > 0);
    return &x->_data[x->_data_head_idx].data;
}

/// Pointer to the last node's payload, O(1). Points into the backing
/// array, so that returned pointer gets invalidated when the array grows.
/// Empty list traps via assert.
TICL_DLIST_LINKAGE
TICL_DLIST_T *TICL_DLIST_get_data_ptr_back(TICL_DLIST_NAME *x)
{
    assert(x->data_len > 0);
    return &x->_data[x->_data_tail_idx].data;
}

/// Pointer to the node at the logical idx, O(n). Points into the backing
/// array, so that returned pointer gets invalidated when the array grows. Traps
/// when idx OOB.
TICL_DLIST_LINKAGE
TICL_DLIST_NODE_NAME *TICL_DLIST_get_node_ptr_at_idx(
    TICL_DLIST_NAME *x, uint64_t idx)
{
    // this call asserts idx < x->len
    uint64_t real_idx = TICL_DLIST_get_real_idx(x, idx);
    return &x->_data[real_idx];
}

/// Pointer to the first node, O(1). Points into the backing array:
/// array, so that returned pointer gets invalidated when the array grows.
/// Empty list traps via assert.
TICL_DLIST_LINKAGE
TICL_DLIST_NODE_NAME *TICL_DLIST_get_node_ptr_front(TICL_DLIST_NAME *x)
{
    assert(x->data_len > 0);
    return &x->_data[x->_data_head_idx];
}

/// Pointer to the last node, O(1). Points into the backing array:
/// array, so that returned pointer gets invalidated when the array grows.
/// Empty list traps via assert.
TICL_DLIST_LINKAGE
TICL_DLIST_NODE_NAME *TICL_DLIST_get_node_ptr_back(TICL_DLIST_NAME *x)
{
    assert(x->data_len > 0);
    return &x->_data[x->_data_tail_idx];
}

/// Overwrites the payload at the logical idx, O(n). Traps when idx OOB.
TICL_DLIST_LINKAGE
void TICL_DLIST_set_at_idx(
    TICL_DLIST_NAME *x, TICL_DLIST_T new_data, uint64_t idx)
{
    // this call asserts idx < x->len
    uint64_t real_idx = TICL_DLIST_get_real_idx(x, idx);
    x->_data[real_idx].data = new_data;
}

/// Doubles the backing array, threading the new slots into the free list.
TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_grow_list(
    TICL_DLIST_NAME *x, TiclAllocator allocator)
{
    TiclAllocResult res = {0};

    uint64_t old_cap = x->data_len + x->_free_len;
    uint64_t new_cap;

    // handle x being empty
    if (old_cap != 0) {
        new_cap = old_cap * 2;
    } else {
        // let's leave a bit of head room so the next push doesn't realloc again
        new_cap = 4;
    }

    res = allocator.m->realloc(allocator.self, x->_data,
        ticl_calc_size(sizeof(TICL_DLIST_NODE_NAME), old_cap),
        ticl_calc_size(sizeof(TICL_DLIST_NODE_NAME), new_cap),
        alignof(TICL_DLIST_NODE_NAME));
    if (res.err != TiclAllocError_None) {
        return res;
    }
    x->_data = res.ptr;

    x->_free_head_idx = old_cap;
    x->_data[old_cap]._prev = -1;
    x->_data[old_cap]._next = old_cap + 1;

    for (uint64_t i = old_cap + 1; i < new_cap - 1; i++) {
        x->_data[i]._prev = i - 1;
        x->_data[i]._next = i + 1;
    }

    x->_free_tail_idx = new_cap - 1;
    x->_data[new_cap - 1]._prev = new_cap - 2;
    x->_data[new_cap - 1]._next = -1;
    x->_free_len = new_cap - x->data_len;

    return res;
}

TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST__take_from_free_head(TICL_DLIST_NAME *x,
    TICL_DLIST_NODE_NAME y, int64_t *new_node_idx, TiclAllocator allocator)
{
    TiclAllocResult res = {0};
    if (x->_free_len == 0) {
        res = TICL_DLIST_grow_list(x, allocator);
        if (res.err != TiclAllocError_None) {
            goto cleanup;
        }
    }

    *new_node_idx = x->_free_head_idx;
    int64_t new_free_head = x->_data[*new_node_idx]._next;
    if (new_free_head > -1) {
        x->_data[new_free_head]._prev = -1;
    }

    x->_data[*new_node_idx] = y;
    x->_free_head_idx = new_free_head;

cleanup:
    return res;
}

/// Links a node value at the head, O(1); grows the backing array if the
/// free list is empty.
TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_push_node_front(
    TICL_DLIST_NAME *x, TICL_DLIST_NODE_NAME y, TiclAllocator allocator)
{
    assert(x);

    // emptiness is data_len == 0. a zero-init list stores 0 in the ends,
    // an init_list'd list -1, so those sentinels can't be trusted here
    bool was_empty = x->data_len == 0;
    y._prev = -1;
    y._next = was_empty ? -1 : x->_data_head_idx;

    TiclAllocResult res = {0};
    int64_t new_node_idx;
    res = TICL_DLIST__take_from_free_head(x, y, &new_node_idx, allocator);
    if (res.err != TiclAllocError_None) {
        goto cleanup;
    }

    if (was_empty) {
        x->_data_tail_idx = new_node_idx;
    } else {
        x->_data[y._next]._prev = new_node_idx;
    }

    x->data_len++;
    x->_free_len--;
    x->_data_head_idx = new_node_idx;

cleanup:
    return res;
}

/// Copies data into a free-list slot at the head, O(1) plus a possible
/// grow.
TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_push_data_front(
    TICL_DLIST_NAME *x, TICL_DLIST_T data, TiclAllocator allocator)
{
    TICL_DLIST_NODE_NAME new_node = {.data = data};
    return TICL_DLIST_push_node_front(x, new_node, allocator);
}

/// Links a node value at the tail, O(1); grows the backing array if the
/// free list is empty.
TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_push_node_back(
    TICL_DLIST_NAME *x, TICL_DLIST_NODE_NAME y, TiclAllocator allocator)
{
    assert(x);

    // see push_node_front: emptiness is data_len == 0
    bool was_empty = x->data_len == 0;
    y._prev = was_empty ? -1 : x->_data_tail_idx;
    y._next = -1;

    TiclAllocResult res = {0};
    int64_t new_node_idx;
    res = TICL_DLIST__take_from_free_head(x, y, &new_node_idx, allocator);
    if (res.err != TiclAllocError_None) {
        goto cleanup;
    }

    if (was_empty) {
        x->_data_head_idx = new_node_idx;
    } else {
        x->_data[y._prev]._next = new_node_idx;
    }

    x->data_len++;
    x->_free_len--;
    x->_data_tail_idx = new_node_idx;

cleanup:
    return res;
}

/// Copies data into a free-list slot at the tail, O(1) plus a possible
/// grow.
TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_push_data_back(
    TICL_DLIST_NAME *x, TICL_DLIST_T data, TiclAllocator allocator)
{
    TICL_DLIST_NODE_NAME new_node = {.data = data};
    return TICL_DLIST_push_node_back(x, new_node, allocator);
}

static TICL_DLIST_T remove_at_real_idx(TICL_DLIST_NAME *x, int64_t real_idx)
{
    TICL_DLIST_T res = x->_data[real_idx].data;
    int64_t prev = x->_data[real_idx]._prev;
    int64_t next = x->_data[real_idx]._next;

    if (prev > -1) {
        x->_data[prev]._next = next;
    } else {
        x->_data_head_idx = next;
    }

    if (next > -1) {
        x->_data[next]._prev = prev;
    } else {
        x->_data_tail_idx = prev;
    }

    x->_data[real_idx] =
        (TICL_DLIST_NODE_NAME){._next = x->_free_head_idx, ._prev = -1};

    if (x->_free_head_idx > -1) {
        x->_data[x->_free_head_idx]._prev = real_idx;
    } else {
        x->_free_tail_idx = real_idx;
    }
    x->_free_head_idx = real_idx;

    x->data_len--;
    x->_free_len++;

    return res;
}

/// Removes the head node and returns its data, O(1); the slot returns to
/// the free list. Empty list traps via assert.
TICL_DLIST_LINKAGE
TICL_DLIST_T TICL_DLIST_pop_front(TICL_DLIST_NAME *x)
{
    assert(x);
    assert(x->data_len > 0);
    assert(x->_data_head_idx > -1);
    return remove_at_real_idx(x, x->_data_head_idx);
}

/// Removes the tail node and returns its data, O(1); the slot returns to
/// the free list. Empty list traps via assert.
TICL_DLIST_LINKAGE
TICL_DLIST_T TICL_DLIST_pop_back(TICL_DLIST_NAME *x)
{
    assert(x);
    assert(x->data_len > 0);
    assert(x->_data_tail_idx > -1);
    return remove_at_real_idx(x, x->_data_tail_idx);
}

/// Removes the node at the logical idx and returns its data, O(n).
TICL_DLIST_LINKAGE
TICL_DLIST_T TICL_DLIST_remove_at_idx(TICL_DLIST_NAME *x, uint64_t idx)
{
    assert(x);
    assert(x->data_len > 0);
    return remove_at_real_idx(x, TICL_DLIST_get_real_idx(x, idx));
}

/// Removes a node you already hold a pointer to and returns its data,
/// O(1). The node must be in the list (verified in debug builds).
TICL_DLIST_LINKAGE
TICL_DLIST_T TICL_DLIST_remove_node(
    TICL_DLIST_NAME *x, TICL_DLIST_NODE_NAME *node)
{
    assert(x);
    assert(node);

#ifndef NDEBUG
    // membership can't be verified in O(1), so the release path trusts the
    // caller that the node can be found; debug builds walk the list to check
    bool found = false;
    for (int64_t i = x->_data_head_idx; i != -1; i = x->_data[i]._next) {
        if (&x->_data[i] == node) {
            found = true;
            break;
        }
    }
    assert(found);
#endif

    // NOTE: with node and x->_data both being pointers into the same array,
    // `node - x->_data` gives you the number of elements between them and thus
    // the real index of `node`
    return remove_at_real_idx(x, node - x->_data);
}

/// Inserts data at the logical idx, shifting the rest back
/// (idx == data_len appends; idx == 0 pushes front), O(n) plus a possible
/// grow.
TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_insert_at_idx(TICL_DLIST_NAME *x, TICL_DLIST_T data,
    uint64_t idx, TiclAllocator allocator)
{
    assert(x);

    if (idx == 0) {
        return TICL_DLIST_push_node_front(
            x, (TICL_DLIST_NODE_NAME){.data = data}, allocator);
    }
    if (idx == x->data_len) {
        return TICL_DLIST_push_node_back(
            x, (TICL_DLIST_NODE_NAME){.data = data}, allocator);
    }

    TiclAllocResult res = {0};
    int64_t new_node_idx;
    res = TICL_DLIST__take_from_free_head(
        x, (TICL_DLIST_NODE_NAME){.data = data}, &new_node_idx, allocator);
    if (res.err != TiclAllocError_None) {
        goto cleanup;
    }

    int64_t current_inhabitant = TICL_DLIST_get_real_idx(x, idx);
    int64_t prev = x->_data[current_inhabitant]._prev;

    x->_data[new_node_idx].data = data;
    x->_data[new_node_idx]._prev = prev;
    x->_data[new_node_idx]._next = current_inhabitant;

    x->_data[current_inhabitant]._prev = new_node_idx;
    x->_data[prev]._next = new_node_idx;

    x->data_len++;
    x->_free_len--;

cleanup:
    return res;
}

/// Reverses the list in place, O(n).
TICL_DLIST_LINKAGE
void TICL_DLIST_reverse(TICL_DLIST_NAME *x)
{
    assert(x);

    // an empty list may still carry a zero-init head of 0 with data == NULL
    if (x->data_len == 0) {
        return;
    }

    int64_t current_idx = x->_data_head_idx;
    int64_t next_idx;
    int64_t prev_idx;
    while (current_idx > -1) {
        next_idx = x->_data[current_idx]._next;
        prev_idx = x->_data[current_idx]._prev;

        x->_data[current_idx]._next = prev_idx;
        x->_data[current_idx]._prev = next_idx;

        current_idx = next_idx;
    }

    int64_t new_tail = x->_data_head_idx;
    x->_data_head_idx = x->_data_tail_idx;
    x->_data_tail_idx = new_tail;
}

/// Frees the backing array with the same allocator and resets the list
/// to zero-init.
TICL_DLIST_LINKAGE
void TICL_DLIST_deinit(TICL_DLIST_NAME *x, TiclAllocator allocator)
{
    assert(x);
    ticl_free_n(allocator, x->_data, x->data_len + x->_free_len);
    *x = (TICL_DLIST_NAME){0};
}

#endif

#undef TICL_DLIST_init_list
#undef TICL_DLIST_grow_list
#undef TICL_DLIST_get_real_idx
#undef TICL_DLIST_get_data_at_idx
#undef TICL_DLIST_get_data_front
#undef TICL_DLIST_get_data_back
#undef TICL_DLIST_get_data_ptr_at_idx
#undef TICL_DLIST_get_data_ptr_front
#undef TICL_DLIST_get_data_ptr_back
#undef TICL_DLIST_get_node_at_idx
#undef TICL_DLIST_get_node_ptr_at_idx
#undef TICL_DLIST_get_node_ptr_front
#undef TICL_DLIST_get_node_ptr_back
#undef TICL_DLIST_set_at_idx
#undef TICL_DLIST_push_node_front
#undef TICL_DLIST_push_data_front
#undef TICL_DLIST_push_node_back
#undef TICL_DLIST_push_data_back
#undef TICL_DLIST_pop_front
#undef TICL_DLIST_pop_back
#undef TICL_DLIST_remove_at_idx
#undef TICL_DLIST_remove_node
#undef TICL_DLIST_insert_at_idx
#undef TICL_DLIST_reverse
#undef TICL_DLIST_deinit
#undef TICL_DLIST_LINKAGE
#undef TICL_DLIST_PREFIX
#undef TICL_DLIST_NODE_NAME
#undef TICL_DLIST_NAME
#undef TICL_DLIST_T

#ifdef TICL_DLIST_DECLS_ONLY
#undef TICL_DLIST_DECLS_ONLY
#endif
