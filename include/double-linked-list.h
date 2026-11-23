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
 *       dlist_<T>_node *data; // backing array, grows on demand
 *       int64_t data_head_idx; // -1 when the list is empty
 *       int64_t data_tail_idx; // -1 when the list is empty
 *       uint64_t data_len;     // live nodes
 *       int64_t free_head_idx; // free slots, chained via next/prev
 *       int64_t free_tail_idx;
 *       uint64_t free_len;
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
 *   #include "ticl/double-linked-list.h" // generates dlist_int_init_node, ...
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

// TODO: init_list and grow_list are missing from this name mapping, and the
// #undef list at the bottom has stale get_ptr_* entries, so both exist only
// under their literal TICL_DLIST_* names instead of dlist_<T>_* ones
#define TICL_DLIST_init_node TICL_DLIST_IMPL(init_node)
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

typedef struct TICL_DLIST_NODE_NAME TICL_DLIST_NODE_NAME;
struct TICL_DLIST_NODE_NAME
{
    TICL_DLIST_T data;
    int64_t next;
    int64_t prev;
};

typedef struct
{
    TICL_DLIST_NODE_NAME *data;

    // TODO: no capacity is tracked: grow_list uses data_len as the capacity
    // and then overwrites it. add a data_cap field so the invariant
    // data_len + free_len == data_cap holds. also pick one link discipline
    // for the free list: init_list chains it via next, the removes prepend
    // via prev
    int64_t data_head_idx;
    int64_t data_tail_idx;
    uint64_t data_len;

    int64_t free_head_idx;
    int64_t free_tail_idx;
    uint64_t free_len;
} TICL_DLIST_NAME;

#ifdef TICL_DLIST_DECLS_ONLY

TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_init_list(
    TICL_DLIST_NAME **x, TiclAllocator allocator);

TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_init_node(
    TICL_DLIST_NODE_NAME **x, TICL_DLIST_T data, TiclAllocator allocator);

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
    TICL_DLIST_NAME *x, TICL_DLIST_NODE_NAME y, TiclAllTiclAllocator allocator);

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

// TODO: missing return res (callers get garbage), the DECLS_ONLY declaration
// above has 2 parameters but this takes 3, **x never allocates the struct,
// and initial_capacity == 0 makes the tail setup write data[-1]
TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_init_list(
    TICL_DLIST_NAME **x, uint64_t initial_capacity, TiclAllocator allocator)
{
    TiclAllocResult res =
        ticl_alloc_n(allocator, TICL_DLIST_NODE_NAME, initial_capacity);
    if (res.err != TiclAllocError_None) {
        return res;
    }

    (*x)->data = res.ptr;

    (*x)->data_head_idx = -1;
    (*x)->data_tail_idx = -1;
    (*x)->data_len = 0;

    (*x)->free_head_idx = 0;
    (*x)->free_tail_idx = initial_capacity - 1;
    (*x)->free_len = initial_capacity;

    for (int64_t i = 0; i < (*x)->free_tail_idx; i++) {
        (*x)->data[i].prev = i - 1;
        (*x)->data[i].next = i + 1;
    }
    (*x)->data[(*x)->free_tail_idx].prev = initial_capacity - 2;
    (*x)->data[(*x)->free_tail_idx].next = -1;
}

// TODO: nodes live in the backing array and push_node_* copies by value,
// so a heap-allocating init_node has no caller anymore; drop it or repurpose
// it for standalone nodes
TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_init_node(
    TICL_DLIST_NODE_NAME **x, TICL_DLIST_T data, TiclAllocator allocator)
{
    TiclAllocResult res = ticl_alloc(allocator, TICL_DLIST_NODE_NAME);
    if (res.err != TiclAllocError_None) {
        return res;
    }

    *x = res.ptr;
    (*x)->data = data;
    (*x)->next = -1;
    (*x)->prev = -1;
    return res;
}

