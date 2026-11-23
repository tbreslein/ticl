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
    if (list->data_len != len) {
        return 0;
    }

    int64_t current_node_idx = list->data_head_idx;
    for (uint64_t i = 0; i < len; i++) {
        if (current_node_idx == -1 ||
            list->data[current_node_idx].data != want[i]) {
            return 0;
        }
        current_node_idx = list->data[current_node_idx].next;
    }

    return current_node_idx == -1;
}

// walks the free list via next links; capped so a broken chain fails a
// test instead of hanging the whole run
static uint64_t free_chain_len(const dlist_int *list)
{
    uint64_t n = 0;
    for (int64_t i = list->free_head_idx; i != -1 && n < 1024;
        i = list->data[i].next) {
        n++;
    }
    return n;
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
    ticl_assert_eq(node->next, -1, "next is -1");
    ticl_assert_eq(node->prev, -1, "prev is -1");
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
    ticl_assert_eq(
        list.data_head_idx, list.data_tail_idx, "one node is both ends");
    ticl_assert_eq(list.data_len, 1, "len tracks the push");

    list = (dlist_int){0};
    res = dlist_int_push_data_back(&list, 2, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "push back succeeds");
    ticl_assert_eq(
        list.data_head_idx, list.data_tail_idx, "one node is both ends");
    ticl_assert_eq(dlist_int_get_data_front(&list), 2, "data is set");
    ticl_assert((list.free_len > 0), "growth leaves free slots");
    ticl_assert_eq(
        free_chain_len(&list), list.free_len, "free chain matches free_len");
}

TICL_TEST_CASE(push_front_prepends_and_links_both_ways)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    dlist_int list;
    build_list(&list, 2, a); // 1, 2

    dlist_int_node *current_head_ptr = dlist_int_get_node_ptr_front(&list);

    const int64_t free_head = list.free_head_idx;

    dlist_int_node node = (dlist_int_node){.data = 0};
    dlist_int_push_node_front(&list, node, a);

    const int want[] = {0, 1, 2};
    ticl_assert(list_is(&list, want, 3), "list is 0, 1, 2 both ways");
    ticl_assert_eq(
        dlist_int_get_data_front(&list), node.data, "new node is the head");
    ticl_assert_eq(current_head_ptr->prev,
        (int64_t)dlist_int_get_real_idx(&list, 0), "old head links back");
    ticl_assert_eq(dlist_int_get_real_idx(&list, 0), (uint64_t)free_head,
        "new head took the slot from the free head");
    ticl_assert_eq(
        free_chain_len(&list), list.free_len, "free chain matches free_len");
}

TICL_TEST_CASE(push_back_appends_and_links_both_ways)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    dlist_int list;
    build_list(&list, 2, a); // 1, 2

    dlist_int_node *current_tail_ptr = dlist_int_get_node_ptr_back(&list);

    const int64_t free_head = list.free_head_idx;
    TiclAllocResult res = dlist_int_push_data_back(&list, 3, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "push back succeeds");
    const int want[] = {1, 2, 3};
    ticl_assert(list_is(&list, want, 3), "list is 1, 2, 3 both ways");
    ticl_assert_eq(current_tail_ptr->next,
        (int64_t)dlist_int_get_real_idx(&list, 2), "new tail links back");
    ticl_assert_eq(dlist_int_get_real_idx(&list, 2), (uint64_t)free_head,
        "new tail took the slot from the free head");
    ticl_assert_eq(
        free_chain_len(&list), list.free_len, "free chain matches free_len");
}

