/* ticl/intmap.h
 * Version: v0.1.0
 *
 * Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

/* USAGE:
 * header template for an array map with int64_t keys: hashmap-flavored
 * API, but keys index a contiguous array directly. the "hash" is
 * subtracting min_key. avoids probing, collision handling, and tombstones.
 * put/get/remove are a bounds check plus one array access. blazingly fast
 * for its niche: integer keys within a range that is not insanely sparse
 * (memory cost is cap * sizeof(entry), covering [min_key, min_key + cap)).
 *
 * Template header design was copied from:
 * https://www.davidpriver.com/ctemplates.html
 *
 * Define TICL_IMAP_V (value type) before including; the header pastes it
 * into the generated function names:
 *
 *   #define TICL_IMAP_V int
 *   #include "ticl/intmap.h" // generates imap_int_put, ...
 *
 *   imap_int m = {0}; // zero-init is a valid empty map
 *   imap_int_put(&m, -3, 42, allocator);   // establishes/grows the range
 *   int *v = imap_int_get(&m, -3);         // nullptr when absent
 *   bool had = imap_int_remove(&m, -3);
 *   imap_int_deinit(&m, allocator);
 *
 * Two put flavors: put grows the range to cover the key (to the exact new
 * span; reallocating, and rebasing via memmove when growing downward) and
 * reports allocation failure, leaving the map unchanged on error. If you
 * know your keyset's range upfront, size it with init(min_key, count) and
 * use put_within_bounds, which never allocates and returns false for
 * out-of-range keys instead of growing:
 *
 *   imap_int_init(&m, -100, 200, allocator); // covers [-100, 100)
 *   bool ok = imap_int_put_within_bounds(&m, 99, 7); // never grows
 *
 * Semantics: get returns a pointer INTO the entries array — invalidated by
 * any put that grows. remove clears the slot and returns whether the key
 * existed; the range never shrinks. len counts the live entries. Values
 * are POD and stored by value, like the other modules.
 *
 * Range invariant: the covered range [min_key, min_key + cap) must fit in
 * int64 keys, i.e. min_key + cap - 1 <= INT64_MAX; init asserts this. put
 * establishes an 8-slot range at the first key, so a first put within 7 of
 * INT64_MAX trips the same assert, and a put spanning the whole int64
 * range fails with TiclAllocError_Overflow. Out-of-range get, remove and
 * put_within_bounds are safe for any key, INT64_MIN/MAX included.
 *
 * Optional defines before including:
 *   TICL_IMAP_NAME       map type name, default imap_<TICL_IMAP_V>; the
 *                        default only works when TICL_IMAP_V is a single
 *                        identifier (for e.g. struct foo, define
 *                        TICL_IMAP_NAME yourself)
 *   TICL_IMAP_PREFIX     function prefix, default <TICL_IMAP_NAME>_
 *   TICL_IMAP_LINKAGE    default static inline
 *   TICL_IMAP_DECLS_ONLY emit declarations only
 *
 * Redefinition rules: each include pastes real functions, so a given
 * TICL_IMAP_NAME may be instantiated only once per translation unit.
 * Different names in one TU are fine. The same name in several TUs is fine
 * with the default static inline linkage; with external linkage, include
 * once normally (definitions) and with TICL_IMAP_DECLS_ONLY everywhere
 * else.
 */

#ifndef INTMAP_HEADER_H
#define INTMAP_HEADER_H

#include "allocator.h"
#include <assert.h>
#include <stdint.h>
#include <string.h>

#define TICL_IMAP_IMPL(word) TICL_IMAP_COMB1(TICL_IMAP_PREFIX, word)
#define TICL_IMAP_COMB1(pre, word) TICL_IMAP_COMB2(pre, word)
#define TICL_IMAP_COMB2(pre, word) pre##word

// slot occupancy, mirroring the hashmap/hashset slot states; EMPTY == 0 so
// a zeroed entries array is all-empty
typedef enum
{
    TiclImapSlotEmpty = 0,
    TiclImapSlotOccupied,
} TiclImapSlotState;

#endif

#ifndef TICL_IMAP_V
#error "TICL_IMAP_V must be defined when including this header."
#endif

// the name of the generated map type, default imap_<TICL_IMAP_V>
#ifndef TICL_IMAP_NAME
#define TICL_IMAP_NAME TICL_IMAP_COMB1(TICL_IMAP_COMB1(imap, _), TICL_IMAP_V)
#endif

// entry type name, default imap_<TICL_IMAP_V>_entry
#ifndef TICL_IMAP_ENTRY_NAME
#define TICL_IMAP_ENTRY_NAME TICL_IMAP_COMB1(TICL_IMAP_NAME, _entry)
#endif

