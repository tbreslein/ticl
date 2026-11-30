/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>

#include "../include/bitset.h"

static void print_set(const char *label, const TiclBitset *bs)
{
    printf("%s [len %" PRIu64 ", range [%" PRId64 ", %" PRId64 ")]:", label,
        bs->len, bs->min_key, bs->min_key + (int64_t)bs->range_len);
    // the words array is plain memory; iterate it directly, skipping clear
    // bits
    for (uint64_t w = 0; w < bs->_word_count; w++) {
        for (uint64_t b = 0; b < 64; b++) {
            if (bs->words[w] & (1ull << b)) {
                printf(
                    " %" PRId64, bs->_aligned_min_key + (int64_t)(w * 64 + b));
            }
        }
    }
    putchar('\n');
}

int main(void)
{
    TiclAllocator a = ticl_allocator_libc_init();

    // {0} is a valid empty set; the first add allocates lazily and
    // establishes a one-word range at that key
    TiclBitset bs = {0};

    // add is the only function that allocates, so it is the only one that
    // can fail; it grows the storage (upward by realloc, downward by
    // realloc + whole-word memmove) to cover whatever key you hand it, and
    // extends the user range along with it
    int64_t keys[] = {-3, 5, -40, 100, 5, -3};
    for (uint64_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
        TiclAllocResult res = ticl_bitset_add(&bs, keys[i], a);
        if (res.err != TiclAllocError_None) {
            fputs("add failed\n", stderr);
            ticl_bitset_deinit(&bs, a);
            return 1;
        }
    }
    printf("6 adds (duplicates are no-ops, len counts present keys):\n");
    print_set("set:          ", &bs);

    // contains is the membership test
    printf(
        "contains(5):   %s\n", ticl_bitset_contains(&bs, 5) ? "true" : "false");
    printf("contains(0):   %s (in storage range, but absent)\n",
        ticl_bitset_contains(&bs, 0) ? "true" : "false");
    printf("contains(500): %s (out of range)\n",
        ticl_bitset_contains(&bs, 500) ? "true" : "false");

    // remove returns whether the key existed; storage never shrinks
    bool had = ticl_bitset_remove(&bs, 5);
    printf("remove(5): %s, remove(5) again: %s\n", had ? "true" : "false",
        ticl_bitset_remove(&bs, 5) ? "true" : "false");
    print_set("after remove: ", &bs);

    // when you know the range upfront, init sizes the storage once and
    // add_within_bounds never allocates — keys outside the user range
    // return false instead of growing
    TiclBitset sized = {0};
    TiclAllocResult init_res = ticl_bitset_init(&sized, -100, 200, a);
    if (init_res.err != TiclAllocError_None) {
        fputs("init failed\n", stderr);
        return 1;
    } // covers [-100, 100)
    printf("add_within_bounds(99):  %s\n",
        ticl_bitset_add_within_bounds(&sized, 99) ? "true" : "false");
    printf("add_within_bounds(100): %s (out of range, no growth)\n",
        ticl_bitset_add_within_bounds(&sized, 100) ? "true" : "false");
    ticl_bitset_deinit(&sized, a);

    // with the libc allocator, deinit releases the words array and resets
    // the set to zero-init
    ticl_bitset_deinit(&bs, a);
    printf("after deinit:  bs.words == nullptr: %s\n",
        bs.words == nullptr ? "true" : "false");

    return 0;
}
