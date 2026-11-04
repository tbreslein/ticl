/* ticl/string.h
 * Version: v0.1.0
 *
 * Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

/*
 * as many functions as possible should operate on string views, instead of
 * actual strings
 */

#ifndef TICL_STRING_H
#define TICL_STRING_H

#include "allocator.h"
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/// An owned string over a contiguous buffer. NOT NUL-terminated; always
/// use len. To grow it with ticl_string_append, data must have been
/// allocated by the allocator passed to that function (or be nullptr with
/// capacity 0). Read-only access should go through TiclStringView.
typedef struct
{
    char *data;
    /// number of bytes currently in use
    uint64_t len;
    /// total number of bytes data can hold
    uint64_t capacity;
} TiclString;

/// A non-owning slice of a string. NOT NUL-terminated. Cheap to copy; most
/// read operations in this module work on views.
typedef struct
{
    char *data;
    uint64_t len;
} TiclStringView;

/// Wraps a caller-provided buffer without copying or taking ownership.
/// Never pass the result to ticl_string_append: growing a foreign buffer
/// is UB for allocators that really reallocate.
[[nodiscard, maybe_unused]] static inline TiclString ticl_string_from_c_string(
    char *buf, uint64_t len, uint64_t capacity)
{
    return (TiclString){buf, len, capacity};
}

/// Returns a view over str starting at offset, clamped to the end of the
/// string. offset >= str->len yields an empty view.
[[nodiscard, maybe_unused]] static inline TiclStringView
ticl_string_view_from_string(TiclString *str, uint64_t offset, uint64_t len)
{
    if (offset >= str->len) {
        return (TiclStringView){str->data + str->len, 0};
    }
    uint64_t actual_len = str->len - offset;
    if (len < actual_len) {
        actual_len = len;
    }

    return (TiclStringView){str->data + offset, actual_len};
}

/// Returns a view over the NUL-terminated buf, with len bounded by maxlen
/// (i.e. strnlen(buf, maxlen)).
[[nodiscard, maybe_unused]] static inline TiclStringView
ticl_string_view_from_c_string(char *buf, uint64_t maxlen)
{
    // memchr instead of strnlen: strnlen is POSIX and hidden by -std=c23
    // on glibc
    const char *nul = memchr(buf, '\0', (size_t)maxlen);
    uint64_t actual_len = nul ? (uint64_t)(nul - buf) : maxlen;
    return (TiclStringView){buf, actual_len};
}

/// Writes a ++ b into res, truncating at res->capacity. Sets res->len and
/// returns the number of bytes written (== res->capacity on truncation).
[[nodiscard, maybe_unused]] static inline uint64_t ticl_string_concat(
    TiclString *res, TiclStringView a, TiclStringView b)
{
    if (a.len > res->capacity) {
        memcpy(res->data, a.data, res->capacity);
        res->len = res->capacity;
        return res->capacity;
    }

    memcpy(res->data, a.data, a.len);
    if (a.len + b.len > res->capacity) {
        memcpy(res->data + a.len, b.data, res->capacity - a.len);
        res->len = res->capacity;
        return res->capacity;
    }

    memcpy(res->data + a.len, b.data, b.len);
    res->len = a.len + b.len;
    return res->len;
}

/// Appends a to res without growing, truncating at res->capacity. Returns
/// the number of bytes appended.
[[nodiscard, maybe_unused]] static inline uint64_t
ticl_string_append_within_capacity(TiclString *res, TiclStringView a)
{
    if (a.len + res->len > res->capacity) {
        uint64_t resulting_len = res->capacity - res->len;
        memcpy(res->data + res->len, a.data, resulting_len);
        res->len = res->capacity;
        return resulting_len;
    }

    memcpy(res->data + res->len, a.data, a.len);
    res->len += a.len;
    return a.len;
}

/// Lexicographic comparison (memcmp on the shared prefix, shorter prefix
/// sorts first). Returns < 0, 0, or > 0.
[[nodiscard, maybe_unused]] static inline int ticl_string_view_cmp(
    TiclStringView a, TiclStringView b)
{
    uint64_t min_len = a.len < b.len ? a.len : b.len;
    int order = memcmp(a.data, b.data, min_len);
    if (order != 0) {
        return order;
    }
    if (a.len < b.len) {
        return -1;
    }
    return a.len > b.len;
}

/// Returns the index of the first occurrence of needle, or -1.
[[nodiscard, maybe_unused]] static inline int64_t ticl_string_view_find_char(
    TiclStringView haystack, char needle)
{
    for (uint64_t i = 0; i < haystack.len; i++) {
        if (haystack.data[i] == needle) {
            return i;
        }
    }
    return -1;
}

/// Returns the index of the first occurrence of needle, or -1. An empty
/// needle matches at index 0.
[[nodiscard, maybe_unused]] static inline int64_t ticl_string_view_find_substr(
    TiclStringView haystack, TiclStringView needle)
{
    if (needle.len > haystack.len) {
        return -1;
    }
    for (uint64_t i = 0; i + needle.len <= haystack.len; i++) {
        if (memcmp(haystack.data + i, needle.data, needle.len) == 0) {
            return i;
        }
    }
    return -1;
}

[[nodiscard, maybe_unused]] static inline bool ticl_string_view_starts_with(
    TiclStringView haystack, TiclStringView needle)
{
    if (needle.len > haystack.len) {
        return false;
    }
    return memcmp(haystack.data, needle.data, needle.len) == 0;
}