// prefix for generated functions
#ifndef TICL_IMAP_PREFIX
#define TICL_IMAP_PREFIX TICL_IMAP_COMB1(TICL_IMAP_NAME, _)
#endif

// customize the linkage of the functions
#ifndef TICL_IMAP_LINKAGE
#define TICL_IMAP_LINKAGE static inline
#endif

#define TICL_IMAP_init TICL_IMAP_IMPL(init)
#define TICL_IMAP_deinit TICL_IMAP_IMPL(deinit)
#define TICL_IMAP_put TICL_IMAP_IMPL(put)
#define TICL_IMAP_put_within_bounds TICL_IMAP_IMPL(put_within_bounds)
#define TICL_IMAP_get TICL_IMAP_IMPL(get)
#define TICL_IMAP_remove TICL_IMAP_IMPL(remove)

typedef struct
{
    TICL_IMAP_V value;
    uint8_t state; // TiclImapSlot*
} TICL_IMAP_ENTRY_NAME;

typedef struct
{
    TICL_IMAP_ENTRY_NAME *_entries; // slot i holds key min_key + i
    uint64_t _cap;                  // number of slots
    uint64_t len;                   // live entries
    int64_t _min_key;               // key of slot 0
} TICL_IMAP_NAME;

#ifdef TICL_IMAP_DECLS_ONLY

TICL_IMAP_LINKAGE
TiclAllocResult TICL_IMAP_init(
    TICL_IMAP_NAME *m, int64_t min_key, uint64_t cap, TiclAllocator allocator);

TICL_IMAP_LINKAGE
void TICL_IMAP_deinit(TICL_IMAP_NAME *m, TiclAllocator allocator);

TICL_IMAP_LINKAGE
TiclAllocResult TICL_IMAP_put(
    TICL_IMAP_NAME *m, int64_t key, TICL_IMAP_V value, TiclAllocator allocator);

TICL_IMAP_LINKAGE
bool TICL_IMAP_put_within_bounds(
    TICL_IMAP_NAME *m, int64_t key, TICL_IMAP_V value);

TICL_IMAP_LINKAGE
TICL_IMAP_V *TICL_IMAP_get(TICL_IMAP_NAME *m, int64_t key);

TICL_IMAP_LINKAGE
bool TICL_IMAP_remove(TICL_IMAP_NAME *m, int64_t key);

#else

/// Initializes m to cover [min_key, min_key + cap), all slots empty.
/// cap 0 is treated as 1. m must be zero-init. The range must fit in
/// int64 keys: min_key + cap - 1 <= INT64_MAX (asserted).
TICL_IMAP_LINKAGE
TiclAllocResult TICL_IMAP_init(
    TICL_IMAP_NAME *m, int64_t min_key, uint64_t cap, TiclAllocator allocator)
{
    assert(m);
    assert(m->_entries == nullptr);
    TiclAllocResult res = {0};
    cap = cap == 0 ? 1 : cap;
    // unsigned: exact for any min_key, no signed overflow
    assert(cap - 1 <= (uint64_t)INT64_MAX - (uint64_t)min_key);

    res = ticl_alloc_n(allocator, TICL_IMAP_ENTRY_NAME, cap);
    if (res.err != TiclAllocError_None)
        goto cleanup;

    m->_entries = res.ptr;
    m->_min_key = min_key;
    m->_cap = cap;
    m->len = 0;

cleanup:
    return res;
}

/// Frees the entries array and resets m to zero-init. (With the bump and
/// arena allocators free is a no-op; their memory is reclaimed by reset.)
TICL_IMAP_LINKAGE
void TICL_IMAP_deinit(TICL_IMAP_NAME *m, TiclAllocator allocator)
{
    assert(m);
    ticl_free_n(allocator, m->_entries, m->_cap);
    *m = (TICL_IMAP_NAME){0};
}

