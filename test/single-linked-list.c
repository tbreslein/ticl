/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include <stdint.h>

#include "../include/allocator.h"
#include "../include/test.h"

#define TICL_SLIST_T int
#include "../include/single-linked-list.h"

// the bump allocator is the primary test allocator, like in test/dynarray.c:
// its fixed buffer lets us force OOM precisely, and its no-op free means
// popped/removed nodes don't need cleanup
#define BUF_SIZE 1024
#define BUMP(a)                                                                \
    TiclAllocatorBump bump;                                                    \
    TiclAllocator a = ticl_allocator_bump_init(&bump, buf, sizeof(buf))

// builds a list of `len` nodes holding the values 1..len in order
static void build_list(slist_int **head, int len, TiclAllocator a)
{
    *head = nullptr;
    for (int i = len; i >= 1; i--) {
        slist_int *node = nullptr;
        TiclAllocResult res = slist_int_init_node(&node, i, a);
        if (res.err != TiclAllocError_None) {
            return;
        }
        node->next = *head;
        *head = node;
    }
}

TICL_TEST_CASE(init_node_sets_data_and_nulls_next)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    slist_int *node = nullptr;
    TiclAllocResult res = slist_int_init_node(&node, 42, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "init succeeds");
    ticl_assert_eq(res.ptr, node, "out ptr is the allocated node");
    ticl_assert_eq(node->data, 42, "data is set");
    ticl_assert_eq(node->next, nullptr, "next is null");
}

TICL_TEST_CASE(init_node_oom_leaves_output_untouched)
{
    static uint8_t buf[8];
    BUMP(a);

    slist_int *node = nullptr;
    TiclAllocResult res = slist_int_init_node(&node, 42, a);
    ticl_assert_eq(res.err, TiclAllocError_OOM, "tiny buffer errors");
    ticl_assert_eq(node, nullptr, "out ptr untouched on error");
}

TICL_TEST_CASE(get_node_at_idx_returns_indexed_nodes)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    slist_int *head = nullptr;
    build_list(&head, 3, a);

    slist_int *n0 = slist_int_get_node_at_idx(head, 0);
    slist_int *n1 = slist_int_get_node_at_idx(head, 1);
    slist_int *n2 = slist_int_get_node_at_idx(head, 2);
    ticl_assert_eq(n0, head, "idx 0 is the head");
    ticl_assert_eq(n1, head->next, "idx 1 is the second node");
    ticl_assert_eq(n2, head->next->next, "idx 2 is the third node");
    ticl_assert_eq(n2->next, nullptr, "idx 2 is the tail");
    // out-of-range access traps via assert, like the dynarray API
}

TICL_TEST_CASE(get_data_at_idx_reads_in_order)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    slist_int *head = nullptr;
    build_list(&head, 3, a);

    ticl_assert_eq(slist_int_get_data_at_idx(head, 0), 1, "first element");
    ticl_assert_eq(slist_int_get_data_at_idx(head, 1), 2, "second element");
    ticl_assert_eq(slist_int_get_data_at_idx(head, 2), 3, "third element");
}

TICL_TEST_CASE(set_at_idx_updates_only_the_target)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    slist_int *head = nullptr;
    build_list(&head, 3, a);

    slist_int_set_at_idx(head, 99, 1);
    ticl_assert_eq(slist_int_get_data_at_idx(head, 0), 1, "prefix unchanged");
    ticl_assert_eq(slist_int_get_data_at_idx(head, 1), 99, "target updated");
    ticl_assert_eq(slist_int_get_data_at_idx(head, 2), 3, "suffix unchanged");
}

TICL_TEST_CASE(pop_front_returns_head_and_advances)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    slist_int *head = nullptr;
    build_list(&head, 3, a);

    slist_int popped = slist_int_pop_front(&head);
    ticl_assert_eq(popped.data, 1, "returns the old head");
    ticl_assert_eq(
        popped.next, nullptr, "returned node is detached from the list");
    ticl_assert_eq(slist_int_get_data_at_idx(head, 0), 2, "head advanced");
    ticl_assert_eq(slist_int_get_data_at_idx(head, 1), 3, "tail intact");
}

TICL_TEST_CASE(pop_front_single_element_empties_list)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    slist_int *head = nullptr;
    build_list(&head, 1, a);

    slist_int popped = slist_int_pop_front(&head);
    ticl_assert_eq(popped.data, 1, "returns the only node");
    ticl_assert_eq(head, nullptr, "list is empty");
}

TICL_TEST_CASE(remove_at_idx_zero_pops_front)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    slist_int *head = nullptr;
    build_list(&head, 3, a);

    slist_int removed = slist_int_remove_at_idx(&head, 0);
    ticl_assert_eq(removed.data, 1, "returns the old head");
    ticl_assert_eq(removed.next, nullptr, "returned node is detached");
    ticl_assert_eq(slist_int_get_data_at_idx(head, 0), 2, "head advanced");
}

TICL_TEST_CASE(remove_at_idx_middle_links_around_target)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    slist_int *head = nullptr;
    build_list(&head, 4, a);

    slist_int removed = slist_int_remove_at_idx(&head, 2);
    ticl_assert_eq(removed.data, 3, "returns the removed node");
    ticl_assert_eq(removed.next, nullptr, "returned node is detached");
    ticl_assert_eq(slist_int_get_data_at_idx(head, 0), 1, "prefix intact");
    ticl_assert_eq(slist_int_get_data_at_idx(head, 1), 2, "prefix intact");
    ticl_assert_eq(
        slist_int_get_data_at_idx(head, 2), 4, "suffix shifted down");
    ticl_assert_eq(slist_int_get_node_at_idx(head, 2)->next, nullptr,
        "former suffix end is the new tail");
}

TICL_TEST_CASE(remove_at_idx_last_updates_tail)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    slist_int *head = nullptr;
    build_list(&head, 3, a);

    slist_int removed = slist_int_remove_at_idx(&head, 2);
    ticl_assert_eq(removed.data, 3, "returns the old tail");
    ticl_assert_eq(slist_int_get_data_at_idx(head, 0), 1, "prefix intact");
    ticl_assert_eq(slist_int_get_data_at_idx(head, 1), 2, "prefix intact");
    ticl_assert_eq(slist_int_get_node_at_idx(head, 1)->next, nullptr,
        "second node is the new tail");
}

TICL_TEST_MAIN()
{
    TICL_RUN_TEST_CASE(init_node_sets_data_and_nulls_next);
    TICL_RUN_TEST_CASE(init_node_oom_leaves_output_untouched);
    TICL_RUN_TEST_CASE(get_node_at_idx_returns_indexed_nodes);
    TICL_RUN_TEST_CASE(get_data_at_idx_reads_in_order);
    TICL_RUN_TEST_CASE(set_at_idx_updates_only_the_target);
    TICL_RUN_TEST_CASE(pop_front_returns_head_and_advances);
    TICL_RUN_TEST_CASE(pop_front_single_element_empties_list);
    TICL_RUN_TEST_CASE(remove_at_idx_zero_pops_front);
    TICL_RUN_TEST_CASE(remove_at_idx_middle_links_around_target);
    TICL_RUN_TEST_CASE(remove_at_idx_last_updates_tail);
}