TICL_DLIST_LINKAGE
uint64_t TICL_DLIST_get_real_idx(TICL_DLIST_NAME *x, uint64_t idx)
{
    assert(x);
    assert(idx < x->data_len);

    uint64_t current_idx;
    if (idx < x->data_len / 2) {
        // if idx is in the first half, start the walk from the front
        current_idx = x->data_head_idx;
        for (uint64_t i = 0; i < idx; i++) {
            current_idx = x->data[current_idx].next;
        }
    } else {
        // ...otherwise start from the back
        current_idx = x->data_tail_idx;
        for (uint64_t i = x->data_len - 1; i > idx; i--) {
            current_idx = x->data[current_idx].prev;
        }
    }

    return current_idx;
}

TICL_DLIST_LINKAGE
TICL_DLIST_NODE_NAME *TICL_DLIST_get_node_at_idx(
    TICL_DLIST_NAME *x, uint64_t idx)
{
    // this call asserts idx < x->len
    uint64_t real_idx = TICL_DLIST_get_real_idx(x, idx);
    return &x->data[real_idx];
}

TICL_DLIST_LINKAGE
TICL_DLIST_T TICL_DLIST_get_data_at_idx(TICL_DLIST_NAME *x, uint64_t idx)
{
    // this call asserts idx < x->len
    uint64_t real_idx = TICL_DLIST_get_real_idx(x, idx);
    return x->data[real_idx].data;
}

TICL_DLIST_LINKAGE
TICL_DLIST_T TICL_DLIST_get_data_front(TICL_DLIST_NAME *x)
{
    assert(x->data_len > 0);
    return x->data[x->data_head_idx].data;
}

TICL_DLIST_LINKAGE
TICL_DLIST_T TICL_DLIST_get_data_back(TICL_DLIST_NAME *x)
{
    assert(x->data_len > 0);
    return x->data[x->data_tail_idx].data;
}

TICL_DLIST_LINKAGE
TICL_DLIST_T *TICL_DLIST_get_data_ptr_at_idx(TICL_DLIST_NAME *x, uint64_t idx)
{
    // this call asserts idx < x->len
    uint64_t real_idx = TICL_DLIST_get_real_idx(x, idx);
    return &x->data[real_idx].data;
}

TICL_DLIST_LINKAGE
TICL_DLIST_T *TICL_DLIST_get_data_ptr_front(TICL_DLIST_NAME *x)
{
    assert(x->data_len > 0);
    return &x->data[x->data_head_idx].data;
}

TICL_DLIST_LINKAGE
TICL_DLIST_T *TICL_DLIST_get_data_ptr_back(TICL_DLIST_NAME *x)
{
    assert(x->data_len > 0);
    return &x->data[x->data_tail_idx].data;
}

TICL_DLIST_LINKAGE
TICL_DLIST_NODE_NAME *TICL_DLIST_get_node_ptr_at_idx(
    TICL_DLIST_NAME *x, uint64_t idx)
{
    // this call asserts idx < x->len
    uint64_t real_idx = TICL_DLIST_get_real_idx(x, idx);
    return &x->data[real_idx];
}

TICL_DLIST_LINKAGE
TICL_DLIST_NODE_NAME *TICL_DLIST_get_node_ptr_front(TICL_DLIST_NAME *x)
{
    assert(x->data_len > 0);
    return &x->data[x->data_head_idx];
}

TICL_DLIST_LINKAGE
TICL_DLIST_NODE_NAME *TICL_DLIST_get_node_ptr_back(TICL_DLIST_NAME *x)
{
    assert(x->data_len > 0);
    return &x->data[x->data_tail_idx];
}

TICL_DLIST_LINKAGE
void TICL_DLIST_set_at_idx(
    TICL_DLIST_NAME *x, TICL_DLIST_T new_data, uint64_t idx)
{
    // this call asserts idx < x->len
    uint64_t real_idx = TICL_DLIST_get_real_idx(x, idx);
    x->data[real_idx].data = new_data;
}

