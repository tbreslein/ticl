/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>

static uint64_t hash_int(int k) { return (uint64_t)k * 2654435769u; }
#define TICL_HMAP_K int
#define TICL_HMAP_V int
#define TICL_HMAP_HASH hash_int
#include "../include/hashmap.h"

static void print_map(const char *label, const hmap_int_int *m)
{
    printf("%s [len %" PRIu64 ", cap %" PRIu64 "]:", label, m->len, m->_cap);
    // the entries array is plain memory; iterate it directly, skipping
    // empty slots
    for (uint64_t i = 0; i < m->_cap; i++) {
        if (m->_entries[i]._state == TiclHmapSlotOccupied) {
            printf(" %d->%d", m->_entries[i].key, m->_entries[i].value);
        }
    }
    putchar('\n');
}

int main(void)
{
    TiclAllocator a = ticl_allocator_libc_init();

    // {0} is a valid empty map; put allocates the entries array lazily
    hmap_int_int m = {0};

    // put inserts or overwrites; it is the only function that allocates
    // (growing by doubling, rehashing, at load factor 0.7), so it is the
    // only one that can fail
    for (int i = 0; i < 10; i++) {
        TiclAllocResult res = hmap_int_int_put(&m, i, i * i, a);
        if (res.err != TiclAllocError_None) {
            fputs("put failed\n", stderr);
            return 1;
        }
    }
    print_map("after 10 puts: ", &m);

    // get returns a pointer INTO the entries array (nullptr when absent).
    // it is invalidated by any put that grows the map, and by remove
    int *v = hmap_int_int_get(&m, 7);
    printf("get(7):   %d\n", v ? *v : -1);
    printf("get(42):  %s\n", hmap_int_int_get(&m, 42) ? "present" : "null");

    // putting an existing key overwrites its value; len stays the same
    hmap_int_int_put(&m, 7, 777, a);
    printf("get(7) after overwrite: %d\n", *hmap_int_int_get(&m, 7));

    // remove returns whether the key existed; backward-shift deletion keeps
    // the survivors reachable without tombstones
    bool had = hmap_int_int_remove(&m, 3);
    printf("remove(3): %s, remove(3) again: %s\n", had ? "true" : "false",
        hmap_int_int_remove(&m, 3) ? "true" : "false");
    print_map("after remove: ", &m);

    // with the libc allocator, deinit releases the entries array and resets
    // the map to zero-init
    hmap_int_int_deinit(&m, a);
    printf("after deinit:  m._entries == nullptr: %s\n",
        m._entries == nullptr ? "true" : "false");

    return 0;
}
