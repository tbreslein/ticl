/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include <stdint.h>

#include "../include/allocator.h"
#include "../include/test.h"

#define TICL_DLIST_T int
#include "../include/double-linked-list.h"

// the bump allocator is the primary test allocator, like in
// test/dynarray.c: its fixed buffer lets us force OOM precisely, and its
// no-op free means popped/removed nodes don't need cleanup
#define BUF_SIZE 2048
#define BUMP(a)                                                                \
    TiclAllocatorBump bump;                                                    \
    TiclAllocator a = ticl_allocator_bump_init(&bump, buf, sizeof(buf))

// builds a list holding the values 1..len in order
static void build_list(dlist_int *list, int len, TiclAllocator a)
{
    *list = (dlist_int){0};
    for (int i = 1; i <= len; i++) {
        TiclAllocResult res = dlist_int_push_data_back(list, i, a);
        if (res.err != TiclAllocError_None) {
            return;
        }
    }
}

// walks the list forward and backward, checking order and len
static int list_is(dlist_int *list, const int *want, uint64_t len)
{
    if (list->len != len) {
        return 0;
    }
    dlist_int_node *node = list->head;
    for (uint64_t i = 0; i < len; i++) {
        if (!node || node->data != want[i]) {
            return 0;
        }
        node = node->next;
    }
    if (node != nullptr || list->head->prev != nullptr ||
        list->tail->next != nullptr) {
        return 0;
    }
    node = list->tail;
    for (uint64_t i = len; i-- > 0;) {
        if (!node || node->data != want[i]) {
            return 0;
        }
        node = node->prev;
    }
    return node == nullptr;
}

TICL_TEST_CASE(init_node_sets_data_and_nulls_links)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    dlist_int_node *node = nullptr;
    TiclAllocResult res = dlist_int_init_node(&node, 42, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "init succeeds");
    ticl_assert_eq(res.ptr, node, "out ptr is the allocated node");
    ticl_assert_eq(node->data, 42, "data is set");
    ticl_assert_eq(node->next, nullptr, "next is null");
    ticl_assert_eq(node->prev, nullptr, "prev is null");
}

TICL_TEST_CASE(init_node_oom_leaves_output_untouched)
{
    static uint8_t buf[8];
    BUMP(a);

    dlist_int_node *node = nullptr;
    TiclAllocResult res = dlist_int_init_node(&node, 42, a);
    ticl_assert_eq(res.err, TiclAllocError_OOM, "tiny buffer errors");
    ticl_assert_eq(node, nullptr, "out ptr untouched on error");
}

TICL_TEST_CASE(push_front_and_back_on_empty_list)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    dlist_int list = {0};
    TiclAllocResult res = dlist_int_push_data_front(&list, 1, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "push front succeeds");
    ticl_assert_eq(list.head, list.tail, "one node is both ends");
    ticl_assert_eq(list.len, 1, "len tracks the push");

    list = (dlist_int){0};
    res = dlist_int_push_data_back(&list, 2, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "push back succeeds");
    ticl_assert_eq(list.head, list.tail, "one node is both ends");
    ticl_assert_eq(list.head->data, 2, "data is set");
}

TICL_TEST_CASE(push_front_prepends_and_links_both_ways)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    dlist_int list;
    build_list(&list, 2, a); // 1, 2

    dlist_int_node *node = nullptr;
    TiclAllocResult res = dlist_int_init_node(&node, 0, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "setup: node alloc succeeds");
    dlist_int_push_node_front(&list, node);

    const int want[] = {0, 1, 2};
    ticl_assert(list_is(&list, want, 3), "list is 0, 1, 2 both ways");
    ticl_assert_eq(list.head, node, "new node is the head");
    ticl_assert_eq(list.head->next->prev, node, "old head links back");
}

TICL_TEST_CASE(push_back_appends_and_links_both_ways)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    dlist_int list;
    build_list(&list, 2, a); // 1, 2

    TiclAllocResult res = dlist_int_push_data_back(&list, 3, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "push back succeeds");
    const int want[] = {1, 2, 3};
    ticl_assert(list_is(&list, want, 3), "list is 1, 2, 3 both ways");
    ticl_assert_eq(list.tail->prev->data, 2, "new tail links back");
}