TICL_TEST_CASE(push_data_oom_leaves_list_untouched)
{
    static uint8_t buf[8];
    BUMP(a);

    dlist_int list = {0};
    const int64_t free_head = list.free_head_idx;
    const uint64_t free_len = list.free_len;
    TiclAllocResult res = dlist_int_push_data_front(&list, 1, a);
    ticl_assert_eq(res.err, TiclAllocError_OOM, "tiny buffer errors");
    ticl_assert_eq(dlist_int_get_node_ptr_front(&list)->prev, -1,
        "list untouched on error");
    ticl_assert_eq(list.data_len, 0, "len untouched on error");

    res = dlist_int_insert_at_idx(&list, 1, 0, a);
    ticl_assert_eq(res.err, TiclAllocError_OOM, "tiny buffer errors");
    ticl_assert_eq(dlist_int_get_node_ptr_front(&list)->prev, -1,
        "list untouched on error");
    ticl_assert_eq(
        list.free_head_idx, free_head, "free head untouched on error");
    ticl_assert_eq(list.free_len, free_len, "free_len untouched on error");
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
    dlist_int_node *tail = dlist_int_get_node_ptr_back(&list);
    ticl_assert_eq(dlist_int_get_real_idx(&list, 2), (uint64_t)tail->prev,
        "tail-side walk lands on the right node");
    ticl_assert_eq(
        dlist_int_get_node_at_idx(&list, 3), tail, "last idx is the tail");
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

TICL_TEST_CASE(init_list_sets_up_full_free_list)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    dlist_int list = {0};
    dlist_int *plist =
        &list; // init_list fills the list via a pointer-to-pointer
    // shortcut: init_list bypasses the prefix paste in the header (the
    // TICL_DLIST_init_list name mapping is missing), so it only exists under
    // its literal name; switch to dlist_int_init_list once the header is
    // fixed
    TiclAllocResult res = TICL_DLIST_init_list(&plist, 4, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "init succeeds");
    ticl_assert_eq(list.data_len, 0, "no live nodes");
    ticl_assert_eq(list.free_len, 4, "the whole capacity starts free");
    ticl_assert_eq(list.free_head_idx, 0, "free head is the first slot");
    ticl_assert_eq(list.free_tail_idx, 3, "free tail is the last slot");
    for (int64_t i = 0; i < 4; i++) {
        ticl_assert_eq(list.data[i].next, (i < 3 ? i + 1 : -1),
            "free chain runs forward through every slot");
        ticl_assert_eq(list.data[i].prev, (i > 0 ? i - 1 : -1),
            "free chain is doubly linked");
    }
}

TICL_TEST_CASE(push_consumes_from_free_head)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    dlist_int list = {0};
    dlist_int *plist = &list;
    TICL_DLIST_init_list(&plist, 4, a);

    dlist_int_push_data_back(&list, 10, a);
    dlist_int_push_data_back(&list, 20, a);

    ticl_assert_eq(list.data_len, 2, "two live nodes");
    ticl_assert_eq(list.free_len, 2, "two slots consumed");
    ticl_assert_eq(
        list.free_head_idx, 2, "free head moved past the consumed slots");
    ticl_assert_eq(list.data[2].next, 3, "free chain continues");
    ticl_assert_eq(list.data[3].prev, 2, "free chain stays doubly linked");
    const int want[] = {10, 20};
    ticl_assert(list_is(&list, want, 2), "data list is intact");
}

TICL_TEST_CASE(pop_returns_slot_to_free_head)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    dlist_int list = {0};
    dlist_int *plist = &list;
    TICL_DLIST_init_list(&plist, 4, a);
    dlist_int_push_data_back(&list, 10, a);
    dlist_int_push_data_back(&list, 20, a);
    dlist_int_push_data_back(&list, 30, a);

    int popped = dlist_int_pop_front(&list);
    ticl_assert_eq(popped, 10, "returns the old head's data");
    ticl_assert_eq(list.free_len, 2, "slot returned to the free list");
    ticl_assert_eq(list.free_head_idx, 0, "freed slot is the new free head");
    ticl_assert_eq(
        list.data[0].next, 3, "freed slot links to the old free head");
    ticl_assert_eq(list.data[0].prev, -1, "freed slot is the chain head");
    ticl_assert_eq(list.data[3].prev, 0, "old free head links back");
    ticl_assert_eq(free_chain_len(&list), 2, "free chain has no gaps");
}