// TODO: grow accounting is broken: old_len is the live count, not the
// capacity; free_len is set to old_len; and data_len is overwritten with
// the new capacity, corrupting every later count. should be: new_cap =
// data_cap ? data_cap * 2 : initial; chain the new segment onto the free
// list; free_len += new_cap - data_cap
TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_grow_list(
    TICL_DLIST_NAME *x, TiclAllocator allocator)
{
    TiclAllocResult res = {0};

    uint64_t old_len = x->data_len;
    uint64_t new_len;

    // handle x being empty
    if (old_len != 0) {
        new_len = old_len * 2;
    } else {
        new_len = 1;
    }

    res = allocator.m->realloc(allocator.self, x->data, old_len, new_len,
        alignof(TICL_DLIST_NODE_NAME));
    if (res.err != TiclAllocError_None) {
        return res;
    }
    x->data = res.ptr;

    x->free_head_idx = old_len;
    x->data[old_len].prev = -1;
    x->data[old_len].next = old_len + 1;

    for (uint64_t i = old_len + 1; i < new_len - 1; i++) {
        x->data[i].prev = i - 1;
        x->data[i].next = i + 1;
    }

    x->free_tail_idx = new_len - 1;
    x->data[new_len - 1].prev = new_len - 2;
    x->data[new_len - 1].next = -1;
    x->free_len = old_len;
    x->data_len = new_len;

    return res;
}

TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_push_node_front(
    TICL_DLIST_NAME *x, TICL_DLIST_NODE_NAME y, TiclAllocator allocator)
{
    assert(x);

    // TODO: the grow + take-slot-from-free-head prologue is duplicated in
    // push_node_back and insert_at_idx; factor it into a take_slot helper
    // if the free list is empty, we need to grow, otherwise, we just replace
    // the first node in the free list
    TiclAllocResult res = {0};
    if (x->free_len == 0) {
        res = TICL_DLIST_grow_list(x, allocator);
        if (res.err != TiclAllocError_None) {
            goto cleanup;
        }
    }

    int64_t node_idx = x->free_head_idx;
    int64_t new_free_head = x->data[node_idx].next;
    x->data[new_free_head].prev = -1;

    y.prev = -1;
    y.next = x->data_head_idx;
    // TODO: on an empty list y.next is -1, so this writes data[-1]; and
    // data_head_idx is only updated below when the list was empty, so front
    // pushes never move the head
    x->data[y.next].prev = node_idx;

    x->data[node_idx] = y;
    x->free_head_idx = new_free_head;

    x->data_len++;
    x->free_len--;

    if (x->data_len == 1) {
        x->data_head_idx = node_idx;
    }

cleanup:
    return res;
}

TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_push_data_front(
    TICL_DLIST_NAME *x, TICL_DLIST_T data, TiclAllocator allocator)
{
    TICL_DLIST_NODE_NAME new_node = {.data = data};
    return TICL_DLIST_push_node_front(x, new_node, allocator);
}

TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_push_node_back(
    TICL_DLIST_NAME *x, TICL_DLIST_NODE_NAME y, TiclAllocator allocator)
{
    assert(x);

    // if the free list is empty, we need to grow, otherwise, we just
    // replace the first node in the free list
    TiclAllocResult res = {0};
    if (x->free_len == 0) {
        res = TICL_DLIST_grow_list(x, allocator);
        if (res.err != TiclAllocError_None) {
            goto cleanup;
        }
    }

    // NOTE: both push_back and push_front methods always push to the front of
    // the free list
    int64_t node_idx = x->free_head_idx;
    int64_t new_free_head = x->data[node_idx].next;
    x->data[new_free_head].prev = -1;

    y.prev = x->data_tail_idx;
    y.next = -1;
    // TODO: same two bugs as push_node_front: data[-1] write on an empty
    // list, and data_tail_idx only updates when the list was empty
    x->data[y.prev].next = node_idx;

    x->data[node_idx] = y;
    x->free_head_idx = new_free_head;

    x->data_len++;
    x->free_len--;

    if (x->data_len == 1) {
        x->data_tail_idx = node_idx;
    }

cleanup:
    return res;
}

TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_push_data_back(
    TICL_DLIST_NAME *x, TICL_DLIST_T data, TiclAllocator allocator)
{
    TICL_DLIST_NODE_NAME new_node = {.data = data};
    return TICL_DLIST_push_node_back(x, new_node, allocator);
}

