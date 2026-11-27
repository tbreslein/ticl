/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>

static uint64_t hash_int(int k) { return (uint64_t)k * 2654435769u; }
#define TICL_HSET_K int
#define TICL_HSET_HASH hash_int
#include "../include/hashset.h"

static void print_set(const char *label, const hset_int *s)
{
    printf("%s [len %" PRIu64 ", cap %" PRIu64 "]:", label, s->len, s->_cap);
    // the entries array is plain memory; iterate it directly, skipping
    // empty slots
    for (uint64_t i = 0; i < s->_cap; i++) {
        if (s->_entries[i]._state == TiclHsetSlotOccupied) {
            printf(" %d", s->_entries[i].key);
        }
    }
    putchar('\n');
}

int main(void)
{
    TiclAllocator a = ticl_allocator_libc_init();

    // {0} is a valid empty set; add allocates the entries array lazily
    hset_int s = {0};

    // add inserts if absent; it is the only function that allocates
    // (growing by doubling, rehashing, at load factor 0.7), so it is the
    // only one that can fail. duplicates are silently dropped
    int inputs[] = {5, 3, 8, 3, 1, 5, 9, 2, 8, 4};
    for (uint64_t i = 0; i < sizeof(inputs) / sizeof(inputs[0]); i++) {
        TiclAllocResult res = hset_int_add(&s, inputs[i], a);
        if (res.err != TiclAllocError_None) {
            fputs("add failed\n", stderr);
            return 1;
        }
    }
    printf("added 10 inputs with duplicates:\n");
    print_set("set:          ", &s);

    // contains is the membership test
    printf("contains(8):  %s\n", hset_int_contains(&s, 8) ? "true" : "false");
    printf("contains(42): %s\n", hset_int_contains(&s, 42) ? "true" : "false");

    // remove returns whether the key existed; backward-shift deletion keeps
    // the survivors reachable without tombstones
    bool had = hset_int_remove(&s, 5);
    printf("remove(5): %s, remove(5) again: %s\n", had ? "true" : "false",
        hset_int_remove(&s, 5) ? "true" : "false");
    print_set("after remove: ", &s);

    // with the libc allocator, deinit releases the entries array and resets
    // the set to zero-init
    hset_int_deinit(&s, a);
    printf("after deinit:  s._entries == nullptr: %s\n",
        s._entries == nullptr ? "true" : "false");

    return 0;
}
