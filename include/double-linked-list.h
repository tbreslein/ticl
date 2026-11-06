/* ticl/double-linked-list.h
 * Version: v0.1.0
 *
 * Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

// TODO:
// implement the array based linked list with the free list that is explained
// here: https://youtu.be/VW_NUH-6kv0?si=Ypa5N5A3PDBX2QAG&t=1574

/* USAGE:
 * Header template for a double linked list. Unlike the single linked list,
 * this one has an owning struct that tracks head, tail and length:
 *
 *   typedef struct {
 *       dlist_<T>_node *head; // head->prev is always nullptr
 *       dlist_<T>_node *tail; // tail->next is always nullptr
 *       uint64_t len;
 *   } dlist_<T>;
 *
 * A zero-initialized struct is a valid empty list. Nodes are allocated
 * through any allocator using the TiclAllocator interface.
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
 *   dlist_int_insert_data_at_idx(&list, 42, 1, allocator);
 *   int first = dlist_int_get_data_at_idx(&list, 0);
 *   dlist_int_set_at_idx(&list, 99, 2);
 *   dlist_int_reverse(&list);
 *   // pops and removes detach the node and return it; freeing is your job
 *   dlist_int_node *popped = dlist_int_pop_front(&list);
 *   ticl_free(allocator, popped);
 *   // O(1) removal when you already hold the node
 *   dlist_int_node *gone = dlist_int_remove_node(&list, list.tail);
 *   ticl_free(allocator, gone);
 *   // frees every node and re-zeroes the list
 *   dlist_int_deinit(&list, allocator);
 *
 * The *_data_* functions allocate a node for you and report allocation
 * failure through TiclAllocResult. The *_node_* variants link a node you
 * allocated yourself (via init_node) and cannot fail.
 *
 * Semantics: insert_*_at_idx places the new node at idx, shifting the rest
 * back (idx == len appends); idx == 0 pushes front. Pops, remove_at_idx and
 * remove_node return the detached node with next/prev nulled. remove_node
 * is O(1); everything indexed is O(n), but walks start from the nearer end.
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

#define TICL_DLIST_init_node TICL_DLIST_IMPL(init_node)
#define TICL_DLIST_get_node_at_idx TICL_DLIST_IMPL(get_node_at_idx)
#define TICL_DLIST_get_data_at_idx TICL_DLIST_IMPL(get_data_at_idx)
#define TICL_DLIST_set_at_idx TICL_DLIST_IMPL(set_at_idx)
#define TICL_DLIST_push_node_front TICL_DLIST_IMPL(push_node_front)
#define TICL_DLIST_push_data_front TICL_DLIST_IMPL(push_data_front)
#define TICL_DLIST_push_node_back TICL_DLIST_IMPL(push_node_back)
#define TICL_DLIST_push_data_back TICL_DLIST_IMPL(push_data_back)
#define TICL_DLIST_pop_front TICL_DLIST_IMPL(pop_front)
#define TICL_DLIST_pop_back TICL_DLIST_IMPL(pop_back)
#define TICL_DLIST_remove_at_idx TICL_DLIST_IMPL(remove_at_idx)
#define TICL_DLIST_remove_node TICL_DLIST_IMPL(remove_node)
#define TICL_DLIST_insert_node_at_idx TICL_DLIST_IMPL(insert_node_at_idx)
#define TICL_DLIST_insert_data_at_idx TICL_DLIST_IMPL(insert_data_at_idx)
#define TICL_DLIST_reverse TICL_DLIST_IMPL(reverse)
#define TICL_DLIST_deinit TICL_DLIST_IMPL(deinit)

typedef struct TICL_DLIST_NODE_NAME TICL_DLIST_NODE_NAME;
struct TICL_DLIST_NODE_NAME
{
    TICL_DLIST_T data;
    TICL_DLIST_NODE_NAME *next;
    TICL_DLIST_NODE_NAME *prev;
};

typedef struct
{
    TICL_DLIST_NODE_NAME *head;
    TICL_DLIST_NODE_NAME *tail;
    uint64_t len;
} TICL_DLIST_NAME;

#ifdef TICL_DLIST_DECLS_ONLY

TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_init_node(
    TICL_DLIST_NODE_NAME **x, TICL_DLIST_T data, TiclAllocator allocator);

TICL_DLIST_LINKAGE
TICL_DLIST_NODE_NAME *TICL_DLIST_get_node_at_idx(
    TICL_DLIST_NAME *x, uint64_t idx);

TICL_DLIST_LINKAGE
TICL_DLIST_T TICL_DLIST_get_data_at_idx(TICL_DLIST_NAME *x, uint64_t idx);

TICL_DLIST_LINKAGE
void TICL_DLIST_set_at_idx(TICL_DLIST_NAME *x, TICL_DLIST_T data, uint64_t idx);

TICL_DLIST_LINKAGE
void TICL_DLIST_push_node_front(TICL_DLIST_NAME *x, TICL_DLIST_NODE_NAME *y);

TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_push_data_front(
    TICL_DLIST_NAME *x, TICL_DLIST_T data, TiclAllocator allocator);

TICL_DLIST_LINKAGE
void TICL_DLIST_push_node_back(TICL_DLIST_NAME *x, TICL_DLIST_NODE_NAME *y);

TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_push_data_back(
    TICL_DLIST_NAME *x, TICL_DLIST_T data, TiclAllocator allocator);

TICL_DLIST_LINKAGE
TICL_DLIST_NODE_NAME *TICL_DLIST_pop_front(TICL_DLIST_NAME *x);

TICL_DLIST_LINKAGE
TICL_DLIST_NODE_NAME *TICL_DLIST_pop_back(TICL_DLIST_NAME *x);

TICL_DLIST_LINKAGE
TICL_DLIST_NODE_NAME *TICL_DLIST_remove_at_idx(
    TICL_DLIST_NAME *x, uint64_t idx);

TICL_DLIST_LINKAGE
TICL_DLIST_NODE_NAME *TICL_DLIST_remove_node(
    TICL_DLIST_NAME *x, TICL_DLIST_NODE_NAME *node);

TICL_DLIST_LINKAGE
void TICL_DLIST_insert_node_at_idx(
    TICL_DLIST_NAME *x, TICL_DLIST_NODE_NAME *y, uint64_t idx);

TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_insert_data_at_idx(TICL_DLIST_NAME *x,
    TICL_DLIST_T data, uint64_t idx, TiclAllocator allocator);

TICL_DLIST_LINKAGE
void TICL_DLIST_reverse(TICL_DLIST_NAME *x);

TICL_DLIST_LINKAGE
void TICL_DLIST_deinit(TICL_DLIST_NAME *x, TiclAllocator allocator);

#else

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
    (*x)->next = nullptr;
    (*x)->prev = nullptr;
    return res;
}

TICL_DLIST_LINKAGE
TICL_DLIST_NODE_NAME *TICL_DLIST_get_node_at_idx(
    TICL_DLIST_NAME *x, uint64_t idx)
{
    assert(x);
    assert(idx < x->len);
    // walk from the nearer end
    if (idx < x->len / 2) {
        TICL_DLIST_NODE_NAME *current = x->head;
        for (uint64_t i = 0; i < idx; i++) {
            current = current->next;
        }
        return current;
    }
    TICL_DLIST_NODE_NAME *current = x->tail;
    for (uint64_t i = x->len - 1; i > idx; i--) {
        current = current->prev;
    }
    return current;
}

TICL_DLIST_LINKAGE
TICL_DLIST_T TICL_DLIST_get_data_at_idx(TICL_DLIST_NAME *x, uint64_t idx)
{
    // this call asserts idx < x->len
    TICL_DLIST_NODE_NAME *y = TICL_DLIST_get_node_at_idx(x, idx);
    return y->data;
}

TICL_DLIST_LINKAGE
void TICL_DLIST_set_at_idx(TICL_DLIST_NAME *x, TICL_DLIST_T data, uint64_t idx)
{
    // this call asserts idx < x->len
    TICL_DLIST_NODE_NAME *y = TICL_DLIST_get_node_at_idx(x, idx);
    y->data = data;
}

TICL_DLIST_LINKAGE
void TICL_DLIST_push_node_front(TICL_DLIST_NAME *x, TICL_DLIST_NODE_NAME *y)
{
    assert(x);
    assert(y);
    y->prev = nullptr;
    y->next = x->head;
    if (x->head) {
        x->head->prev = y;
    } else {
        x->tail = y;
    }
    x->head = y;
    x->len++;
}

TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_push_data_front(
    TICL_DLIST_NAME *x, TICL_DLIST_T data, TiclAllocator allocator)
{
    TICL_DLIST_NODE_NAME *new_node = nullptr;
    TiclAllocResult res = TICL_DLIST_init_node(&new_node, data, allocator);
    if (res.err == TiclAllocError_None) {
        TICL_DLIST_push_node_front(x, new_node);
    }
    return res;
}

TICL_DLIST_LINKAGE
void TICL_DLIST_push_node_back(TICL_DLIST_NAME *x, TICL_DLIST_NODE_NAME *y)
{
    assert(x);
    assert(y);
    y->next = nullptr;
    y->prev = x->tail;
    if (x->tail) {
        x->tail->next = y;
    } else {
        x->head = y;
    }
    x->tail = y;
    x->len++;
}

TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_push_data_back(
    TICL_DLIST_NAME *x, TICL_DLIST_T data, TiclAllocator allocator)
{
    assert(x);
    TICL_DLIST_NODE_NAME *new_node = nullptr;
    TiclAllocResult res = TICL_DLIST_init_node(&new_node, data, allocator);
    if (res.err == TiclAllocError_None) {
        TICL_DLIST_push_node_back(x, new_node);
    }
    return res;
}

TICL_DLIST_LINKAGE
TICL_DLIST_NODE_NAME *TICL_DLIST_pop_front(TICL_DLIST_NAME *x)
{
    assert(x);
    assert(x->head);
    TICL_DLIST_NODE_NAME *res = x->head;
    x->head = res->next;
    if (x->head) {
        x->head->prev = nullptr;
    } else {
        x->tail = nullptr;
    }
    x->len--;
    res->next = nullptr;
    res->prev = nullptr;
    return res;
}

TICL_DLIST_LINKAGE
TICL_DLIST_NODE_NAME *TICL_DLIST_pop_back(TICL_DLIST_NAME *x)
{
    assert(x);
    assert(x->tail);
    TICL_DLIST_NODE_NAME *res = x->tail;
    x->tail = res->prev;
    if (x->tail) {
        x->tail->next = nullptr;
    } else {
        x->head = nullptr;
    }
    x->len--;
    res->next = nullptr;
    res->prev = nullptr;
    return res;
}

TICL_DLIST_LINKAGE
TICL_DLIST_NODE_NAME *TICL_DLIST_remove_at_idx(TICL_DLIST_NAME *x, uint64_t idx)
{
    if (idx == 0) {
        return TICL_DLIST_pop_front(x);
    }
    if (idx == x->len - 1) {
        return TICL_DLIST_pop_back(x);
    }

    TICL_DLIST_NODE_NAME *y = TICL_DLIST_get_node_at_idx(x, idx);
    TICL_DLIST_NODE_NAME *prev = y->prev;
    TICL_DLIST_NODE_NAME *next = y->next;
    prev->next = next;
    next->prev = prev;
    x->len--;
    y->next = nullptr;
    y->prev = nullptr;
    return y;
}

TICL_DLIST_LINKAGE
TICL_DLIST_NODE_NAME *TICL_DLIST_remove_node(
    TICL_DLIST_NAME *x, TICL_DLIST_NODE_NAME *node)
{
    assert(x);
    assert(node);
#ifndef NDEBUG
    // membership can't be verified in O(1), so the release path trusts the
    // caller that the node can be found; debug builds walk the list to check
    bool found = false;
    for (TICL_DLIST_NODE_NAME *c = x->head; c; c = c->next) {
        if (c == node) {
            found = true;
            break;
        }
    }
    assert(found);
#endif
    if (node->prev) {
        node->prev->next = node->next;
    } else {
        x->head = node->next;
    }
    if (node->next) {
        node->next->prev = node->prev;
    } else {
        x->tail = node->prev;
    }
    x->len--;
    node->next = nullptr;
    node->prev = nullptr;
    return node;
}

TICL_DLIST_LINKAGE
void TICL_DLIST_insert_node_at_idx(
    TICL_DLIST_NAME *x, TICL_DLIST_NODE_NAME *y, uint64_t idx)
{
    assert(x);
    assert(y);
    if (idx == 0) {
        TICL_DLIST_push_node_front(x, y);
        return;
    }
    if (idx == x->len) {
        TICL_DLIST_push_node_back(x, y);
        return;
    }
    // this call asserts idx < x->len
    TICL_DLIST_NODE_NAME *next = TICL_DLIST_get_node_at_idx(x, idx);
    TICL_DLIST_NODE_NAME *prev = next->prev;
    y->next = next;
    y->prev = prev;
    prev->next = y;
    next->prev = y;
    x->len++;
}

TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_insert_data_at_idx(TICL_DLIST_NAME *x,
    TICL_DLIST_T data, uint64_t idx, TiclAllocator allocator)
{
    if (idx == 0) {
        return TICL_DLIST_push_data_front(x, data, allocator);
    }
    if (idx == x->len) {
        return TICL_DLIST_push_data_back(x, data, allocator);
    }
    assert(idx < x->len);
    TICL_DLIST_NODE_NAME *new_node = nullptr;
    TiclAllocResult res = TICL_DLIST_init_node(&new_node, data, allocator);
    if (res.err == TiclAllocError_None) {
        TICL_DLIST_insert_node_at_idx(x, new_node, idx);
    }
    return res;
}

TICL_DLIST_LINKAGE
void TICL_DLIST_reverse(TICL_DLIST_NAME *x)
{
    assert(x);
    TICL_DLIST_NODE_NAME *current = x->head;
    while (current) {
        TICL_DLIST_NODE_NAME *next = current->next;
        current->next = current->prev;
        current->prev = next;
        current = next;
    }
    current = x->head;
    x->head = x->tail;
    x->tail = current;
}

TICL_DLIST_LINKAGE
void TICL_DLIST_deinit(TICL_DLIST_NAME *x, TiclAllocator allocator)
{
    assert(x);
    TICL_DLIST_NODE_NAME *current = x->head;
    while (current) {
        TICL_DLIST_NODE_NAME *next = current->next;
        ticl_free(allocator, current);
        current = next;
    }
    x->head = nullptr;
    x->tail = nullptr;
    x->len = 0;
}

#endif

#undef TICL_DLIST_init_node
#undef TICL_DLIST_get_node_at_idx
#undef TICL_DLIST_get_data_at_idx
#undef TICL_DLIST_set_at_idx
#undef TICL_DLIST_push_node_front
#undef TICL_DLIST_push_data_front
#undef TICL_DLIST_push_node_back
#undef TICL_DLIST_push_data_back
#undef TICL_DLIST_pop_front
#undef TICL_DLIST_pop_back
#undef TICL_DLIST_remove_at_idx
#undef TICL_DLIST_remove_node
#undef TICL_DLIST_insert_node_at_idx
#undef TICL_DLIST_insert_data_at_idx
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