TICL_DLIST_LINKAGE
TICL_DLIST_T TICL_DLIST_pop_front(TICL_DLIST_NAME *x)
{
    assert(x);
    assert(x->data_len > 0);
    assert(x->data_head_idx > -1);

    int64_t old_data_head_idx = x->data_head_idx;
    TICL_DLIST_T res = x->data[old_data_head_idx].data;

    int64_t new_data_head_idx = x->data[old_data_head_idx].next;
    x->data[new_data_head_idx].prev = -1;

    // TODO: freeing a slot is broken in all four detach functions
    // (pop_front, pop_back, remove_at_idx, remove_node): data[freed].next
    // is never set to the old free head, so freed slots keep stale data
    // chain links and vanish from the free chain; an empty free list
    // (free_head_idx == -1) causes data[-1] writes; popping the last
    // element writes data[-1] for the new head. fold the four into one
    // release_slot helper
    int64_t old_free_head_idx = x->free_head_idx;
    int64_t new_free_head_idx = x->data_head_idx;
    x->data[old_free_head_idx].prev = new_free_head_idx;

    x->free_head_idx = x->data_head_idx;
    x->data_head_idx = new_data_head_idx;

    x->data[old_data_head_idx].data = (TICL_DLIST_T){0};
    x->data_len--;
    x->free_len++;

    return res;
}

TICL_DLIST_LINKAGE
TICL_DLIST_T TICL_DLIST_pop_back(TICL_DLIST_NAME *x)
{

    assert(x);
    assert(x->data_len > 0);
    assert(x->data_tail_idx > -1);

    // TODO: copy-paste corruption: the new tail is taken from .next instead
    // of .prev, .next is cleared instead of .prev, and data_head_idx is
    // returned to the free list instead of the old tail
    int64_t old_data_tail_idx = x->data_tail_idx;
    TICL_DLIST_T res = x->data[old_data_tail_idx].data;

    int64_t new_data_tail_idx = x->data[old_data_tail_idx].next;
    x->data[new_data_tail_idx].next = -1;

    int64_t old_free_head_idx = x->free_head_idx;
    int64_t new_free_head_idx = x->data_head_idx;
    x->data[old_free_head_idx].prev = new_free_head_idx;

    x->free_head_idx = x->data_head_idx;
    x->data_head_idx = new_data_tail_idx;

    x->data[old_data_tail_idx].data = (TICL_DLIST_T){0};
    x->data_len--;
    x->free_len++;

    return res;
}

TICL_DLIST_LINKAGE
TICL_DLIST_T TICL_DLIST_remove_at_idx(TICL_DLIST_NAME *x, uint64_t idx)
{
    if (idx == 0) {
        return TICL_DLIST_pop_front(x);
    }
    if (idx == x->data_len - 1) {
        return TICL_DLIST_pop_back(x);
    }

    // TODO: same release_slot bugs as pop_front
    int64_t new_free_head_idx = TICL_DLIST_get_real_idx(x, idx);
    TICL_DLIST_T res = x->data[new_free_head_idx].data;
    int64_t prev = x->data[new_free_head_idx].prev;
    int64_t next = x->data[new_free_head_idx].next;

    x->data[prev].next = next;
    x->data[next].prev = prev;

    int64_t old_free_head_idx = x->free_head_idx;
    x->data[old_free_head_idx].prev = new_free_head_idx;
    x->data[new_free_head_idx].next = old_free_head_idx;

    x->data[new_free_head_idx].data = (TICL_DLIST_T){0};
    x->data_len--;
    x->free_len++;

    return res;
}

