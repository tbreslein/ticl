/* ticl/hashmap.h
 * Version: v0.1.0
 *
 * Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

/* USAGE:
 * Header template for a hash map. Open addressing: keys and values are
 * stored by value in ONE flat entries array (linear probing, backward-shift
 * deletion; no tombstones, no per-entry allocations). The entries array is
 * ordinary memory from any allocator using the TiclAllocator interface.
 *
 * Template header design was copied from:
 * https://www.davidpriver.com/ctemplates.html
 *
 * Define TICL_HMAP_K (key type), TICL_HMAP_V (value type) and TICL_HMAP_HASH
 * before including. TICL_HMAP_HASH names a function `uint64_t hash(K)` you
 * provide; it is pasted into the probe loops at compile time. Key equality
 * defaults to `==`; override TICL_HMAP_EQ with a `bool eq(K, K)` function
 * for keys where `==` is wrong (e.g. ticl strings — pointer comparison
 * would not compare contents):
 *
 *   static uint64_t hash_int(int k) { ... }
 *   #define TICL_HMAP_K int
 *   #define TICL_HMAP_V int
 *   #define TICL_HMAP_HASH hash_int
 *   #include "ticl/hashmap.h" // generates hmap_int_int_put, ...
 *
 *   hmap_int_int m = {0}; // zero-init is a valid empty map
 *   hmap_int_int_put(&m, 42, 9000, allocator); // upsert; allocates lazily
 *   int *v = hmap_int_int_get(&m, 42);         // nullptr when absent
 *   bool had = hmap_int_int_remove(&m, 42);
 *   hmap_int_int_deinit(&m, allocator);
 *
 * Semantics: put inserts or overwrites and grows (rehash, doubling) when
 * the load factor would exceed 0.7; it is the only function that
 * allocates, so it is the only one that can fail. get returns a pointer
 * INTO the entries array: it is invalidated by any put that grows (and by
 * remove). remove returns whether the key existed. Keys and values are POD
 * and stored by value, like the other modules. init preallocates a
 * capacity up front and must be called on a zero-init map
 * (entries == nullptr); calling it on a live map leaks the old entries
 * array.
 *
 * Convention: struct fields starting with _ are internal bookkeeping;
 * len is the size query and reading _entries directly is how you iterate.
 * Everything else goes through the functions.
 *
 * Optional defines before including:
 *   TICL_HMAP_EQ         key equality, default (a) == (b)
 *   TICL_HMAP_NAME       map type name, default hmap_<K>_<V>; the default
 *                        only works when both types are single identifiers
 *                        (otherwise define TICL_HMAP_NAME yourself)
 *   TICL_HMAP_PREFIX     function prefix, default <TICL_HMAP_NAME>_
 *   TICL_HMAP_LINKAGE    default static inline
 *   TICL_HMAP_DECLS_ONLY emit declarations only
 *
 * Redefinition rules: each include pastes real functions, so a given
 * TICL_HMAP_NAME may be instantiated only once per translation unit.
 * Different names in one TU are fine. The same name in several TUs is fine
 * with the default static inline linkage; with external linkage, include
 * once normally (definitions) and with TICL_HMAP_DECLS_ONLY everywhere
 * else.
 */

#ifndef HASHMAP_HEADER_H
#define HASHMAP_HEADER_H

#include "allocator.h"
#include <assert.h>
#include <stdint.h>

#define TICL_HMAP_IMPL(word) TICL_HMAP_COMB1(TICL_HMAP_PREFIX, word)
#define TICL_HMAP_COMB1(pre, word) TICL_HMAP_COMB2(pre, word)
#define TICL_HMAP_COMB2(pre, word) pre##word

// open addressing slot states: 'empty' means "never used". with
// backward-shift deletion there are no tombstones, so a probe stops at the
// first empty slot
typedef enum
{
    TiclHmapSlotEmpty = 0,
    TiclHmapSlotOccupied,
} TiclHmapSlotState;

#endif

#ifndef TICL_HMAP_K
#error "TICL_HMAP_K must be defined when including this header."
#endif

#ifndef TICL_HMAP_V
#error "TICL_HMAP_V must be defined when including this header."
#endif

