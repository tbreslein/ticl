/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#define TICL_SLIST_T int
#include "../include/single-linked-list.h"
#include <stdio.h>

static void print_list(const char *label, const slist_int *head)
{
    printf("%s:", label);
    for (const slist_int *node = head; node; node = node->next) {
        printf(" %d", node->data);
    }
    putchar('\n');
}

static void free_list(slist_int **head, TiclAllocator a)
{
    while (*head) {
        ticl_free(a, slist_int_pop_front(head));
    }
}

int main(void)
{
    TiclAllocator a = ticl_allocator_libc_init();

    // nullptr is a valid empty list; the *_data_* functions allocate a node
    // for you and report allocation failure through TiclAllocResult
    slist_int *head = nullptr;
    for (int i = 1; i <= 4; i++) {
        TiclAllocResult res = slist_int_push_data_back(&head, i * 10, a);
        if (res.err != TiclAllocError_None) {
            fputs("push failed\n", stderr);
            free_list(&head, a);
            return 1;
        }
    }
    print_list("after pushes:  ", head);

    // push front is O(1); push back walks the list (no tail pointer kept)
    TiclAllocResult res = slist_int_push_data_front(&head, 5, a);
    if (res.err != TiclAllocError_None) {
        fputs("push failed\n", stderr);
        free_list(&head, a);
        return 1;
    }
    print_list("after front:   ", head);

    // insert places the new node at the index, shifting the rest back
    res = slist_int_insert_data_at_idx(&head, 99, 2, a);
    if (res.err != TiclAllocError_None) {
        fputs("insert failed\n", stderr);
        free_list(&head, a);
        return 1;
    }
    print_list("after insert:  ", head);

    // random access by index walks the list; set works the same way
    printf("at idx 2: %d\n", slist_int_get_data_at_idx(head, 2));
    slist_int_set_at_idx(head, 42, 2);
    print_list("after set:     ", head);

    // pops and remove detach the node and return it; freeing is your job
    slist_int *popped = slist_int_pop_front(&head);
    printf("popped front: %d\n", popped->data);
    ticl_free(a, popped);
    popped = slist_int_pop_back(&head);
    printf("popped back:  %d\n", popped->data);
    ticl_free(a, popped);
    print_list("after pops:    ", head);

    slist_int *removed = slist_int_remove_at_idx(&head, 1);
    printf("removed idx 1: %d\n", removed->data);
    ticl_free(a, removed);
    print_list("after remove:  ", head);

    slist_int_reverse(&head);
    print_list("after reverse: ", head);

    // with the libc allocator, free each remaining node by hand
    free_list(&head, a);
    printf("after cleanup:  head == nullptr: %s\n",
        head == nullptr ? "true" : "false");

    return 0;
}