TICL_DLIST_LINKAGE
TICL_DLIST_T TICL_DLIST_remove_node(
    TICL_DLIST_NAME *x, TICL_DLIST_NODE_NAME *node)
{
    assert(x);
    assert(node);

    // TODO: the four-branch idx discovery below reduces to
    // (node - x->data), and the debug membership walk compares
    // (data,next,prev) by value, which cannot tell duplicate values apart;
    // compare &x->data[i] == node instead
#ifndef NDEBUG
    // membership can't be verified in O(1), so the release path trusts the
    // caller that the node can be found; debug builds walk the list to check
    bool found = false;
    for (int64_t i = x->data_head_idx; i != -1; i = x->data[i].next) {
        if (x->data[i].data == node->data && x->data[i].next == node->next &&
            x->data[i].prev == node->prev) {
            found = true;
            break;
        }
    }
    assert(found);
#endif

    int64_t new_free_head_idx;
    if (node->next == node->prev && node->next == -1) {
        // this is the only node in the list
        new_free_head_idx = x->data_head_idx;
    } else if (node->prev == -1) {
        // this is the head of the list
        new_free_head_idx = x->data_head_idx;
    } else if (node->next == -1) {
        // this is the tail of the list
        new_free_head_idx = x->data_tail_idx;
    } else {
        // this is some inner node, so we just ask its neighbour for the idx
        new_free_head_idx = x->data[node->prev].next;
    }

    // TODO: this is basically the same code as in the other remove function.
    // they only differ in how new_free_head_idx is obtained.

    TICL_DLIST_T res = x->data[new_free_head_idx].data;
    int64_t prev = x->data[new_free_head_idx].prev;
    int64_t next = x->data[new_free_head_idx].next;

    x->data[prev].next = next;
    x->data[next].prev = prev;

    int64_t old_free_head_idx = x->free_head_idx;
    x->data[old_free_head_idx].prev = new_free_head_idx;
    x->data[new_free_head_idx].next = old_free_head_idx;

    x->data[new_free_head_idx].data = (TICL_DLIST_T){0};
    x->data_len--;
    x->free_len++;

    return res;
}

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
    if (x->free_len == 0) {
        res = TICL_DLIST_grow_list(x, allocator);
        if (res.err != TiclAllocError_None) {
            goto cleanup;
        }
    }

    // TODO: splice is wrong: the new node takes the inhabitant's prev and
    // next instead of linking in before it, and the prev node's next is
    // never updated, so the chain breaks and the inhabitant is orphaned
    int64_t current_inhabitant = TICL_DLIST_get_real_idx(x, idx);
    int64_t prev = x->data[current_inhabitant].prev;
    int64_t next = x->data[current_inhabitant].next;

    int64_t new_node_idx = x->free_head_idx;
    int64_t new_free_head_idx = x->data[x->free_head_idx].next;
    x->data[new_free_head_idx].prev = -1;

    x->data[new_node_idx].data = data;
    x->data[new_node_idx].prev = prev;
    x->data[new_node_idx].next = next;

    x->data[current_inhabitant].prev = new_node_idx;

    x->data_len++;
    x->free_len--;

cleanup:
    return res;
}

TICL_DLIST_LINKAGE
void TICL_DLIST_reverse(TICL_DLIST_NAME *x)
{
    assert(x);

    int64_t current_idx = x->data_head_idx;
    int64_t next_idx;
    int64_t prev_idx;
    while (current_idx > -1) {
        next_idx = x->data[current_idx].next;
        prev_idx = x->data[current_idx].prev;

        x->data[current_idx].next = prev_idx;
        x->data[current_idx].prev = next_idx;

        current_idx = next_idx;
    }

    int64_t new_tail = x->data_head_idx;
    x->data_head_idx = x->data_tail_idx;
    x->data_tail_idx = new_tail;
}

// TODO: frees x (the list struct) instead of x->data (the backing array),
// leaking the array (and invalid-freeing stack lists), and x = nullptr is
// dead code on a by-value parameter
TICL_DLIST_LINKAGE
void TICL_DLIST_deinit(TICL_DLIST_NAME *x, TiclAllocator allocator)
{
    assert(x);
    ticl_free(allocator, x);
    *x = (TICL_DLIST_NAME){0};
    x = nullptr;
}

#endif

#undef TICL_DLIST_init_list
#undef TICL_DLIST_init_node
#undef TICL_DLIST_get_real_idx
#undef TICL_DLIST_get_node_at_idx
#undef TICL_DLIST_get_data_at_idx
#undef TICL_DLIST_get_data_front
#undef TICL_DLIST_get_data_back
#undef TICL_DLIST_get_ptr_at_idx
#undef TICL_DLIST_get_ptr_front
#undef TICL_DLIST_get_ptr_back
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