#ifndef TICL_HMAP_HASH
#error "TICL_HMAP_HASH must be defined when including this header."
#endif

// key equality; == is right for scalar keys, override for e.g. strings
#ifndef TICL_HMAP_EQ
#define TICL_HMAP_EQ(a, b) ((a) == (b))
#endif

// the name of the generated map type, default hmap_<K>_<V>
#ifndef TICL_HMAP_NAME
#define TICL_HMAP_NAME                                                         \
    TICL_HMAP_COMB1(TICL_HMAP_COMB1(TICL_HMAP_COMB1(hmap, _), TICL_HMAP_K),    \
        TICL_HMAP_COMB1(_, TICL_HMAP_V))
#endif

// entry type name, default hmap_<K>_<V>_entry
#ifndef TICL_HMAP_ENTRY_NAME
#define TICL_HMAP_ENTRY_NAME TICL_HMAP_COMB1(TICL_HMAP_NAME, _entry)
#endif

// prefix for generated functions
#ifndef TICL_HMAP_PREFIX
#define TICL_HMAP_PREFIX TICL_HMAP_COMB1(TICL_HMAP_NAME, _)
#endif

// customize the linkage of the functions
#ifndef TICL_HMAP_LINKAGE
#define TICL_HMAP_LINKAGE static inline
#endif

#define TICL_HMAP_init TICL_HMAP_IMPL(init)
#define TICL_HMAP_deinit TICL_HMAP_IMPL(deinit)
#define TICL_HMAP_put TICL_HMAP_IMPL(put)
#define TICL_HMAP_get TICL_HMAP_IMPL(get)
#define TICL_HMAP_remove TICL_HMAP_IMPL(remove)

/// One slot of the flat entries array, entirely stored by value.
typedef struct
{
    TICL_HMAP_K key;
    TICL_HMAP_V value;
    uint64_t _hash; // cached TICL_HMAP_HASH(key), to make probing faster
    uint8_t _state; // TiclHmapSlot*
} TICL_HMAP_ENTRY_NAME;

/// The map. Zero-init ({0}) is a valid empty map; put allocates the
/// entries array lazily on first use.
typedef struct
{
    TICL_HMAP_ENTRY_NAME *_entries;

    // always a power of two; 0 on a zero-init map
    uint64_t _cap;

    // number of live entries
    uint64_t len;
} TICL_HMAP_NAME;

#ifdef TICL_HMAP_DECLS_ONLY

TICL_HMAP_LINKAGE
TiclAllocResult TICL_HMAP_init(
    TICL_HMAP_NAME *m, uint64_t min_cap, TiclAllocator allocator);

TICL_HMAP_LINKAGE
void TICL_HMAP_deinit(TICL_HMAP_NAME *m, TiclAllocator allocator);

TICL_HMAP_LINKAGE
TiclAllocResult TICL_HMAP_put(TICL_HMAP_NAME *m, TICL_HMAP_K key,
    TICL_HMAP_V value, TiclAllocator allocator);

TICL_HMAP_LINKAGE
TICL_HMAP_V *TICL_HMAP_get(TICL_HMAP_NAME *m, TICL_HMAP_K key);

TICL_HMAP_LINKAGE
bool TICL_HMAP_remove(TICL_HMAP_NAME *m, TICL_HMAP_K key);

#else