TICL_TEST_CASE(push_data_oom_leaves_list_untouched)
{
    static uint8_t buf[8];
    BUMP(a);

    dlist_int list = {0};
    TiclAllocResult res = dlist_int_push_data_front(&list, 1, a);
    ticl_assert_eq(res.err, TiclAllocError_OOM, "tiny buffer errors");
    ticl_assert_eq(list.head, nullptr, "list untouched on error");
    ticl_assert_eq(list.len, 0, "len untouched on error");

    res = dlist_int_insert_data_at_idx(&list, 1, 0, a);
    ticl_assert_eq(res.err, TiclAllocError_OOM, "tiny buffer errors");
    ticl_assert_eq(list.head, nullptr, "list untouched on error");
}

TICL_TEST_CASE(get_node_and_data_at_idx)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    dlist_int list;
    build_list(&list, 4, a); // 1, 2, 3, 4

    ticl_assert_eq(dlist_int_get_data_at_idx(&list, 0), 1, "first element");
    ticl_assert_eq(dlist_int_get_data_at_idx(&list, 3), 4, "last element");
    // idx 2, 3 walk backward from the tail; the result must be the same
    ticl_assert_eq(dlist_int_get_node_at_idx(&list, 2), list.tail->prev,
        "tail-side walk lands on the right node");
    ticl_assert_eq(
        dlist_int_get_node_at_idx(&list, 3), list.tail, "last idx is the tail");
    // out-of-range indices trap via assert
}

TICL_TEST_CASE(set_at_idx_updates_only_the_target)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    dlist_int list;
    build_list(&list, 3, a);

    dlist_int_set_at_idx(&list, 99, 1);
    const int want[] = {1, 99, 3};
    ticl_assert(list_is(&list, want, 3), "only the target changed");
}

TICL_TEST_CASE(pop_front_detaches_and_updates_ends)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    dlist_int list;
    build_list(&list, 3, a); // 1, 2, 3

    dlist_int_node *popped = dlist_int_pop_front(&list);
    ticl_assert_eq(popped->data, 1, "returns the old head");
    ticl_assert_eq(popped->next, nullptr, "detached node has no links");
    ticl_assert_eq(popped->prev, nullptr, "detached node has no links");
    const int want[] = {2, 3};
    ticl_assert(list_is(&list, want, 2), "rest of the list is intact");
    ticl_assert_eq(list.head->prev, nullptr, "new head has no prev");
}

TICL_TEST_CASE(pop_back_detaches_and_updates_ends)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    dlist_int list;
    build_list(&list, 3, a);

    dlist_int_node *popped = dlist_int_pop_back(&list);
    ticl_assert_eq(popped->data, 3, "returns the old tail");
    ticl_assert_eq(popped->prev, nullptr, "detached node has no links");
    const int want[] = {1, 2};
    ticl_assert(list_is(&list, want, 2), "rest of the list is intact");
    ticl_assert_eq(list.tail->next, nullptr, "new tail has no next");
}

TICL_TEST_CASE(pop_last_element_empties_list)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    dlist_int list;
    build_list(&list, 1, a);

    dlist_int_node *popped = dlist_int_pop_back(&list);
    ticl_assert_eq(popped->data, 1, "returns the only node");
    ticl_assert_eq(list.head, nullptr, "head reset");
    ticl_assert_eq(list.tail, nullptr, "tail reset");
    ticl_assert_eq(list.len, 0, "len reset");

    build_list(&list, 1, a);
    popped = dlist_int_pop_front(&list);
    ticl_assert_eq(list.head, nullptr, "head reset via pop_front");
    ticl_assert_eq(list.tail, nullptr, "tail reset via pop_front");
}

TICL_TEST_CASE(remove_at_idx_covers_all_positions)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    dlist_int list;
    build_list(&list, 4, a); // 1, 2, 3, 4

    dlist_int_node *removed = dlist_int_remove_at_idx(&list, 1);
    ticl_assert_eq(removed->data, 2, "removed the middle node");
    ticl_assert_eq(removed->next, nullptr, "detached node has no links");
    const int want[] = {1, 3, 4};
    ticl_assert(list_is(&list, want, 3), "list closed around the gap");

    removed = dlist_int_remove_at_idx(&list, 0);
    ticl_assert_eq(removed->data, 1, "idx 0 pops front");
    removed = dlist_int_remove_at_idx(&list, 1);
    ticl_assert_eq(removed->data, 4, "last idx pops back");
    const int want2[] = {3};
    ticl_assert(list_is(&list, want2, 1), "one node remains");
}

