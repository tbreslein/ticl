#include <string.h>

#include "../include/string.h"
#include "../include/test.h"

// memcmp-based equality, since ticl strings/views are not NUL-terminated
static int view_streq(TiclStringView v, const char *s)
{
    size_t slen = strlen(s);
    return v.len == slen && memcmp(v.data, s, slen) == 0;
}

TICL_TEST_CASE(string_from_c_string)
{
    static char buf[16] = "hello";
    TiclString s = ticl_string_from_c_string(buf, 5, sizeof(buf));

    ticl_assert_eq(s.data, buf, "data points at the buffer");
    ticl_assert_eq(s.len, 5, "len is taken as given");
    ticl_assert_eq(s.capacity, sizeof(buf), "capacity is taken as given");
}

TICL_TEST_CASE(view_from_string_basic)
{
    static char buf[16] = "hello world";
    TiclString s = ticl_string_from_c_string(buf, 11, sizeof(buf));

    TiclStringView head = ticl_string_view_from_string(&s, 0, 5);
    ticl_assert_eq(head.len, 5, "head view has requested len");
    ticl_assert(view_streq(head, "hello"), "head view contents");

    TiclStringView tail = ticl_string_view_from_string(&s, 6, 5);
    ticl_assert_eq(tail.len, 5, "tail view has requested len");
    ticl_assert(view_streq(tail, "world"), "tail view contents");
}

TICL_TEST_CASE(view_from_string_clamps_len)
{
    static char buf[16] = "hello world";
    TiclString s = ticl_string_from_c_string(buf, 11, sizeof(buf));

    TiclStringView v = ticl_string_view_from_string(&s, 6, 100);
    ticl_assert_eq(v.len, 5, "len is clamped to the end of the string");
    ticl_assert(view_streq(v, "world"), "clamped view contents");
}

TICL_TEST_CASE(view_from_string_offset_out_of_range)
{
    static char buf[16] = "hello";
    TiclString s = ticl_string_from_c_string(buf, 5, sizeof(buf));

    TiclStringView at_end = ticl_string_view_from_string(&s, 5, 3);
    ticl_assert_eq(at_end.len, 0, "offset == len yields an empty view");

    TiclStringView past_end = ticl_string_view_from_string(&s, 50, 3);
    ticl_assert_eq(past_end.len, 0, "offset > len yields an empty view");
}

TICL_TEST_CASE(view_from_c_string_basic)
{
    static char buf[16] = "hello";

    TiclStringView full = ticl_string_view_from_c_string(buf, sizeof(buf));
    ticl_assert_eq(full.len, 5, "len is clamped at the NUL");
    ticl_assert(view_streq(full, "hello"), "full view contents");

    TiclStringView clamped = ticl_string_view_from_c_string(buf, 3);
    ticl_assert_eq(clamped.len, 3, "len is clamped at maxlen");
    ticl_assert(view_streq(clamped, "hel"), "clamped view contents");

    TiclStringView past_nul = ticl_string_view_from_c_string(buf + 10, 5);
    ticl_assert_eq(
        past_nul.len, 0, "starting past the NUL yields an empty view");
}

TICL_TEST_CASE(concat_fits)
{
    static char buf[16];
    TiclString res = ticl_string_from_c_string(buf, 0, sizeof(buf));
    TiclStringView a = {"foo", 3};
    TiclStringView b = {"bar", 3};

    int written = ticl_string_concat(&res, a, b);
    ticl_assert_eq(written, 6, "returns the number of bytes written");
    ticl_assert_eq(res.len, 6, "res len is updated");
    ticl_assert_eq(memcmp(res.data, "foobar", 6), 0, "concatenated contents");
}

TICL_TEST_CASE(concat_exact_fit)
{
    static char buf[6];
    TiclString res = ticl_string_from_c_string(buf, 0, sizeof(buf));
    TiclStringView a = {"foo", 3};
    TiclStringView b = {"bar", 3};

    int written = ticl_string_concat(&res, a, b);
    ticl_assert_eq(written, 6, "exact fit writes everything");
    ticl_assert_eq(res.len, 6, "res len is updated");
    ticl_assert_eq(memcmp(res.data, "foobar", 6), 0, "concatenated contents");
}

