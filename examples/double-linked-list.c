/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#define TICL_DLIST_T int
#include "../include/double-linked-list.h"
#include <inttypes.h>
#include <stdio.h>

static void print_list(const char *label, const dlist_int *list)
{
    printf("%s [len %" PRIu64 "]:", label, list->len);
    for (const dlist_int_node *node = list->head; node; node = node->next) {
        printf(" %d", node->data);
    }
    putchar('\n');
}

static void die_on_oom(TiclAllocResult res, dlist_int *list, TiclAllocator a)
{
    if (res.err != TiclAllocError_None) {
        fputs("allocation failed\n", stderr);
        dlist_int_deinit(list, a);
        exit(1);
    }
}

int main(void)
{
    TiclAllocator a = ticl_allocator_libc_init();

    // a zero-initialized struct is a valid empty list
    dlist_int list = {0};
    for (int i = 1; i <= 4; i++) {
        die_on_oom(dlist_int_push_data_back(&list, i * 10, a), &list, a);
    }
    print_list("after pushes:  ", &list);

    // both ends are O(1); the *_data_* variants allocate the node for you
    die_on_oom(dlist_int_push_data_front(&list, 5, a), &list, a);
    print_list("after front:   ", &list);

    // insert places the new node at the index, shifting the rest back
    die_on_oom(dlist_int_insert_data_at_idx(&list, 99, 2, a), &list, a);
    print_list("after insert:  ", &list);

    // indexed access walks from the nearer end; set works the same way
    printf("at idx 2: %d\n", dlist_int_get_data_at_idx(&list, 2));
    dlist_int_set_at_idx(&list, 42, 2);
    print_list("after set:     ", &list);

    // pops and removes detach the node and return it; freeing is your job
    dlist_int_node *popped = dlist_int_pop_front(&list);
    printf("popped front: %d\n", popped->data);
    ticl_free(a, popped);
    popped = dlist_int_pop_back(&list);
    printf("popped back:  %d\n", popped->data);
    ticl_free(a, popped);
    print_list("after pops:    ", &list);

    // remove_node is O(1) when you already hold the node
    dlist_int_node *gone = dlist_int_remove_node(&list, list.tail);
    printf("removed tail: %d\n", gone->data);
    ticl_free(a, gone);
    print_list("after remove:  ", &list);

    dlist_int_reverse(&list);
    print_list("after reverse: ", &list);

    // deinit frees every node and re-zeroes the list
    dlist_int_deinit(&list, a);
    printf("after deinit:   head == nullptr: %s\n",
        list.head == nullptr ? "true" : "false");

    return 0;
}
