/* ticl/single-linked-list.h
 * Version: v0.1.0
 *
 * Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

/* USAGE:
 * Header template for a single linked list: a list is just a
 * TICL_SLIST_NAME* head pointer, nullptr is a valid empty list. Nodes are
 * allocated through any allocator using the TiclAllocator interface.
 *
 * Node payloads should just be POD. Maybe in the future I'll tweak this for
 * more complex data types, but I don't have a need for now.
 *
 * Template header design was copied from:
 * https://www.davidpriver.com/ctemplates.html
 *
 * Define TICL_SLIST_T before including; the header pastes it into the
 * generated function names:
 *
 *   #define TICL_SLIST_T int
 *   #include "ticl/single-linked-list.h" // generates slist_int_init_node, ...
 *
 *   slist_int *head = nullptr; // nullptr is a valid empty list
 *   slist_int_push_data_back(&head, 1, allocator);
 *   slist_int_push_data_front(&head, 0, allocator);
 *   slist_int_insert_data_at_idx(&head, 42, 1, allocator);
 *   int first = slist_int_get_data_at_idx(head, 0);
 *   slist_int_set_at_idx(head, 99, 2);
 *   slist_int *tail = slist_int_get_tail(head);
 *   slist_int_reverse(&head);
 *   // pops and remove detach the node and return it; freeing is your job
 *   slist_int *popped = slist_int_pop_front(&head);
 *   ticl_free(allocator, popped);
 *
 *   // O(n): walks to find the node's predecessor
 *   slist_int *gone = slist_int_remove_node(&head, some_node);
 *   ticl_free(allocator, gone);
 *
 * The *_data_* functions allocate a node for you and report allocation
 * failure through TiclAllocResult. The *_node_* variants link a node you
 * allocated yourself (via init_node) and cannot fail.
 *
 * Semantics: insert_*_at_idx places the new node at idx, shifting the rest
 * back (idx == len appends); idx == 0 pushes front. Pops and
 * remove_at_idx return the detached node with next nulled. Out-of-range
 * indices and popping an empty list are bugs and trap via assert (compiled
 * out under NDEBUG).
 *
 * The list keeps no tail pointer: push_back, pop_back and get_tail walk the
 * whole list, so they're O(n). Front operations are O(1).
 *
 * Optional defines before including:
 *   TICL_SLIST_NAME       base name, default slist_<TICL_SLIST_T>; the
 *                         default only works when TICL_SLIST_T is a single
 *                         identifier (for e.g. struct foo, define
 *                         TICL_SLIST_NAME yourself)
 *   TICL_SLIST_PREFIX     function prefix, default <TICL_SLIST_NAME>_
 *   TICL_SLIST_LINKAGE    default static inline
 *   TICL_SLIST_DECLS_ONLY emit declarations only
 *
 * Redefinition rules: each include pastes real functions, so a given
 * TICL_SLIST_NAME may be instantiated only once per translation unit.
 * Different names in one TU are fine. The same name in several TUs is fine
 * with the default static inline linkage; with external linkage, include
 * once normally (definitions) and with TICL_SLIST_DECLS_ONLY everywhere
 * else.
 */

#ifndef SINGLE_LINKED_LIST_HEADER_H
#define SINGLE_LINKED_LIST_HEADER_H

#include "allocator.h"
#include <assert.h>

#define TICL_SLIST_IMPL(word) TICL_SLIST_COMB1(TICL_SLIST_PREFIX, word)
#define TICL_SLIST_COMB1(pre, word) TICL_SLIST_COMB2(pre, word)
#define TICL_SLIST_COMB2(pre, word) pre##word

#endif

#ifndef TICL_SLIST_T
#error "TICL_SLIST_T must be defined when including this header."
#endif

// the name of the generated data type. by default, this will just be
// slist_<TICL_SLIST_T>, so for list of ints this is slist_int.
#ifndef TICL_SLIST_NAME
#define TICL_SLIST_NAME                                                        \
    TICL_SLIST_COMB1(TICL_SLIST_COMB1(slist, _), TICL_SLIST_T)
#endif

// prefix for generated functions
#ifndef TICL_SLIST_PREFIX
#define TICL_SLIST_PREFIX TICL_SLIST_COMB1(TICL_SLIST_NAME, _)
#endif

// customize the linkage of the functions
#ifndef TICL_SLIST_LINKAGE
#define TICL_SLIST_LINKAGE static inline
#endif

