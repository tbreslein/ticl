/* ticl/single-linked-list.h
 * Version: v0.1.0
 *
 * Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

/* USAGE:
 * Header template for single linked lists. To make it as simple and flexible as
 * possible, `TiclSListNode` is the only data structure. A node can be allocated
 * with any allocator using the TiclAllocator interface.
 *
 * Node payloads should just be POD. Maybe in the future I'll tweak this for
 * more complex data types, but I don't have a need for now.
 *
 * Template header design was copied from:
 * https://www.davidpriver.com/ctemplates.html
 *
 * Define TICL_SLIST_T before including the header; it then pastes that into the
 * generated function names:
 *
 * TODO: fill this out...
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
#define TICL_SLIST_get_data_at_idx TICL_SLIST_IMPL(get_data_at_idx)
#define TICL_SLIST_get_node_at_idx TICL_SLIST_IMPL(get_node_at_idx)
#define TICL_SLIST_set_at_idx TICL_SLIST_IMPL(set_at_idx)
#define TICL_SLIST_remove_at_idx TICL_SLIST_IMPL(remove_at_idx)
#define TICL_SLIST_insert_node_at_idx TICL_SLIST_IMPL(insert_node_at_idx)
#define TICL_SLIST_insert_data_at_idx TICL_SLIST_IMPL(insert_data_at_idx)
#define TICL_SLIST_push_node_front TICL_SLIST_IMPL(push_node_front)
#define TICL_SLIST_push_data_front TICL_SLIST_IMPL(push_data_front)
#define TICL_SLIST_push_node_back TICL_SLIST_IMPL(push_node_back)
#define TICL_SLIST_push_data_back TICL_SLIST_IMPL(push_data_back)
#define TICL_SLIST_pop_front TICL_SLIST_IMPL(pop_front)
#define TICL_SLIST_pop_back TICL_SLIST_IMPL(pop_back)
#define TICL_SLIST_reverse TICL_SLIST_IMPL(reverse)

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
TICL_SLIST_NAME *TICL_SLIST_get_node_at_idx(TICL_SLIST_NAME *x, uint64_t idx);

TICL_SLIST_LINKAGE
TICL_SLIST_T TICL_SLIST_get_data_at_idx(TICL_SLIST_NAME *x, uint64_t idx);

TICL_SLIST_LINKAGE
void TICL_SLIST_set_at_idx(TICL_SLIST_NAME *x, TICL_SLIST_T data, uint64_t idx);

TICL_SLIST_LINKAGE
void TICL_SLIST_push_node_front(TICL_SLIST_NAME **x, TICL_SLIST_NAME y);

TICL_SLIST_LINKAGE
TiclAllocResult TICL_SLIST_push_data_front(
    TICL_SLIST_NAME **x, TICL_SLIST_T data, TiclAllocator allocator);

TICL_SLIST_LINKAGE
void TICL_SLIST_push_node_back(TICL_SLIST_NAME **x, TICL_SLIST_NAME y);

TICL_SLIST_LINKAGE
TiclAllocResult TICL_SLIST_push_data_back(
    TICL_SLIST_NAME **x, TICL_SLIST_T data, TiclAllocator allocator);

TICL_SLIST_LINKAGE
TICL_SLIST_NAME TICL_SLIST_pop_front(TICL_SLIST_NAME **x);

TICL_SLIST_LINKAGE
TICL_SLIST_NAME TICL_SLIST_pop_back(TICL_SLIST_NAME **x);

TICL_SLIST_LINKAGE
TICL_SLIST_NAME TICL_SLIST_remove_at_idx(TICL_SLIST_NAME **x, uint64_t idx);

TICL_SLIST_LINKAGE
void TICL_SLIST_insert_node_at_idx(
    TICL_SLIST_NAME **x, TICL_SLIST_NAME y, uint64_t idx);

TICL_SLIST_LINKAGE
TiclAllocResult TICL_SLIST_insert_data_at_idx(TICL_SLIST_NAME **x,
    TICL_SLIST_T data, uint64_t idx, TiclAllocator allocator);

TICL_SLIST_LINKAGE
void TICL_SLIST_reverse(TICL_SLIST_NAME **x);

#else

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

TICL_SLIST_LINKAGE
TICL_SLIST_T TICL_SLIST_get_data_at_idx(TICL_SLIST_NAME *x, uint64_t idx)
{
    TICL_SLIST_NAME *target = TICL_SLIST_get_node_at_idx(x, idx);
    assert(target);
    return target->data;
}

TICL_SLIST_LINKAGE
void TICL_SLIST_set_at_idx(TICL_SLIST_NAME *x, TICL_SLIST_T data, uint64_t idx)
{
    TICL_SLIST_NAME *target = TICL_SLIST_get_node_at_idx(x, idx);
    assert(target);
    target->data = data;
}

TICL_SLIST_LINKAGE
void TICL_SLIST_push_node_front(TICL_SLIST_NAME **x, TICL_SLIST_NAME y)
{
    // TODO
}

TICL_SLIST_LINKAGE
TiclAllocResult TICL_SLIST_push_data_front(
    TICL_SLIST_NAME **x, TICL_SLIST_T data, TiclAllocator allocator)
{
    // TODO
}

TICL_SLIST_LINKAGE
void TICL_SLIST_push_node_back(TICL_SLIST_NAME **x, TICL_SLIST_NAME y)
{
    // TODO
}

TICL_SLIST_LINKAGE
TiclAllocResult TICL_SLIST_push_data_back(
    TICL_SLIST_NAME **x, TICL_SLIST_T data, TiclAllocator allocator)
{
    // TODO
}

TICL_SLIST_LINKAGE
TICL_SLIST_NAME TICL_SLIST_pop_front(TICL_SLIST_NAME **x)
{
    assert(*x);
    TICL_SLIST_NAME *target = *x;
    *x = target->next;
    target->next = nullptr;
    return *target;
}

TICL_SLIST_LINKAGE
TICL_SLIST_NAME TICL_SLIST_pop_back(TICL_SLIST_NAME **x)
{
    // TODO
}

TICL_SLIST_LINKAGE
TICL_SLIST_NAME TICL_SLIST_remove_at_idx(TICL_SLIST_NAME **x, uint64_t idx)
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
    return *target;
}

TICL_SLIST_LINKAGE
void TICL_SLIST_insert_node_at_idx(
    TICL_SLIST_NAME **x, TICL_SLIST_NAME y, uint64_t idx)
{
    // TODO
}

TICL_SLIST_LINKAGE
TiclAllocResult TICL_SLIST_insert_data_at_idx(TICL_SLIST_NAME **x,
    TICL_SLIST_T data, uint64_t idx, TiclAllocator allocator)
{
    // TODO
}

TICL_SLIST_LINKAGE
void TICL_SLIST_reverse(TICL_SLIST_NAME **x)
{
    // TODO
}

#endif

#undef TICL_SLIST_init_node
#undef TICL_SLIST_get_node_at_idx
#undef TICL_SLIST_get_data_at_idx
#undef TICL_SLIST_set_at_idx
#undef TICL_SLIST_remove_at_idx
#undef TICL_SLIST_insert_node_at_idx
#undef TICL_SLIST_insert_data_at_idx
#undef TICL_SLIST_push_node_front
#undef TICL_SLIST_push_data_front
#undef TICL_SLIST_push_node_back
#undef TICL_SLIST_push_data_back
#undef TICL_SLIST_pop_front
#undef TICL_SLIST_pop_back
#undef TICL_SLIST_reverse