[[nodiscard, maybe_unused]] static inline bool ticl_string_view_ends_with(
    TiclStringView haystack, TiclStringView needle)
{
    if (needle.len > haystack.len) {
        return false;
    }
    return memcmp(haystack.data + haystack.len - needle.len, needle.data,
               needle.len) == 0;
}

/// Returns haystack without the prefix needle, or unchanged if haystack
/// does not start with it.
[[nodiscard, maybe_unused]] static inline TiclStringView
ticl_string_view_trim_start(TiclStringView haystack, TiclStringView needle)
{
    if (ticl_string_view_starts_with(haystack, needle)) {
        return (TiclStringView){.data = haystack.data + needle.len,
            .len = haystack.len - needle.len};
    }
    return haystack;
}

/// Returns haystack without the suffix needle, or unchanged if haystack
/// does not end with it.
[[nodiscard, maybe_unused]] static inline TiclStringView
ticl_string_view_trim_end(TiclStringView haystack, TiclStringView needle)
{
    if (ticl_string_view_ends_with(haystack, needle)) {
        return (TiclStringView){
            .data = haystack.data, .len = haystack.len - needle.len};
    }
    return haystack;
}

/// Returns a view over view starting at offset, clamped to the end of the
/// view. offset >= view.len yields an empty view.
[[nodiscard, maybe_unused]] static inline TiclStringView
ticl_string_view_substr(TiclStringView view, uint64_t offset, uint64_t len)
{
    if (offset >= view.len) {
        return (TiclStringView){.data = "", .len = 0};
    }
    uint64_t actual_len = view.len - offset;
    if (len < actual_len) {
        actual_len = len;
    }
    return (TiclStringView){.data = view.data + offset, .len = actual_len};
}

/// Returns the tail of view after the first occurrence of delimiter, or an
/// empty view if delimiter does not occur.
[[nodiscard, maybe_unused]] static inline TiclStringView ticl_string_view_chop(
    TiclStringView view, char delimiter)
{
    int64_t i = ticl_string_view_find_char(view, delimiter);
    if (i < 0) {
        return (TiclStringView){.data = "", .len = 0};
    }
    return (TiclStringView){
        .data = view.data + i + 1, .len = view.len - (uint64_t)i - 1};
}

/// Writes the next token up to delim into out, advances rest past the
/// delimiter, and returns true; returns false once rest is empty. Empty
/// interior tokens ("a,,b") are kept; a trailing delimiter does not yield a
/// final empty token.
/// Usage: while (ticl_string_view_split_next(&rest, &tok, ',')) { ... }
[[maybe_unused]] static inline bool ticl_string_view_split_next(
    TiclStringView *rest, TiclStringView *out, char delim)
{
    if (rest->len == 0) {
        return false;
    }
    int64_t i = ticl_string_view_find_char(*rest, delim);
    if (i < 0) {
        *out = *rest;
        rest->len = 0;
        return true;
    }
    *out = (TiclStringView){rest->data, (uint64_t)i};
    rest->data += i + 1;
    rest->len -= (uint64_t)i + 1;
    return true;
}

/// Formats into res via vsnprintf, replacing any previous contents. The
/// result is NUL-terminated, so one byte of capacity is reserved. Returns
/// the vsnprintf result: >= capacity means the output was truncated.
[[nodiscard, maybe_unused]] static inline int ticl_string_printf(
    TiclString *res, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    int needed = vsnprintf(res->data, res->capacity, fmt, args);
    va_end(args);

    if (needed < 0 || res->capacity == 0) {
        res->len = 0;
        return needed;
    }
    res->len =
        (uint64_t)needed < res->capacity ? (uint64_t)needed : res->capacity - 1;
    return needed;
}

/// Appends a single char without growing. Returns 1 on success, 0 if res
/// is full.
[[maybe_unused]] static inline int ticl_string_append_char(
    TiclString *res, char c)
{
    if (res->len >= res->capacity) {
        return 0;
    }
    res->data[res->len++] = c;
    return 1;
}

/// Grows res via realloc when needed, then appends. res->data must have
/// been allocated by `a` (or be nullptr with capacity 0): growing a string
/// over a static or foreign buffer is UB for allocators that really
/// reallocate. On error, res is unchanged.
[[nodiscard, maybe_unused]] static inline TiclAllocError ticl_string_append(
    TiclAllocator a, TiclString *res, TiclStringView view)
{
    if (view.len == 0) {
        return TiclAllocError_None;
    }
    if (view.len > res->capacity - res->len) {
        uint64_t needed = res->len + view.len;
        uint64_t new_cap = res->capacity * 2;
        if (new_cap < needed) {
            new_cap = needed;
        }
        TiclAllocResult r = a.m->realloc(
            a.self, res->data, res->capacity, new_cap, alignof(char));
        if (r.err != TiclAllocError_None) {
            return r.err;
        }
        res->data = r.ptr;
        res->capacity = new_cap;
    }
    memcpy(res->data + res->len, view.data, view.len);
    res->len += view.len;
    return TiclAllocError_None;
}

/// Convenience wrapper around ticl_string_append_within_capacity for
/// NUL-terminated strings.
[[nodiscard, maybe_unused]] static inline uint64_t ticl_string_append_c_str(
    TiclString *res, char *s)
{
    return ticl_string_append_within_capacity(
        res, (TiclStringView){s, strlen(s)});
}

#endif // TICL_STRING_H