#define TICL_SLIST_init_node TICL_SLIST_IMPL(init_node)
#define TICL_SLIST_get_tail TICL_SLIST_IMPL(get_tail)
#define TICL_SLIST_get_data_at_idx TICL_SLIST_IMPL(get_data_at_idx)
#define TICL_SLIST_get_node_at_idx TICL_SLIST_IMPL(get_node_at_idx)
#define TICL_SLIST_set_at_idx TICL_SLIST_IMPL(set_at_idx)
#define TICL_SLIST_remove_at_idx TICL_SLIST_IMPL(remove_at_idx)
#define TICL_SLIST_remove_node TICL_SLIST_IMPL(remove_node)
#define TICL_SLIST_insert_node_at_idx TICL_SLIST_IMPL(insert_node_at_idx)
#define TICL_SLIST_insert_data_at_idx TICL_SLIST_IMPL(insert_data_at_idx)
#define TICL_SLIST_push_node_front TICL_SLIST_IMPL(push_node_front)
#define TICL_SLIST_push_data_front TICL_SLIST_IMPL(push_data_front)
#define TICL_SLIST_push_node_back TICL_SLIST_IMPL(push_node_back)
#define TICL_SLIST_push_data_back TICL_SLIST_IMPL(push_data_back)
#define TICL_SLIST_pop_front TICL_SLIST_IMPL(pop_front)
#define TICL_SLIST_pop_back TICL_SLIST_IMPL(pop_back)
#define TICL_SLIST_reverse TICL_SLIST_IMPL(reverse)

/// A list node. A list is just a pointer to its head node; nullptr is a
/// valid empty list.
typedef struct TICL_SLIST_NAME TICL_SLIST_NAME;
struct TICL_SLIST_NAME
{
    TICL_SLIST_T data;
    TICL_SLIST_NAME *next;
};

#ifdef TICL_SLIST_DECLS_ONLY

TICL_SLIST_LINKAGE
TiclAllocResult TICL_SLIST_init_node(
    TICL_SLIST_NAME **x, TICL_SLIST_T data, TiclAllocator allocator);

TICL_SLIST_LINKAGE
TICL_SLIST_NAME *TICL_SLIST_get_tail(TICL_SLIST_NAME *x);

TICL_SLIST_LINKAGE
TICL_SLIST_NAME *TICL_SLIST_get_node_at_idx(TICL_SLIST_NAME *x, uint64_t idx);

TICL_SLIST_LINKAGE
TICL_SLIST_T TICL_SLIST_get_data_at_idx(TICL_SLIST_NAME *x, uint64_t idx);

TICL_SLIST_LINKAGE
void TICL_SLIST_set_at_idx(TICL_SLIST_NAME *x, TICL_SLIST_T data, uint64_t idx);

TICL_SLIST_LINKAGE
void TICL_SLIST_push_node_front(TICL_SLIST_NAME **x, TICL_SLIST_NAME *y);

TICL_SLIST_LINKAGE
TiclAllocResult TICL_SLIST_push_data_front(
    TICL_SLIST_NAME **x, TICL_SLIST_T data, TiclAllocator allocator);

TICL_SLIST_LINKAGE
void TICL_SLIST_push_node_back(TICL_SLIST_NAME **x, TICL_SLIST_NAME *y);

TICL_SLIST_LINKAGE
TiclAllocResult TICL_SLIST_push_data_back(
    TICL_SLIST_NAME **x, TICL_SLIST_T data, TiclAllocator allocator);

TICL_SLIST_LINKAGE
TICL_SLIST_NAME *TICL_SLIST_pop_front(TICL_SLIST_NAME **x);

TICL_SLIST_LINKAGE
TICL_SLIST_NAME *TICL_SLIST_pop_back(TICL_SLIST_NAME **x);

TICL_SLIST_LINKAGE
TICL_SLIST_NAME *TICL_SLIST_remove_at_idx(TICL_SLIST_NAME **x, uint64_t idx);

TICL_SLIST_LINKAGE
TICL_SLIST_NAME *TICL_SLIST_remove_node(
    TICL_SLIST_NAME **x, TICL_SLIST_NAME *node);

TICL_SLIST_LINKAGE
void TICL_SLIST_insert_node_at_idx(
    TICL_SLIST_NAME **x, TICL_SLIST_NAME *y, uint64_t idx);

TICL_SLIST_LINKAGE
TiclAllocResult TICL_SLIST_insert_data_at_idx(TICL_SLIST_NAME **x,
    TICL_SLIST_T data, uint64_t idx, TiclAllocator allocator);

TICL_SLIST_LINKAGE
void TICL_SLIST_reverse(TICL_SLIST_NAME **x);

#else

