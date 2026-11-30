/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>

#define TICL_IMAP_V int
#include "../include/intmap.h"

static void print_map(const char *label, const imap_int *m)
{
    printf("%s [len %" PRIu64 ", range [%" PRId64 ", %" PRId64 ")]:", label,
        m->len, m->_min_key, m->_min_key + (int64_t)m->_cap);
    // the entries array is plain memory; iterate it directly, skipping
    // empty slots
    for (uint64_t i = 0; i < m->_cap; i++) {
        if (m->_entries[i].state == TiclImapSlotOccupied) {
            printf(" %" PRId64 ":%d", m->_min_key + (int64_t)i,
                m->_entries[i].value);
        }
    }
    putchar('\n');
}

int main(void)
{
    TiclAllocator a = ticl_allocator_libc_init();

    // {0} is a valid empty map; the first put establishes an 8-slot range
    // starting at that key
    imap_int m = {0};

    // put is the only function that allocates, so it is the only one that
    // can fail; it grows the range (reallocating, rebasing downward via
    // memmove) to cover whatever key you hand it
    int64_t keys[] = {-3, 5, -40, 100, 5, -3};
    for (uint64_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
        TiclAllocResult res = imap_int_put(&m, keys[i], (int)i, a);
        if (res.err != TiclAllocError_None) {
            fputs("put failed\n", stderr);
            imap_int_deinit(&m, a);
            return 1;
        }
    }
    printf("6 puts (duplicates overwrite, len only counts live entries):\n");
    print_map("map:          ", &m);

    // get returns a pointer into the entries array (invalidated by any put
    // that grows), nullptr for out-of-range keys and empty slots
    int *v = imap_int_get(&m, 5);
    printf("get(5):       %s%d\n", v ? "" : "nullptr", v ? *v : 0);
    printf("get(0):       %s (in range, but empty)\n",
        imap_int_get(&m, 0) ? "found" : "nullptr");
    printf("get(-41):     %s (out of range)\n",
        imap_int_get(&m, -41) ? "found" : "nullptr");

    // remove clears the slot and returns whether the key existed; the
    // range never shrinks
    bool had = imap_int_remove(&m, 5);
    printf("remove(5): %s, remove(5) again: %s\n", had ? "true" : "false",
        imap_int_remove(&m, 5) ? "true" : "false");
    print_map("after remove: ", &m);

    // when you know the range upfront, init sizes the map once and
    // put_within_bounds never allocates — out-of-range keys return false
    imap_int sized = {0};
    imap_int_init(&sized, -100, 200, a); // covers [-100, 100)
    printf("put_within_bounds(99):  %s\n",
        imap_int_put_within_bounds(&sized, 99, 7) ? "true" : "false");
    printf("put_within_bounds(100): %s (out of range, no growth)\n",
        imap_int_put_within_bounds(&sized, 100, 7) ? "true" : "false");
    imap_int_deinit(&sized, a);

    // with the libc allocator, deinit releases the entries array and
    // resets the map to zero-init
    imap_int_deinit(&m, a);
    printf("after deinit:  m._entries == nullptr: %s\n",
        m._entries == nullptr ? "true" : "false");

    return 0;
}
