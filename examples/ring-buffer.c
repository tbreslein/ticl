/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#define _POSIX_C_SOURCE                                                        \
    200809L // before any libc include; ring-buffer.h needs it
// macOS hides MAP_ANONYMOUS when _POSIX_C_SOURCE is set without this
// pi-lens-ignore: no-reserved-identifiers
#define _DARWIN_C_SOURCE
#define TICL_RING_T int
#include "../include/ring-buffer.h"
#include <stdio.h>

int main(void)
{
    // zero-init is a valid empty buffer; first use mmaps lazily
    ringbuf_int rb = {0};

    // deque basics: both ends push and pop in O(1)
    ringbuf_int_push_back(&rb, 2);
    ringbuf_int_push_front(&rb, 1);
    ringbuf_int_push_back(&rb, 3);
    printf("front %d, back %d, len %llu\n", ringbuf_int_peek_front(&rb),
        ringbuf_int_peek_back(&rb), (unsigned long long)rb.len);
    printf("popped front %d, popped back %d\n", ringbuf_int_pop_front(&rb),
        ringbuf_int_pop_back(&rb));

    // --- bulk layer: slices ------------------------------------------------
    // The push/pop API above moves one element at a time. The slice API is
    // the bulk counterpart, and the reason the magic double mapping exists:
    // even when the live data wraps around the end of the backing array,
    // the mirror makes it contiguous, so the buffer can hand you plain
    // {data, len} spans to read from and write to directly. No per-element
    // calls, no temporary copies, no wrap-around handling on your side.
    //
    // Producer flow (writing many elements):
    //   1. reserve() enough space. This is the only call that may grow the
    //      buffer; doing it up front means the slice you get next is
    //      guaranteed to be big enough, and commit() can never fail.
    //   2. write_slice() borrows the free window as one contiguous span:
    //      w.data[0 .. w.len) are slots you may fill.
    //   3. commit(n) publishes the first n slots you filled. Elements are
    //      invisible to readers until committed; committing more than you
    //      filled (or more than the free window) is a bug and traps.
    ringbuf_int_reserve(&rb, 16);
    ringbuf_int_slice w = ringbuf_int_write_slice(&rb);
    uint64_t produced = 8;
    for (uint64_t i = 0; i < produced; i++) {
        w.data[i] = (int)(i * i);
    }
    ringbuf_int_commit(&rb, produced);

    // Consumer flow (reading many elements):
    //   1. read_slice() borrows the live data as one contiguous span,
    //      oldest element first: r.data[0] is what pop_front() would return.
    //   2. process as many elements as you like, up to r.len.
    //   3. consume(n) drops the first n elements from the buffer. Elements
    //      you don't consume stay in the buffer for next time; consuming
    //      more than len is a bug and traps.
    ringbuf_int_slice r = ringbuf_int_read_slice(&rb);
    printf("buffer holds %llu elements:", (unsigned long long)r.len);
    for (uint64_t i = 0; i < r.len; i++) {
        printf(" %d", r.data[i]);
    }
    puts("");
    ringbuf_int_consume(&rb, r.len);

    // Both slices are borrowed views, not copies, and not owned memory:
    // they alias the buffer's live storage and are invalidated by any
    // push/pop/reserve (growth remaps the data). Take a slice, use it,
    // commit or consume right away; never hold on to one.

    ringbuf_int_deinit(&rb);
    return 0;
}