TICL_TEST_CASE(concat_truncates_b)
{
    static char buf[4];
    TiclString res = ticl_string_from_c_string(buf, 0, sizeof(buf));
    TiclStringView a = {"foo", 3};
    TiclStringView b = {"bar", 3};

    int written = ticl_string_concat(&res, a, b);
    ticl_assert_eq(written, 4, "returns total bytes written, not just b's");
    ticl_assert_eq(res.len, 4, "res len is clamped to capacity");
    ticl_assert_eq(memcmp(res.data, "foob", 4), 0, "b is truncated");
}

TICL_TEST_CASE(concat_truncates_a)
{
    static char buf[2];
    TiclString res = ticl_string_from_c_string(buf, 0, sizeof(buf));
    TiclStringView a = {"foo", 3};
    TiclStringView b = {"bar", 3};

    int written = ticl_string_concat(&res, a, b);
    ticl_assert_eq(written, 2, "returns the number of bytes written");
    ticl_assert_eq(res.len, 2, "res len is clamped to capacity");
    ticl_assert_eq(memcmp(res.data, "fo", 2), 0, "only a's prefix fits");
}

TICL_TEST_CASE(append_within_capacity_fits)
{
    static char buf[16] = "foo";
    TiclString res = ticl_string_from_c_string(buf, 3, sizeof(buf));
    TiclStringView a = {"bar", 3};

    int written = ticl_string_append_within_capacity(&res, a);
    ticl_assert_eq(written, 3, "returns the number of bytes appended");
    ticl_assert_eq(res.len, 6, "res len advances");
    ticl_assert_eq(memcmp(res.data, "foobar", 6), 0, "appended contents");
}

TICL_TEST_CASE(append_within_capacity_truncates)
{
    static char buf[5] = "foo";
    TiclString res = ticl_string_from_c_string(buf, 3, sizeof(buf));
    TiclStringView a = {"bar", 3};

    int written = ticl_string_append_within_capacity(&res, a);
    ticl_assert_eq(written, 2, "returns only the bytes that fit");
    ticl_assert_eq(res.len, 5, "res len is clamped to capacity");
    ticl_assert_eq(memcmp(res.data, "fooba", 5), 0, "a is truncated");
}

TICL_TEST_CASE(append_within_capacity_full)
{
    static char buf[4] = "foo";
    TiclString res = ticl_string_from_c_string(buf, 3, 3);
    TiclStringView a = {"bar", 3};

    int written = ticl_string_append_within_capacity(&res, a);
    ticl_assert_eq(written, 0, "nothing fits in a full string");
    ticl_assert_eq(res.len, 3, "res len is unchanged");
    ticl_assert_eq(memcmp(res.data, "foo", 3), 0, "contents are unchanged");
}

TICL_TEST_CASE(view_cmp)
{
    TiclStringView abc = {"abc", 3};
    TiclStringView abd = {"abd", 3};

    ticl_assert_eq(ticl_string_view_cmp(abc, abc), 0, "equal views compare 0");
    ticl_assert_lt(ticl_string_view_cmp(abc, abd), 0, "content decides order");
    ticl_assert_gt(ticl_string_view_cmp(abd, abc), 0, "cmp is antisymmetric");

    // lexicographic order: content wins over length
    TiclStringView b = {"b", 1};
    TiclStringView aa = {"aa", 2};
    ticl_assert_gt(ticl_string_view_cmp(b, aa), 0, "\"b\" > \"aa\"");

    TiclStringView ab = {"ab", 2};
    ticl_assert_lt(
        ticl_string_view_cmp(ab, abc), 0, "shorter prefix sorts first");
}

TICL_TEST_CASE(view_find_char)
{
    TiclStringView s = {"hello", 5};

    ticl_assert_eq(ticl_string_view_find_char(s, 'l'), 2, "finds first hit");
    ticl_assert_eq(
        ticl_string_view_find_char(s, 'z'), -1, "missing char gives -1");
}

TICL_TEST_CASE(view_find_substr)
{
    TiclStringView s = {"hello world", 11};

    TiclStringView world = {"world", 5};
    ticl_assert_eq(
        ticl_string_view_find_substr(s, world), 6, "finds substring");

    TiclStringView lo = {"lo", 2};
    ticl_assert_eq(
        ticl_string_view_find_substr(s, lo), 3, "finds mid-string hit");

    // match starting at the last possible position
    TiclStringView rld = {"rld", 3};
    ticl_assert_eq(
        ticl_string_view_find_substr(s, rld), 8, "finds hit at the tail");

    // needle exactly as long as the haystack
    ticl_assert_eq(
        ticl_string_view_find_substr(s, s), 0, "exact full-length match");

    TiclStringView too_long = {"hello world!", 12};
    ticl_assert_eq(ticl_string_view_find_substr(s, too_long), -1,
        "needle longer than haystack gives -1");

    TiclStringView absent = {"xyz", 3};
    ticl_assert_eq(
        ticl_string_view_find_substr(s, absent), -1, "miss gives -1");
}

