/* ticl/double-linked-list.h
 * Version: v0.1.0
 *
 * Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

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
    // TODO
}

TICL_DLIST_LINKAGE
TICL_DLIST_NODE_NAME *TICL_DLIST_get_node_at_idx(
    TICL_DLIST_NAME *x, uint64_t idx)
{
    // TODO
}

TICL_DLIST_LINKAGE
TICL_DLIST_T TICL_DLIST_get_data_at_idx(TICL_DLIST_NAME *x, uint64_t idx)
{
    // TODO
}

TICL_DLIST_LINKAGE
void TICL_DLIST_set_at_idx(TICL_DLIST_NAME *x, TICL_DLIST_T data, uint64_t idx)
{
    // TODO
}

TICL_DLIST_LINKAGE
void TICL_DLIST_push_node_front(TICL_DLIST_NAME *x, TICL_DLIST_NODE_NAME *y)
{
    // TODO
}

TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_push_data_front(
    TICL_DLIST_NAME *x, TICL_DLIST_T data, TiclAllocator allocator)
{
    // TODO
}

TICL_DLIST_LINKAGE
void TICL_DLIST_push_node_back(TICL_DLIST_NAME *x, TICL_DLIST_NODE_NAME *y)
{
    // TODO
}

TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_push_data_back(
    TICL_DLIST_NAME *x, TICL_DLIST_T data, TiclAllocator allocator)
{
    // TODO
}

TICL_DLIST_LINKAGE
TICL_DLIST_NODE_NAME *TICL_DLIST_pop_front(TICL_DLIST_NAME *x)
{
    // TODO
}

TICL_DLIST_LINKAGE
TICL_DLIST_NODE_NAME *TICL_DLIST_pop_back(TICL_DLIST_NAME *x)
{
    // TODO
}

TICL_DLIST_LINKAGE
TICL_DLIST_NODE_NAME *TICL_DLIST_remove_at_idx(TICL_DLIST_NAME *x, uint64_t idx)
{
    // TODO
}

TICL_DLIST_LINKAGE
TICL_DLIST_NODE_NAME *TICL_DLIST_remove_node(
    TICL_DLIST_NAME *x, TICL_DLIST_NODE_NAME *node)
{
    // TODO
}

TICL_DLIST_LINKAGE
void TICL_DLIST_insert_node_at_idx(
    TICL_DLIST_NAME *x, TICL_DLIST_NODE_NAME *y, uint64_t idx)
{
    // TODO
}

TICL_DLIST_LINKAGE
TiclAllocResult TICL_DLIST_insert_data_at_idx(TICL_DLIST_NAME *x,
    TICL_DLIST_T data, uint64_t idx, TiclAllocator allocator)
{
    // TODO
}

TICL_DLIST_LINKAGE
void TICL_DLIST_reverse(TICL_DLIST_NAME *x)
{
    // TODO
}

TICL_DLIST_LINKAGE
void TICL_DLIST_deinit(TICL_DLIST_NAME *x, TiclAllocator allocator)
{
    // TODO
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