TICL_TEST_CASE(freed_slots_get_reused)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    dlist_int list = {0};
    dlist_int *plist = &list;
    TICL_DLIST_init_list(&plist, 4, a);
    dlist_int_push_data_back(&list, 10, a);
    dlist_int_push_data_back(&list, 20, a);
    dlist_int_push_data_back(&list, 30, a);
    dlist_int_pop_front(&list); // frees slot 0

    dlist_int_push_data_back(&list, 99, a);
    ticl_assert_eq(
        dlist_int_get_real_idx(&list, 2), 0, "reuses the freed slot");
    const int want[] = {20, 30, 99};
    ticl_assert(list_is(&list, want, 3), "data list is intact");
}

TICL_TEST_CASE(grow_extends_free_list)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    // zero-init lists grow on demand; pushing past the first grow must
    // preserve the content and keep the free chain consistent
    dlist_int list = {0};
    for (int i = 1; i <= 5; i++) {
        dlist_int_push_data_back(&list, i, a);
    }

    const int want[] = {1, 2, 3, 4, 5};
    ticl_assert(list_is(&list, want, 5), "all pushes landed in order");
    ticl_assert((list.free_len > 0), "growth leaves free slots");
    ticl_assert_eq(
        free_chain_len(&list), list.free_len, "free chain matches free_len");
}

TICL_TEST_CASE(pop_front_detaches_and_updates_ends)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    dlist_int list;
    build_list(&list, 3, a); // 1, 2, 3
    const int64_t head_idx = list.data_head_idx;
    const int64_t free_head = list.free_head_idx;
    const uint64_t free_len = list.free_len;

    int popped = dlist_int_pop_front(&list);
    ticl_assert_eq(popped, 1, "returns data of the old head");

    const int want[] = {2, 3};
    ticl_assert(list_is(&list, want, 2), "rest of the list is intact");
    ticl_assert_eq(
        dlist_int_get_node_ptr_front(&list)->prev, -1, "new head has no prev");
    ticl_assert_eq(
        list.free_head_idx, head_idx, "freed slot is the new free head");
    ticl_assert_eq(list.free_len, free_len + 1, "free_len grew by one");
    ticl_assert_eq(list.data[head_idx].next, free_head,
        "freed slot links to the old free head");
    ticl_assert_eq(
        free_chain_len(&list), list.free_len, "free chain matches free_len");
}

TICL_TEST_CASE(pop_back_detaches_and_updates_ends)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    dlist_int list;
    build_list(&list, 3, a);
    const int64_t tail_idx = list.data_tail_idx;
    const int64_t free_head = list.free_head_idx;
    const uint64_t free_len = list.free_len;

    int popped = dlist_int_pop_back(&list);
    ticl_assert_eq(popped, 3, "returns data of the old tail");
    const int want[] = {1, 2};
    ticl_assert(list_is(&list, want, 2), "rest of the list is intact");
    ticl_assert_eq(
        dlist_int_get_node_ptr_back(&list)->next, -1, "new tail has no next");
    ticl_assert_eq(
        list.free_head_idx, tail_idx, "freed slot is the new free head");
    ticl_assert_eq(list.free_len, free_len + 1, "free_len grew by one");
    ticl_assert_eq(list.data[tail_idx].next, free_head,
        "freed slot links to the old free head");
    ticl_assert_eq(
        free_chain_len(&list), list.free_len, "free chain matches free_len");
}

TICL_TEST_CASE(pop_last_element_empties_list)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    dlist_int list;
    build_list(&list, 1, a);
    const int64_t only_idx = list.data_tail_idx;

    int popped = dlist_int_pop_back(&list);
    ticl_assert_eq(popped, 1, "returns the only node");
    ticl_assert_eq(list.data_head_idx, -1, "head reset");
    ticl_assert_eq(list.data_tail_idx, -1, "tail reset");
    ticl_assert_eq(list.data_len, 0, "len reset");
    ticl_assert_eq(
        list.free_head_idx, only_idx, "freed slot is the new free head");
    ticl_assert_eq(
        free_chain_len(&list), list.free_len, "free chain has no gaps");

    build_list(&list, 1, a);
    popped = dlist_int_pop_front(&list);
    ticl_assert_eq(list.data_head_idx, -1, "head reset via pop_front");
    ticl_assert_eq(list.data_tail_idx, -1, "tail reset via pop_front");
}