TICL_TEST_CASE(view_starts_ends_with)
{
    TiclStringView s = {"hello", 5};
    TiclStringView hel = {"hel", 3};
    TiclStringView llo = {"llo", 3};
    TiclStringView empty = {"", 0};
    TiclStringView too_long = {"hello!", 6};

    ticl_assert(ticl_string_view_starts_with(s, hel), "starts_with hit");
    ticl_assert(!ticl_string_view_starts_with(s, llo), "starts_with miss");
    ticl_assert(
        !ticl_string_view_starts_with(s, too_long), "longer prefix is a miss");
    ticl_assert(
        ticl_string_view_starts_with(s, empty), "empty prefix always hits");

    ticl_assert(ticl_string_view_ends_with(s, llo), "ends_with hit");
    ticl_assert(!ticl_string_view_ends_with(s, hel), "ends_with miss");
    ticl_assert(
        !ticl_string_view_ends_with(s, too_long), "longer suffix is a miss");
    ticl_assert(
        ticl_string_view_ends_with(s, empty), "empty suffix always hits");
}

TICL_TEST_CASE(view_trim_start)
{
    TiclStringView s = {"prefix_body", 11};
    TiclStringView prefix = {"prefix_", 7};

    TiclStringView trimmed = ticl_string_view_trim_start(s, prefix);
    ticl_assert(view_streq(trimmed, "body"), "prefix is removed");

    TiclStringView unchanged =
        ticl_string_view_trim_start(s, (TiclStringView){"nope", 4});
    ticl_assert(view_streq(unchanged, "prefix_body"),
        "missing prefix leaves the view unchanged");
}

TICL_TEST_CASE(view_trim_end)
{
    TiclStringView s = {"body.txt", 8};
    TiclStringView suffix = {".txt", 4};

    TiclStringView trimmed = ticl_string_view_trim_end(s, suffix);
    ticl_assert(view_streq(trimmed, "body"), "suffix is removed");

    TiclStringView unchanged =
        ticl_string_view_trim_end(s, (TiclStringView){".md", 3});
    ticl_assert(view_streq(unchanged, "body.txt"),
        "missing suffix leaves the view unchanged");
}

TICL_TEST_CASE(view_substr)
{
    TiclStringView s = {"hello", 5};

    TiclStringView mid = ticl_string_view_substr(s, 1, 3);
    ticl_assert(view_streq(mid, "ell"), "middle slice");

    TiclStringView clamped = ticl_string_view_substr(s, 3, 10);
    ticl_assert_eq(clamped.len, 2, "len is clamped to the view end");
    ticl_assert(view_streq(clamped, "lo"), "clamped slice contents");

    TiclStringView at_end = ticl_string_view_substr(s, 5, 2);
    ticl_assert_eq(at_end.len, 0, "offset == len yields an empty view");

    TiclStringView past_end = ticl_string_view_substr(s, 50, 2);
    ticl_assert_eq(past_end.len, 0, "offset > len yields an empty view");
}

TICL_TEST_CASE(view_chop)
{
    TiclStringView kv = {"key=value", 9};
    TiclStringView value = ticl_string_view_chop(kv, '=');
    ticl_assert(view_streq(value, "value"), "chop returns the tail");

    TiclStringView first = ticl_string_view_chop(kv, 'k');
    ticl_assert(
        view_streq(first, "ey=value"), "delimiter at the start is skipped too");

    TiclStringView absent = ticl_string_view_chop(kv, '!');
    ticl_assert_eq(absent.len, 0, "missing delimiter yields an empty view");
}