/// Preallocates the entries array, rounding min_cap up to a power of two
/// (minimum 8). Must be called on a zero-init map (entries == nullptr);
/// otherwise this function leaks the old array. Reports sizes above 2^63
/// as TiclAllocError_Overflow. Optional: put allocates lazily without it.
TICL_HMAP_LINKAGE
TiclAllocResult TICL_HMAP_init(
    TICL_HMAP_NAME *m, uint64_t n, TiclAllocator allocator)
{
    assert(m);
    assert(m->_entries == nullptr);
    TiclAllocResult res = {0};

    // round up min_cap to the next power of two by bit smearing:
    // `or` the number with itself rightshifted by increasing numbers of two in
    // order to "fill up" all bits lower than the most significant ones with 1.
    // for example, for an 8bit integer `n`, we would do
    //
    // ```
    // n--;
    // n |= n >> 1;
    // n |= n >> 2;
    // n |= n >> 4;
    // ```
    //
    // which would turn a binary number like
    // `0b0010_1100`
    // into
    // `0b0011_1111`
    //
    // now we add +1 to make the number flip to the next power of two
    //
    // `0b0011_1111 + 1 = 0b0100_0000`
    //
    // since we are using 64bit integers here, we perform that smear up to a
    // right shift of 32.

    if (n < 8) {
        n = 8;
    } else if (n > ((uint64_t)1 << 63)) {
        res.err = TiclAllocError_Overflow;
        goto cleanup;
    } else {
        n--;
        n |= n >> 1;
        n |= n >> 2;
        n |= n >> 4;
        n |= n >> 8;
        n |= n >> 16;
        n |= n >> 32;
        n += 1;
    }

    res = ticl_alloc_n(allocator, TICL_HMAP_ENTRY_NAME, n);
    if (res.err != TiclAllocError_None)
        goto cleanup;

    m->_entries = res.ptr;
    m->_cap = n;
    m->len = 0;

cleanup:
    return res;
}

/// Frees the entries array with the same allocator it was allocated with
/// and resets the map to zero-init, making it reusable.
TICL_HMAP_LINKAGE
void TICL_HMAP_deinit(TICL_HMAP_NAME *m, TiclAllocator allocator)
{
    assert(m);
    ticl_free_n(allocator, m->_entries, m->_cap);
    *m = (TICL_HMAP_NAME){0};
}

/// Inserts key/value, or overwrites the value when the key exists. Grows
/// (rehash, doubling) when the load factor would exceed 0.7, and allocates
/// the entries array lazily on a zero-init map.
///
/// Important: A growing put invalidates pointers previously returned by get.
TICL_HMAP_LINKAGE
TiclAllocResult TICL_HMAP_put(TICL_HMAP_NAME *m, TICL_HMAP_K key,
    TICL_HMAP_V value, TiclAllocator allocator)
{
    assert(m);
    TiclAllocResult res = {0};

    uint64_t hash = TICL_HMAP_HASH(key);

    // table has been zero-init'ed, so allocate it now
    if (m->_cap == 0) {
        res = TICL_HMAP_init(m, 8, allocator);
        if (res.err != TiclAllocError_None)
            goto cleanup;
    }

    for (uint8_t attempt = 0; attempt < 2; attempt++) {
        // NOTE: important that this cap_mask calculation is INSIDE the loop,
        // because if we need a second attempt because the array had to grow,
        // it has a new cap.
        uint64_t cap_mask = m->_cap - 1;
        uint64_t initial_idx = hash & cap_mask;

        for (uint64_t i = 0; i < m->_cap; i++) {
            uint64_t idx = (initial_idx + i) & cap_mask;
            TICL_HMAP_ENTRY_NAME *entry = &m->_entries[idx];

            if (entry->_state == TiclHmapSlotEmpty) {
                if (attempt == 0 && (m->len + 1) * 10 > m->_cap * 7)
                    // this break jumps us out of the probing for loop, and thus
                    // into the grow-block. then we re-probe
                    break;

                *entry = (TICL_HMAP_ENTRY_NAME){.key = key,
                    .value = value,
                    ._hash = hash,
                    ._state = TiclHmapSlotOccupied};
                m->len++;
                goto cleanup;
            }

            if (entry->_hash == hash && TICL_HMAP_EQ(entry->key, key)) {
                entry->value = value;
                goto cleanup;
            }
        }

        // key is absent and the table is past 0.7 load, so we grow and retry by
        // going into the next iteration of the attempt-loop
        uint64_t new_cap = m->_cap * 2;
        res = ticl_alloc_n(allocator, TICL_HMAP_ENTRY_NAME, new_cap);
        if (res.err != TiclAllocError_None)
            goto cleanup;

        TICL_HMAP_ENTRY_NAME *new_entries = res.ptr;

        // rehash and insert the old entries
        for (uint64_t i = 0; i < m->_cap; i++) {
            TICL_HMAP_ENTRY_NAME *entry = &m->_entries[i];

            if (entry->_state == TiclHmapSlotEmpty)
                continue;

            uint64_t new_initial_idx = entry->_hash & (new_cap - 1);

            for (uint64_t j = 0; j < new_cap; j++) {
                uint64_t idx = (new_initial_idx + j) & (new_cap - 1);

                if (new_entries[idx]._state == TiclHmapSlotOccupied)
                    continue;

                new_entries[idx] = (TICL_HMAP_ENTRY_NAME){.key = entry->key,
                    .value = entry->value,
                    ._hash = entry->_hash,
                    ._state = TiclHmapSlotOccupied};
                break;
            }
        }

        // this requires that m was allocated using the same allocator
        ticl_free_n(allocator, m->_entries, m->_cap);

        m->_entries = res.ptr;
        m->_cap = new_cap;
    }

    // unreachable at load factor < 1; if it ever runs the invariant is broken
    // so fail loudly instead of reporting success without inserting
    assert(0);
    res.err = TiclAllocError_Overflow;

cleanup:
    return res;
}