/// Upserts value at key, growing the covered range when key lies outside
/// it: reallocates to the exact new span, moving the live slots up when
/// the range grows downward. On a zero-init map, establishes an 8-slot
/// range starting at key (the init range invariant applies). Invalidates
/// pointers handed out by get. On allocation failure the map is unchanged.
TICL_IMAP_LINKAGE
TiclAllocResult TICL_IMAP_put(
    TICL_IMAP_NAME *m, int64_t key, TICL_IMAP_V value, TiclAllocator allocator)
{
    assert(m);
    TiclAllocResult res = {0};

    if (m->_entries == nullptr || m->_cap == 0) {
        res = TICL_IMAP_init(m, key, 8, allocator);
        if (res.err != TiclAllocError_None)
            goto cleanup;
    }

    int64_t effective_min_key = key < m->_min_key ? key : m->_min_key;
    int64_t effective_max_key = m->_min_key + (int64_t)(m->_cap - 1);
    effective_max_key = key > effective_max_key ? key : effective_max_key;

    // unsigned subtraction is exact for operands originally signed
    uint64_t new_cap =
        (uint64_t)effective_max_key - (uint64_t)effective_min_key + 1;
    if (new_cap == 0) {
        res.err = TiclAllocError_Overflow;
        goto cleanup;
    }
    if (new_cap > m->_cap) {
        res = ticl_realloc(allocator, m->_entries, m->_cap, new_cap);
        if (res.err != TiclAllocError_None)
            goto cleanup;

        m->_entries = res.ptr;

        if (effective_min_key < m->_min_key) {
            // we have to move the old elements up so we don't corrupt the keys
            memmove(m->_entries + m->_min_key - effective_min_key, m->_entries,
                ticl_calc_size(sizeof(TICL_IMAP_ENTRY_NAME), m->_cap));
            memset(m->_entries, 0,
                ticl_calc_size(sizeof(TICL_IMAP_ENTRY_NAME),
                    m->_min_key - effective_min_key));
        }

        m->_cap = new_cap;
        m->_min_key = effective_min_key;
    }

    uint64_t idx = (uint64_t)key - (uint64_t)m->_min_key;
    m->len += m->_entries[idx].state == TiclImapSlotEmpty;
    m->_entries[idx] =
        (TICL_IMAP_ENTRY_NAME){.state = TiclImapSlotOccupied, .value = value};

cleanup:
    return res;
}

/// Upserts value at key without allocating. Returns false, leaving m
/// unchanged, when key is outside [min_key, min_key + cap).
TICL_IMAP_LINKAGE
bool TICL_IMAP_put_within_bounds(
    TICL_IMAP_NAME *m, int64_t key, TICL_IMAP_V value)
{
    assert(m);
    bool res = false;
    uint64_t idx = (uint64_t)key - (uint64_t)m->_min_key;
    if (idx >= m->_cap)
        goto cleanup;

    TICL_IMAP_ENTRY_NAME *entry = &m->_entries[idx];
    m->len += entry->state == TiclImapSlotEmpty;
    *entry =
        (TICL_IMAP_ENTRY_NAME){.value = value, .state = TiclImapSlotOccupied};
    res = true;

cleanup:
    return res;
}

/// Returns a pointer into the entries array holding the value at key, or
/// nullptr when key is out of range or its slot is empty. Any put that
/// grows the range invalidates the pointer.
TICL_IMAP_LINKAGE
TICL_IMAP_V *TICL_IMAP_get(TICL_IMAP_NAME *m, int64_t key)
{
    assert(m);
    TICL_IMAP_V *res = nullptr;
    uint64_t idx = (uint64_t)key - (uint64_t)m->_min_key;
    if (idx >= m->_cap)
        goto cleanup;

    TICL_IMAP_ENTRY_NAME *entry = &m->_entries[idx];
    if (entry->state == TiclImapSlotOccupied)
        res = &entry->value;

cleanup:
    return res;
}

/// Clears the slot at key and returns true when the key existed; false
/// for absent or out-of-range keys. The range never shrinks.
TICL_IMAP_LINKAGE
bool TICL_IMAP_remove(TICL_IMAP_NAME *m, int64_t key)
{
    assert(m);
    bool res = false;
    uint64_t idx = (uint64_t)key - (uint64_t)m->_min_key;
    if (idx >= m->_cap)
        goto cleanup;

    TICL_IMAP_ENTRY_NAME *entry = &m->_entries[idx];
    if (entry->state == TiclImapSlotOccupied) {
        res = true;
        *entry = (TICL_IMAP_ENTRY_NAME){0};
        m->len--;
    }

cleanup:
    return res;
}

#endif

#undef TICL_IMAP_init
#undef TICL_IMAP_deinit
#undef TICL_IMAP_put
#undef TICL_IMAP_put_within_bounds
#undef TICL_IMAP_get
#undef TICL_IMAP_remove
#undef TICL_IMAP_LINKAGE
#undef TICL_IMAP_PREFIX
#undef TICL_IMAP_ENTRY_NAME
#undef TICL_IMAP_NAME
#undef TICL_IMAP_V

#ifdef TICL_IMAP_DECLS_ONLY
#undef TICL_IMAP_DECLS_ONLY
#endif