/// Allocates a detached node holding data (next == nullptr).
TICL_SLIST_LINKAGE
TiclAllocResult TICL_SLIST_init_node(
    TICL_SLIST_NAME **x, TICL_SLIST_T data, TiclAllocator allocator)
{
    TiclAllocResult res = ticl_alloc(allocator, TICL_SLIST_NAME);
    if (res.err != TiclAllocError_None) {
        return res;
    }

    *x = res.ptr;
    (*x)->data = data;
    (*x)->next = nullptr;
    return res;
}

/// The last node. O(n): the list keeps no tail pointer.
TICL_SLIST_LINKAGE
TICL_SLIST_NAME *TICL_SLIST_get_tail(TICL_SLIST_NAME *x)
{
    assert(x);
    TICL_SLIST_NAME *current_node = x;
    while (current_node->next) {
        current_node = current_node->next;
    }
    return current_node;
}

/// The node at idx, O(n). Out-of-range idx traps via assert.
TICL_SLIST_LINKAGE
TICL_SLIST_NAME *TICL_SLIST_get_node_at_idx(TICL_SLIST_NAME *x, uint64_t idx)
{
    assert(x);
    TICL_SLIST_NAME *current_node = x;
    for (uint64_t i = 0; i < idx; i++) {
        assert(current_node->next);
        current_node = current_node->next;
    }
    return current_node;
}

/// The payload at idx, O(n). Out-of-range idx traps via assert.
TICL_SLIST_LINKAGE
TICL_SLIST_T TICL_SLIST_get_data_at_idx(TICL_SLIST_NAME *x, uint64_t idx)
{
    assert(x);
    TICL_SLIST_NAME *target = TICL_SLIST_get_node_at_idx(x, idx);
    assert(target);
    return target->data;
}

/// Overwrites the payload at idx, O(n). Out-of-range idx traps via assert.
TICL_SLIST_LINKAGE
void TICL_SLIST_set_at_idx(TICL_SLIST_NAME *x, TICL_SLIST_T data, uint64_t idx)
{
    assert(x);
    TICL_SLIST_NAME *target = TICL_SLIST_get_node_at_idx(x, idx);
    assert(target);
    target->data = data;
}

/// Links a caller-allocated node at the head, O(1).
TICL_SLIST_LINKAGE
void TICL_SLIST_push_node_front(TICL_SLIST_NAME **x, TICL_SLIST_NAME *y)
{
    assert(x);
    assert(y);
    y->next = *x;
    *x = y;
}

/// Allocates a node for data and pushes it at the head, O(1).
TICL_SLIST_LINKAGE
TiclAllocResult TICL_SLIST_push_data_front(
    TICL_SLIST_NAME **x, TICL_SLIST_T data, TiclAllocator allocator)
{
    assert(x);
    TICL_SLIST_NAME *new_node = nullptr;
    TiclAllocResult res = TICL_SLIST_init_node(&new_node, data, allocator);
    if (res.err == TiclAllocError_None) {
        TICL_SLIST_push_node_front(x, new_node);
    }
    return res;
}

/// Links a caller-allocated node at the tail, O(n).
TICL_SLIST_LINKAGE
void TICL_SLIST_push_node_back(TICL_SLIST_NAME **x, TICL_SLIST_NAME *y)
{
    assert(x);
    assert(y);
    if (!*x) {
        *x = y;
        return;
    }
    TICL_SLIST_NAME *tail = TICL_SLIST_get_tail(*x);
    tail->next = y;
}

/// Allocates a node for data and pushes it at the tail, O(n).
TICL_SLIST_LINKAGE
TiclAllocResult TICL_SLIST_push_data_back(
    TICL_SLIST_NAME **x, TICL_SLIST_T data, TiclAllocator allocator)
{
    assert(x);
    TICL_SLIST_NAME *new_node = nullptr;
    TiclAllocResult res = TICL_SLIST_init_node(&new_node, data, allocator);
    if (res.err == TiclAllocError_None) {
        TICL_SLIST_push_node_back(x, new_node);
    }
    return res;
}

/// Detaches and returns the head node, O(1); freeing it is the caller's
/// job. Popping an empty list traps via assert.
TICL_SLIST_LINKAGE
TICL_SLIST_NAME *TICL_SLIST_pop_front(TICL_SLIST_NAME **x)
{
    assert(*x);
    TICL_SLIST_NAME *target = *x;
    *x = target->next;
    target->next = nullptr;
    return target;
}

