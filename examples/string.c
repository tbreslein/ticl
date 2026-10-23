/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include "../include/string.h"
#include <inttypes.h>
#include <stdio.h>

int main(void)
{
    // A TiclString wraps a caller-provided buffer. Strings and views are
    // NOT NUL-terminated; printing uses %.*s with the length.
    char buf[32];
    TiclString s = ticl_string_from_c_string(buf, 0, sizeof(buf));

    // concat writes a ++ b into s, truncating at capacity; it returns the
    // number of bytes written
    int written = ticl_string_concat(
        &s, (TiclStringView){"foo", 3}, (TiclStringView){"bar", 3});
    printf("concat: %.*s (%d bytes)\n", (int)s.len, s.data, written);

    // appending to a buffer-backed string never grows it
    written = ticl_string_append_c_str(&s, "baz");
    printf("append: %.*s (%d bytes)\n", (int)s.len, s.data, written);

    // formatted writes replace the contents; the return value is the
    // would-be length, so >= capacity means truncation
    written = ticl_string_printf(&s, "%d + %d = %d", 2, 2, 4);
    printf("printf: %.*s (%d bytes)\n", (int)s.len, s.data, written);

    // a view is a non-owning slice into someone else's memory
    TiclStringView line = {"name,age,city", 13};

    // split_next tokenizes in place; empty interior fields are kept
    printf("split:");
    TiclStringView tok;
    while (ticl_string_view_split_next(&line, &tok, ',')) {
        printf(" [%.*s]", (int)tok.len, tok.data);
    }
    puts("");

    // chop returns the tail after the first delimiter
    TiclStringView kv = {"lang=c", 6};
    TiclStringView value = ticl_string_view_chop(kv, '=');
    printf("chop: %.*s\n", (int)value.len, value.data);

    // trim and substr adjust the view, never the underlying memory
    TiclStringView path = {"/usr/local/", 11};
    TiclStringView dir =
        ticl_string_view_trim_end(path, (TiclStringView){"/", 1});
    TiclStringView base = ticl_string_view_substr(dir, 5, 5);
    printf("trim+substr: %.*s of %.*s\n", (int)base.len, base.data,
        (int)dir.len, dir.data);

    // searching returns an index or -1
    TiclStringView haystack = {"hello world", 11};
    int at =
        ticl_string_view_find_substr(haystack, (TiclStringView){"world", 5});
    printf("find: \"world\" at index %d\n", at);

    // the growing append takes an allocator and owns its memory; an
    // empty string is a valid starting point
    TiclAllocator a = ticl_allocator_libc_init();
    TiclString grown = {nullptr, 0, 0};
    TiclAllocError err =
        ticl_string_append(a, &grown, (TiclStringView){"hello", 5});
    if (err == TiclAllocError_None) {
        err = ticl_string_append(a, &grown, (TiclStringView){", world", 7});
    }
    if (err != TiclAllocError_None) {
        // the first append may already have allocated; don't leak it
        ticl_free_n(a, grown.data, grown.capacity);
        fputs("allocation failed\n", stderr);
        return 1;
    }
    printf("grown: %.*s (capacity %" PRIu64 ")\n", (int)grown.len, grown.data,
        grown.capacity);

    // with the libc allocator, freeing is on you
    ticl_free_n(a, grown.data, grown.capacity);
}