/// Returns a pointer INTO the entries array holding key's value, or
/// nullptr when the key is absent. The pointer is invalidated by any put
/// that grows the map and by remove.
TICL_HMAP_LINKAGE
TICL_HMAP_V *TICL_HMAP_get(TICL_HMAP_NAME *m, TICL_HMAP_K key)
{
    assert(m);

    TICL_HMAP_V *res = nullptr;
    uint64_t hash = TICL_HMAP_HASH(key);

    uint64_t initial_idx = hash & (m->_cap - 1);
    for (uint64_t i = 0; i < m->_cap; i++) {
        uint64_t idx = (initial_idx + i) & (m->_cap - 1);
        TICL_HMAP_ENTRY_NAME *entry = &m->_entries[idx];

        if (entry->_state == TiclHmapSlotEmpty)
            break;

        if (entry->_hash == hash && TICL_HMAP_EQ(entry->key, key)) {
            res = &entry->value;
            goto cleanup;
        }
    }

cleanup:
    return res;
}

/// Removes key and returns whether it existed.
TICL_HMAP_LINKAGE
bool TICL_HMAP_remove(TICL_HMAP_NAME *m, TICL_HMAP_K key)
{
    assert(m);

    bool res = false;

    uint64_t hash = TICL_HMAP_HASH(key);
    uint64_t idx_mask = m->_cap - 1;

    uint64_t initial_idx = hash & idx_mask;
    for (uint64_t i = 0; i < m->_cap; i++) {
        uint64_t idx = (initial_idx + i) & idx_mask;
        TICL_HMAP_ENTRY_NAME *entry = &m->_entries[idx];

        if (entry->_state == TiclHmapSlotEmpty)
            break;

        if (entry->_hash == hash && TICL_HMAP_EQ(entry->key, key)) {
            res = true;
            *entry = (TICL_HMAP_ENTRY_NAME){._state = TiclHmapSlotEmpty};

            // close the gap by shifting back every entry whose probe
            // passed through it (backward-shift deletion)
            uint64_t hole = idx;
            for (uint64_t j = (idx + 1) & idx_mask;
                m->_entries[j]._state == TiclHmapSlotOccupied;
                j = (j + 1) & idx_mask) {

                uint64_t home = m->_entries[j]._hash & idx_mask;

                // an entry may only move into the hole if its home is not
                // cyclically within (hole, j], so (in pure distances) when
                // (j - home) < (j - hole)
                if (((j - home) & idx_mask) < ((j - hole) & idx_mask))
                    continue;

                m->_entries[hole] = m->_entries[j];
                hole = j;
            }
            m->_entries[hole]._state = TiclHmapSlotEmpty;
            m->len--;
            goto cleanup;
        }
    }

cleanup:
    return res;
}

#endif

#undef TICL_HMAP_init
#undef TICL_HMAP_deinit
#undef TICL_HMAP_put
#undef TICL_HMAP_get
#undef TICL_HMAP_remove
#undef TICL_HMAP_LINKAGE
#undef TICL_HMAP_PREFIX
#undef TICL_HMAP_ENTRY_NAME
#undef TICL_HMAP_NAME
#undef TICL_HMAP_EQ
#undef TICL_HMAP_HASH
#undef TICL_HMAP_V
#undef TICL_HMAP_K

#ifdef TICL_HMAP_DECLS_ONLY
#undef TICL_HMAP_DECLS_ONLY
#endif