/// Detaches and returns the tail node, O(n); freeing it is the caller's
/// job. Popping an empty list traps via assert.
TICL_SLIST_LINKAGE
TICL_SLIST_NAME *TICL_SLIST_pop_back(TICL_SLIST_NAME **x)
{
    assert(*x);
    if (!(*x)->next) {
        return TICL_SLIST_pop_front(x);
    }
    TICL_SLIST_NAME *pre_tail = *x;
    TICL_SLIST_NAME *tail = pre_tail->next;
    while (tail->next) {
        pre_tail = tail;
        tail = tail->next;
    }
    pre_tail->next = nullptr;
    return tail;
}

/// Detaches and returns the node at idx; freeing it is the caller's job.
/// Out-of-range idx traps via assert.
TICL_SLIST_LINKAGE
TICL_SLIST_NAME *TICL_SLIST_remove_at_idx(TICL_SLIST_NAME **x, uint64_t idx)
{
    assert(*x);
    if (idx == 0) {
        return TICL_SLIST_pop_front(x);
    }

    TICL_SLIST_NAME *pre_target = TICL_SLIST_get_node_at_idx(*x, idx - 1);
    TICL_SLIST_NAME *target = pre_target->next;
    assert(target);

    pre_target->next = target->next;
    target->next = nullptr;
    return target;
}

/// Detaches and returns the given node, O(n): walks to find its
/// predecessor. The node must be in the list (asserted).
TICL_SLIST_LINKAGE
TICL_SLIST_NAME *TICL_SLIST_remove_node(
    TICL_SLIST_NAME **x, TICL_SLIST_NAME *needle)
{
    assert(*x);
    assert(needle);
    if (*x == needle) {
        return TICL_SLIST_pop_front(x);
    }

    TICL_SLIST_NAME *prev = *x;
    while (prev->next && prev->next != needle) {
        prev = prev->next;
    }
    assert(prev->next == needle); // needle must be in the list

    prev->next = needle->next;
    needle->next = nullptr;
    return needle;
}

/// Links a caller-allocated node at idx, shifting the rest back
/// (idx == len appends; idx == 0 pushes front).
TICL_SLIST_LINKAGE
void TICL_SLIST_insert_node_at_idx(
    TICL_SLIST_NAME **x, TICL_SLIST_NAME *y, uint64_t idx)
{
    if (idx == 0) {
        TICL_SLIST_push_node_front(x, y);
        return;
    }
    TICL_SLIST_NAME *pre_target = TICL_SLIST_get_node_at_idx(*x, idx - 1);
    y->next = pre_target->next;
    pre_target->next = y;
}

/// Allocates a node for data and inserts it at idx, shifting the rest
/// back (idx == len appends; idx == 0 pushes front).
TICL_SLIST_LINKAGE
TiclAllocResult TICL_SLIST_insert_data_at_idx(TICL_SLIST_NAME **x,
    TICL_SLIST_T data, uint64_t idx, TiclAllocator allocator)
{
    TICL_SLIST_NAME *new_node = nullptr;
    TiclAllocResult res = TICL_SLIST_init_node(&new_node, data, allocator);
    if (res.err == TiclAllocError_None) {
        TICL_SLIST_insert_node_at_idx(x, new_node, idx);
    }
    return res;
}

/// Reverses the list in place, O(n).
TICL_SLIST_LINKAGE
void TICL_SLIST_reverse(TICL_SLIST_NAME **x)
{
    assert(x);
    TICL_SLIST_NAME *previous_node = nullptr;
    TICL_SLIST_NAME *current_node = *x;
    while (current_node) {
        TICL_SLIST_NAME *next_node = current_node->next;
        current_node->next = previous_node;
        previous_node = current_node;
        current_node = next_node;
    }
    *x = previous_node;
}

#endif

#undef TICL_SLIST_init_node
#undef TICL_SLIST_get_tail
#undef TICL_SLIST_get_node_at_idx
#undef TICL_SLIST_get_data_at_idx
#undef TICL_SLIST_set_at_idx
#undef TICL_SLIST_remove_at_idx
#undef TICL_SLIST_remove_node
#undef TICL_SLIST_insert_node_at_idx
#undef TICL_SLIST_insert_data_at_idx
#undef TICL_SLIST_push_node_front
#undef TICL_SLIST_push_data_front
#undef TICL_SLIST_push_node_back
#undef TICL_SLIST_push_data_back
#undef TICL_SLIST_pop_front
#undef TICL_SLIST_pop_back
#undef TICL_SLIST_reverse
#undef TICL_SLIST_LINKAGE
#undef TICL_SLIST_PREFIX
#undef TICL_SLIST_NAME
#undef TICL_SLIST_T

#ifdef TICL_SLIST_DECLS_ONLY
#undef TICL_SLIST_DECLS_ONLY
#endif