TICL_TEST_CASE(remove_node_by_pointer)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    dlist_int list;
    build_list(&list, 4, a); // 1, 2, 3, 4

    // middle: O(1), no index needed
    dlist_int_node *node = dlist_int_get_node_at_idx(&list, 1);
    dlist_int_node *removed = dlist_int_remove_node(&list, node);
    ticl_assert_eq(removed, node, "returns the given node");
    const int want[] = {1, 3, 4};
    ticl_assert(list_is(&list, want, 3), "list closed around the gap");

    removed = dlist_int_remove_node(&list, list.head);
    ticl_assert_eq(removed->data, 1, "removed the head");
    removed = dlist_int_remove_node(&list, list.tail);
    ticl_assert_eq(removed->data, 4, "removed the tail");
    const int want2[] = {3};
    ticl_assert(list_is(&list, want2, 1), "one node remains");

    removed = dlist_int_remove_node(&list, list.head);
    ticl_assert_eq(removed->data, 3, "removed the only node");
    ticl_assert_eq(list.head, nullptr, "list is empty");
    ticl_assert_eq(list.tail, nullptr, "list is empty");
    // removing a node that is not in the list traps via assert in debug
    // builds; release builds trust the caller
}

TICL_TEST_CASE(insert_at_idx_zero_middle_and_len)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    dlist_int list;
    build_list(&list, 2, a); // 1, 2

    TiclAllocResult res = dlist_int_insert_data_at_idx(&list, 0, 0, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "insert at front succeeds");
    res = dlist_int_insert_data_at_idx(&list, 99, 2, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "insert in middle succeeds");
    res = dlist_int_insert_data_at_idx(&list, 3, 4, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "insert at len appends");

    const int want[] = {0, 1, 99, 2, 3};
    ticl_assert(list_is(&list, want, 5), "all inserts landed in order");
}

TICL_TEST_CASE(reverse_swaps_order_and_ends)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    dlist_int list = {0};
    dlist_int_reverse(&list);
    ticl_assert_eq(list.head, nullptr, "reversing an empty list is a noop");

    build_list(&list, 1, a);
    dlist_int_reverse(&list);
    ticl_assert_eq(list.head->data, 1, "reversing one element is a noop");

    list = (dlist_int){0};
    build_list(&list, 4, a); // 1, 2, 3, 4
    dlist_int_node *old_head = list.head;
    dlist_int_node *old_tail = list.tail;
    dlist_int_reverse(&list);
    const int want[] = {4, 3, 2, 1};
    ticl_assert(list_is(&list, want, 4), "order flipped both ways");
    ticl_assert_eq(list.head, old_tail, "head and tail swapped");
    ticl_assert_eq(list.tail, old_head, "head and tail swapped");

    dlist_int_reverse(&list);
    const int orig[] = {1, 2, 3, 4};
    ticl_assert(list_is(&list, orig, 4), "double reverse restores order");
}

TICL_TEST_CASE(deinit_frees_everything_and_zeroes)
{
    // libc allocator: ASan/LSan catch any node deinit fails to free
    TiclAllocator a = ticl_allocator_libc_init();

    dlist_int list;
    build_list(&list, 5, a);

    dlist_int_deinit(&list, a);
    ticl_assert_eq(list.head, nullptr, "head reset");
    ticl_assert_eq(list.tail, nullptr, "tail reset");
    ticl_assert_eq(list.len, 0, "len reset");

    TiclAllocResult res = dlist_int_push_data_back(&list, 1, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "list reusable after deinit");
    dlist_int_deinit(&list, a);
}

TICL_TEST_MAIN()
{
    TICL_RUN_TEST_CASE(init_node_sets_data_and_nulls_links);
    TICL_RUN_TEST_CASE(init_node_oom_leaves_output_untouched);
    TICL_RUN_TEST_CASE(push_front_and_back_on_empty_list);
    TICL_RUN_TEST_CASE(push_front_prepends_and_links_both_ways);
    TICL_RUN_TEST_CASE(push_back_appends_and_links_both_ways);
    TICL_RUN_TEST_CASE(push_data_oom_leaves_list_untouched);
    TICL_RUN_TEST_CASE(get_node_and_data_at_idx);
    TICL_RUN_TEST_CASE(set_at_idx_updates_only_the_target);
    TICL_RUN_TEST_CASE(pop_front_detaches_and_updates_ends);
    TICL_RUN_TEST_CASE(pop_back_detaches_and_updates_ends);
    TICL_RUN_TEST_CASE(pop_last_element_empties_list);
    TICL_RUN_TEST_CASE(remove_at_idx_covers_all_positions);
    TICL_RUN_TEST_CASE(remove_node_by_pointer);
    TICL_RUN_TEST_CASE(insert_at_idx_zero_middle_and_len);
    TICL_RUN_TEST_CASE(reverse_swaps_order_and_ends);
    TICL_RUN_TEST_CASE(deinit_frees_everything_and_zeroes);
}