TICL_TEST_CASE(view_split_next)
{
    TiclStringView rest = {"a,bb,c", 6};
    TiclStringView tok;

    ticl_assert(ticl_string_view_split_next(&rest, &tok, ','), "first token");
    ticl_assert(view_streq(tok, "a"), "first token contents");

    ticl_assert(ticl_string_view_split_next(&rest, &tok, ','), "second token");
    ticl_assert(view_streq(tok, "bb"), "second token contents");

    ticl_assert(ticl_string_view_split_next(&rest, &tok, ','), "last token");
    ticl_assert(view_streq(tok, "c"), "last token contents");

    ticl_assert(
        !ticl_string_view_split_next(&rest, &tok, ','), "iteration ends");

    // empty interior fields are kept
    rest = (TiclStringView){"a,,b", 4};
    ticl_string_view_split_next(&rest, &tok, ',');
    ticl_assert(ticl_string_view_split_next(&rest, &tok, ','), "empty token");
    ticl_assert_eq(tok.len, 0, "empty token has len 0");

    // no delimiter: one token, then done
    rest = (TiclStringView){"abc", 3};
    ticl_assert(ticl_string_view_split_next(&rest, &tok, ','), "whole view");
    ticl_assert(view_streq(tok, "abc"), "whole view contents");
    ticl_assert(!ticl_string_view_split_next(&rest, &tok, ','), "then done");
}

TICL_TEST_CASE(string_printf_fits)
{
    static char buf[16];
    TiclString res = ticl_string_from_c_string(buf, 0, sizeof(buf));

    int needed = ticl_string_printf(&res, "%s=%d", "x", 42);
    ticl_assert_eq(needed, 4, "returns the would-be length");
    ticl_assert_eq(res.len, 4, "res len is set");
    ticl_assert_streq(res.data, "x=42", "formatted contents");
}

TICL_TEST_CASE(string_printf_truncates)
{
    static char buf[4];
    TiclString res = ticl_string_from_c_string(buf, 0, sizeof(buf));

    int needed = ticl_string_printf(&res, "%s=%d", "x", 42);
    ticl_assert_eq(needed, 4, "return value reports truncation");
    ticl_assert_eq(res.len, 3, "len leaves room for the NUL");
    ticl_assert_streq(res.data, "x=4", "truncated contents stay terminated");
}

TICL_TEST_CASE(append_char)
{
    static char buf[4] = "ab";
    TiclString res = ticl_string_from_c_string(buf, 2, sizeof(buf));

    ticl_assert_eq(ticl_string_append_char(&res, 'c'), 1, "append succeeds");
    ticl_assert_eq(res.len, 3, "len advances");
    ticl_assert_eq(memcmp(res.data, "abc", 3), 0, "appended contents");

    ticl_assert_eq(
        ticl_string_append_char(&res, 'd'), 1, "append up to capacity");
    ticl_assert_eq(
        ticl_string_append_char(&res, 'e'), 0, "full string refuses");
    ticl_assert_eq(res.len, 4, "len stays at capacity");
    ticl_assert_eq(memcmp(res.data, "abcd", 4), 0, "contents unchanged");
}

TICL_TEST_CASE(append_c_str)
{
    static char buf[16] = "foo";
    TiclString res = ticl_string_from_c_string(buf, 3, sizeof(buf));

    int written = ticl_string_append_c_str(&res, "bar");
    ticl_assert_eq(written, 3, "returns bytes appended");
    ticl_assert_eq(res.len, 6, "len advances");
    ticl_assert_eq(memcmp(res.data, "foobar", 6), 0, "appended contents");

    static char small[5] = "foo";
    TiclString tight = ticl_string_from_c_string(small, 3, sizeof(small));
    written = ticl_string_append_c_str(&tight, "bar");
    ticl_assert_eq(written, 2, "truncates at capacity");
    ticl_assert_eq(memcmp(tight.data, "fooba", 5), 0, "truncated contents");
}

TICL_TEST_CASE(append_grows_from_empty)
{
    TiclAllocator a = ticl_allocator_libc_init();
    TiclString s = {nullptr, 0, 0};

    TiclAllocError err =
        ticl_string_append(a, &s, (TiclStringView){"hello", 5});
    ticl_assert_eq(err, TiclAllocError_None, "append succeeds");
    ticl_assert_eq(s.len, 5, "len is set");
    ticl_assert_geq(s.capacity, 5, "capacity grew to fit");
    ticl_assert(view_streq((TiclStringView){s.data, s.len}, "hello"),
        "appended contents");

    ticl_free_n(a, s.data, s.capacity);
}