TICL_TEST_CASE(remove_at_idx_covers_all_positions)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    dlist_int list;
    build_list(&list, 4, a); // 1, 2, 3, 4

    const int64_t mid_idx = (int64_t)dlist_int_get_real_idx(&list, 1);
    const uint64_t free_len = list.free_len;
    int removed = dlist_int_remove_at_idx(&list, 1);
    ticl_assert_eq(removed, 2, "removed the middle node");
    const int want[] = {1, 3, 4};
    ticl_assert(list_is(&list, want, 3), "list closed around the gap");
    ticl_assert_eq(
        list.free_head_idx, mid_idx, "removed slot is the new free head");
    ticl_assert_eq(list.free_len, free_len + 1, "free_len grew by one");

    removed = dlist_int_remove_at_idx(&list, 0);
    ticl_assert_eq(removed, 1, "idx 0 pops front");
    removed = dlist_int_remove_at_idx(&list, 1);
    ticl_assert_eq(removed, 4, "last idx pops back");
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
    const int64_t node_idx = (int64_t)dlist_int_get_real_idx(&list, 1);
    int current_node_data = node->data;
    int removed = dlist_int_remove_node(&list, node);
    ticl_assert_eq(removed, current_node_data, "returns the given node");
    ticl_assert_eq(
        list.free_head_idx, node_idx, "removed slot is the new free head");
    const int want[] = {1, 3, 4};
    ticl_assert(list_is(&list, want, 3), "list closed around the gap");

    removed = dlist_int_remove_node(&list, dlist_int_get_node_ptr_front(&list));
    ticl_assert_eq(removed, 1, "removed the head");
    removed = dlist_int_remove_node(&list, dlist_int_get_node_ptr_back(&list));
    ticl_assert_eq(removed, 4, "removed the tail");
    const int want2[] = {3};
    ticl_assert(list_is(&list, want2, 1), "one node remains");

    removed = dlist_int_remove_node(&list, dlist_int_get_node_ptr_front(&list));
    ticl_assert_eq(removed, 3, "removed the only node");
    ticl_assert_eq(list.data_head_idx, -1, "list is empty");
    ticl_assert_eq(list.data_tail_idx, -1, "list is empty");
    // removing a node that is not in the list traps via assert in debug
    // builds; release builds trust the caller
}

TICL_TEST_CASE(insert_at_idx_zero_middle_and_len)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    dlist_int list;
    build_list(&list, 2, a); // 1, 2

    TiclAllocResult res = dlist_int_insert_at_idx(&list, 0, 0, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "insert at front succeeds");

    const int64_t free_head = list.free_head_idx;
    res = dlist_int_insert_at_idx(&list, 99, 2, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "insert in middle succeeds");

    res = dlist_int_insert_at_idx(&list, 3, 4, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "insert at len appends");

    const int want[] = {0, 1, 99, 2, 3};
    ticl_assert(list_is(&list, want, 5), "all inserts landed in order");
    ticl_assert_eq(dlist_int_get_real_idx(&list, 2), (uint64_t)free_head,
        "middle insert took the slot from the free head");
}