TICL_TEST_CASE(append_grows_and_preserves)
{
    TiclAllocator a = ticl_allocator_libc_init();
    TiclString s = {nullptr, 0, 0};

    TiclAllocError err = ticl_string_append(a, &s, (TiclStringView){"foo", 3});
    ticl_assert_eq(err, TiclAllocError_None, "first append succeeds");
    err = ticl_string_append(a, &s, (TiclStringView){"bar", 3});
    ticl_assert_eq(err, TiclAllocError_None, "second append succeeds");
    err = ticl_string_append(a, &s, (TiclStringView){"bazbaz", 6});
    ticl_assert_eq(err, TiclAllocError_None, "third append succeeds");

    ticl_assert_eq(s.len, 12, "len accumulates across appends");
    ticl_assert(view_streq((TiclStringView){s.data, s.len}, "foobarbazbaz"),
        "old contents survive growth");

    ticl_free_n(a, s.data, s.capacity);
}

TICL_TEST_CASE(append_oom_leaves_string_unchanged)
{
    static uint8_t buf[8];
    TiclAllocatorBump state;
    TiclAllocator a = ticl_allocator_bump_init(&state, buf, sizeof(buf));

    TiclString s = {nullptr, 0, 0};
    TiclAllocError err =
        ticl_string_append(a, &s, (TiclStringView){"hello", 5});
    ticl_assert_eq(err, TiclAllocError_None, "first append fits");

    char *old_data = s.data;
    err = ticl_string_append(a, &s, (TiclStringView){"world", 5});
    ticl_assert_eq(err, TiclAllocError_OOM, "growth past the buffer fails");
    ticl_assert_eq(s.len, 5, "len is unchanged on error");
    ticl_assert_eq(s.data, old_data, "data is unchanged on error");
    ticl_assert(view_streq((TiclStringView){s.data, s.len}, "hello"),
        "contents are unchanged on error");
}

TICL_TEST_CASE(append_grows_across_arena_nodes)
{
    TiclAllocatorArena arena;
    TiclAllocator a = ticl_allocator_arena_init(&arena, 64);

    TiclString s = {nullptr, 0, 0};
    // 10 x 10 chars outgrows the initial 64-byte node
    for (int i = 0; i < 10; i++) {
        TiclAllocError err =
            ticl_string_append(a, &s, (TiclStringView){"0123456789", 10});
        ticl_assert_eq(err, TiclAllocError_None, "append succeeds");
    }

    ticl_assert_eq(s.len, 100, "len accumulates across node growth");
    int ok = 1;
    for (size_t i = 0; i < s.len; i++) {
        ok = ok && s.data[i] == (char)('0' + i % 10);
    }
    ticl_assert(ok, "contents survive growth across arena nodes");

    ticl_allocator_arena_deinit(&arena);
}

TICL_TEST_SUITE(string)
{
    TICL_RUN_TEST_CASE(string_from_c_string);
    TICL_RUN_TEST_CASE(view_from_string_basic);
    TICL_RUN_TEST_CASE(view_from_string_clamps_len);
    TICL_RUN_TEST_CASE(view_from_string_offset_out_of_range);
    TICL_RUN_TEST_CASE(view_from_c_string_basic);
    TICL_RUN_TEST_CASE(concat_fits);
    TICL_RUN_TEST_CASE(concat_exact_fit);
    TICL_RUN_TEST_CASE(concat_truncates_b);
    TICL_RUN_TEST_CASE(concat_truncates_a);
    TICL_RUN_TEST_CASE(append_within_capacity_fits);
    TICL_RUN_TEST_CASE(append_within_capacity_truncates);
    TICL_RUN_TEST_CASE(append_within_capacity_full);
    TICL_RUN_TEST_CASE(view_cmp);
    TICL_RUN_TEST_CASE(view_find_char);
    TICL_RUN_TEST_CASE(view_find_substr);
    TICL_RUN_TEST_CASE(view_starts_ends_with);
    TICL_RUN_TEST_CASE(view_trim_start);
    TICL_RUN_TEST_CASE(view_trim_end);
    TICL_RUN_TEST_CASE(view_substr);
    TICL_RUN_TEST_CASE(view_chop);
    TICL_RUN_TEST_CASE(view_split_next);
    TICL_RUN_TEST_CASE(string_printf_fits);
    TICL_RUN_TEST_CASE(string_printf_truncates);
    TICL_RUN_TEST_CASE(append_char);
    TICL_RUN_TEST_CASE(append_c_str);
    TICL_RUN_TEST_CASE(append_grows_from_empty);
    TICL_RUN_TEST_CASE(append_grows_and_preserves);
    TICL_RUN_TEST_CASE(append_oom_leaves_string_unchanged);
    TICL_RUN_TEST_CASE(append_grows_across_arena_nodes);
}