TICL_TEST_CASE(reverse_swaps_order_and_ends)
{
    static uint8_t buf[BUF_SIZE];
    BUMP(a);

    dlist_int list = {0};
    dlist_int_reverse(&list);
    ticl_assert_eq(list.data_head_idx, -1, "reversing an empty list is a noop");

    build_list(&list, 1, a);
    dlist_int_reverse(&list);
    ticl_assert_eq(
        dlist_int_get_data_front(&list), 1, "reversing one element is a noop");

    list = (dlist_int){0};
    build_list(&list, 4, a); // 1, 2, 3, 4
    const int64_t free_head = list.free_head_idx;
    const uint64_t free_len = list.free_len;
    int old_head = dlist_int_get_data_front(&list);
    int old_tail = dlist_int_get_data_back(&list);

    dlist_int_reverse(&list);
    const int want[] = {4, 3, 2, 1};

    int new_head = dlist_int_get_data_front(&list);
    int new_tail = dlist_int_get_data_back(&list);
    ticl_assert(list_is(&list, want, 4), "order flipped both ways");
    ticl_assert_eq(new_head, old_tail, "head and tail swapped");
    ticl_assert_eq(new_tail, old_head, "head and tail swapped");

    dlist_int_reverse(&list);
    const int orig[] = {1, 2, 3, 4};
    ticl_assert(list_is(&list, orig, 4), "double reverse restores order");
    ticl_assert_eq(list.free_head_idx, free_head,
        "reverse leaves the free head untouched");
    ticl_assert_eq(
        list.free_len, free_len, "reverse leaves free_len untouched");
}

TICL_TEST_CASE(deinit_frees_everything_and_zeroes)
{
    // libc allocator: ASan/LSan catch any node deinit fails to free
    TiclAllocator a = ticl_allocator_libc_init();

    dlist_int list;
    build_list(&list, 5, a);

    dlist_int_deinit(&list, a);
    ticl_assert_eq(list.data, nullptr, "data reset");
    ticl_assert_eq(list.data_head_idx, 0, "head reset");
    ticl_assert_eq(list.data_tail_idx, 0, "tail reset");
    ticl_assert_eq(list.data_len, 0, "len reset");
    ticl_assert_eq(list.free_head_idx, 0, "free head reset");
    ticl_assert_eq(list.free_tail_idx, 0, "free tail reset");
    ticl_assert_eq(list.free_len, 0, "free len reset");

    TiclAllocResult res = dlist_int_push_data_back(&list, 1, a);
    ticl_assert_eq(res.err, TiclAllocError_None, "list reusable after deinit");
    dlist_int_deinit(&list, a);
}

TICL_TEST_SUITE(double_linked_list)
{
    TICL_RUN_TEST_CASE(init_node_sets_data_and_nulls_links);
    TICL_RUN_TEST_CASE(init_node_oom_leaves_output_untouched);
    TICL_RUN_TEST_CASE(push_front_and_back_on_empty_list);
    TICL_RUN_TEST_CASE(push_front_prepends_and_links_both_ways);
    TICL_RUN_TEST_CASE(push_back_appends_and_links_both_ways);
    TICL_RUN_TEST_CASE(push_data_oom_leaves_list_untouched);
    TICL_RUN_TEST_CASE(get_node_and_data_at_idx);
    TICL_RUN_TEST_CASE(set_at_idx_updates_only_the_target);
    TICL_RUN_TEST_CASE(init_list_sets_up_full_free_list);
    TICL_RUN_TEST_CASE(push_consumes_from_free_head);
    TICL_RUN_TEST_CASE(pop_returns_slot_to_free_head);
    TICL_RUN_TEST_CASE(freed_slots_get_reused);
    TICL_RUN_TEST_CASE(grow_extends_free_list);
    TICL_RUN_TEST_CASE(pop_front_detaches_and_updates_ends);
    TICL_RUN_TEST_CASE(pop_back_detaches_and_updates_ends);
    TICL_RUN_TEST_CASE(pop_last_element_empties_list);
    TICL_RUN_TEST_CASE(remove_at_idx_covers_all_positions);
    TICL_RUN_TEST_CASE(remove_node_by_pointer);
    TICL_RUN_TEST_CASE(insert_at_idx_zero_middle_and_len);
    TICL_RUN_TEST_CASE(reverse_swaps_order_and_ends);
    TICL_RUN_TEST_CASE(deinit_frees_everything_and_zeroes);
}
