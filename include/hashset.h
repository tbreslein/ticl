/* ticl/hashset.h
 * Version: v0.1.0
 *
 * Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

/* USAGE:
 * Header template for a hash set: ticl/hashmap.h without values. Open
 * addressing: keys are stored by value in one flat entries array (linear
 * probing, backward-shift deletion; no tombstones, no per-entry
 * allocations). The entries array is ordinary memory from any allocator
 * using the TiclAllocator interface.
 *
 * Template header design was copied from:
 * https://www.davidpriver.com/ctemplates.html
 *
 * Define TICL_HSET_K (key type) and TICL_HSET_HASH before including.
 * TICL_HSET_HASH names a function `uint64_t hash(K)` you provide; it is
 * pasted into the probe loops at compile time. Key equality defaults to
 * `==`; override TICL_HSET_EQ with a `bool eq(K, K)` function for keys
 * where `==` is wrong (e.g. ticl strings — pointer comparison would not
 * compare contents):
 *
 *   static uint64_t hash_int(int k) { ... }
 *   #define TICL_HSET_K int
 *   #define TICL_HSET_HASH hash_int
 *   #include "ticl/hashset.h" // generates hset_int_add, ...
 *
 *   hset_int s = {0}; // zero-init is a valid empty set
 *   hset_int_add(&s, 42, allocator);        // allocates lazily, may grow
 *   bool member = hset_int_contains(&s, 42);
 *   bool had = hset_int_remove(&s, 42);
 *   hset_int_deinit(&s, allocator);
 *
 * Semantics: add inserts if absent and grows (rehash, doubling) when the
 * load factor would exceed 0.7; it is the only function that allocates, so
 * it is the only one that can fail. remove returns whether the key
 * existed. Keys are POD and stored by value, like the other modules.
 *
 * Convention: struct fields starting with _ are internal bookkeeping;
 * len is the size query and reading _entries directly is how you iterate.
 * Everything else goes through the functions.
 *
 * Optional defines before including:
 *   TICL_HSET_EQ         key equality, default (a) == (b)
 *   TICL_HSET_NAME       set type name, default hset_<TICL_HSET_K>; the
 *                        default only works when TICL_HSET_K is a single
 *                        identifier (for e.g. struct foo, define
 *                        TICL_HSET_NAME yourself)
 *   TICL_HSET_PREFIX     function prefix, default <TICL_HSET_NAME>_
 *   TICL_HSET_LINKAGE    default static inline
 *   TICL_HSET_DECLS_ONLY emit declarations only
 *
 * Redefinition rules: each include pastes real functions, so a given
 * TICL_HSET_NAME may be instantiated only once per translation unit.
 * Different names in one TU are fine. The same name in several TUs is fine
 * with the default static inline linkage; with external linkage, include
 * once normally (definitions) and with TICL_HSET_DECLS_ONLY everywhere
 * else.
 */

#ifndef HASHSET_HEADER_H
#define HASHSET_HEADER_H

#include "allocator.h"
#include <assert.h>
#include <stdint.h>

#define TICL_HSET_IMPL(word) TICL_HSET_COMB1(TICL_HSET_PREFIX, word)
#define TICL_HSET_COMB1(pre, word) TICL_HSET_COMB2(pre, word)
#define TICL_HSET_COMB2(pre, word) pre##word

// open addressing slot states, mirroring ticl/hashmap.h's
// TiclHmapSlotState: EMPTY means "never used" — with backward-shift
// deletion there are no tombstones, so a probe stops at the first EMPTY
// slot
typedef enum
{
    TiclHsetSlotEmpty = 0,
    TiclHsetSlotOccupied,
} TiclHsetSlotState;

#endif

#ifndef TICL_HSET_K
#error "TICL_HSET_K must be defined when including this header."
#endif

#ifndef TICL_HSET_HASH
#error "TICL_HSET_HASH must be defined when including this header."
#endif

// key equality; == is right for scalar keys, override for e.g. strings
#ifndef TICL_HSET_EQ
#define TICL_HSET_EQ(a, b) ((a) == (b))
#endif

// the name of the generated set type, default hset_<TICL_HSET_K>
#ifndef TICL_HSET_NAME
#define TICL_HSET_NAME TICL_HSET_COMB1(TICL_HSET_COMB1(hset, _), TICL_HSET_K)
#endif

// entry type name, default hset_<TICL_HSET_K>_entry
#ifndef TICL_HSET_ENTRY_NAME
#define TICL_HSET_ENTRY_NAME TICL_HSET_COMB1(TICL_HSET_NAME, _entry)
#endif

// prefix for generated functions
#ifndef TICL_HSET_PREFIX
#define TICL_HSET_PREFIX TICL_HSET_COMB1(TICL_HSET_NAME, _)
#endif

// customize the linkage of the functions
#ifndef TICL_HSET_LINKAGE
#define TICL_HSET_LINKAGE static inline
#endif

#define TICL_HSET_init TICL_HSET_IMPL(init)
#define TICL_HSET_deinit TICL_HSET_IMPL(deinit)
#define TICL_HSET_add TICL_HSET_IMPL(add)
#define TICL_HSET_contains TICL_HSET_IMPL(contains)
#define TICL_HSET_remove TICL_HSET_IMPL(remove)

/// One slot of the flat entries array, entirely stored by value.
typedef struct
{
    TICL_HSET_K key;
    uint64_t _hash; // cached TICL_HSET_HASH(key), to make probing faster
    uint8_t _state; // TiclHsetSlot*
} TICL_HSET_ENTRY_NAME;

/// The set. Zero-init ({0}) is a valid empty set; add allocates the
/// entries array lazily on first use.
typedef struct
{
    TICL_HSET_ENTRY_NAME *_entries;

    // always a power of two; 0 on a zero-init set
    uint64_t _cap;

    // number of live entries
    uint64_t len;
} TICL_HSET_NAME;

#ifdef TICL_HSET_DECLS_ONLY

TICL_HSET_LINKAGE
TiclAllocResult TICL_HSET_init(
    TICL_HSET_NAME *s, uint64_t min_cap, TiclAllocator allocator);

TICL_HSET_LINKAGE
void TICL_HSET_deinit(TICL_HSET_NAME *s, TiclAllocator allocator);

TICL_HSET_LINKAGE
TiclAllocResult TICL_HSET_add(
    TICL_HSET_NAME *s, TICL_HSET_K key, TiclAllocator allocator);

TICL_HSET_LINKAGE
bool TICL_HSET_contains(TICL_HSET_NAME *s, TICL_HSET_K key);

TICL_HSET_LINKAGE
bool TICL_HSET_remove(TICL_HSET_NAME *s, TICL_HSET_K key);

#else

/// Preallocates the entries array, rounding min_cap up to a power of two
/// (minimum 8). Must be called on a zero-init set (entries == nullptr);
/// otherwise this function leaks the old array. Reports sizes above 2^63
/// as TiclAllocError_Overflow. Optional: add allocates lazily without it.
TICL_HSET_LINKAGE
TiclAllocResult TICL_HSET_init(
    TICL_HSET_NAME *s, uint64_t n, TiclAllocator allocator)
{
    assert(s);
    assert(s->_entries == nullptr);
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

    res = ticl_alloc_n(allocator, TICL_HSET_ENTRY_NAME, n);
    if (res.err != TiclAllocError_None)
        goto cleanup;

    s->_entries = res.ptr;
    s->_cap = n;
    s->len = 0;

cleanup:
    return res;
}

/// Frees the entries array with the same allocator it was allocated with
/// and resets the set to zero-init, making it reusable.
TICL_HSET_LINKAGE
void TICL_HSET_deinit(TICL_HSET_NAME *s, TiclAllocator allocator)
{
    assert(s);
    ticl_free_n(allocator, s->_entries, s->_cap);
    *s = (TICL_HSET_NAME){0};
}

/// Inserts key when absent; a no-op when the key is already in the set.
/// Grows (rehash, doubling) when the load factor would exceed 0.7, and
/// allocates the entries array lazily on a zero-init set — so this is the
/// only function that can fail.
TICL_HSET_LINKAGE
TiclAllocResult TICL_HSET_add(
    TICL_HSET_NAME *s, TICL_HSET_K key, TiclAllocator allocator)
{
    assert(s);
    TiclAllocResult res = {0};

    uint64_t hash = TICL_HSET_HASH(key);

    // table has been zero-init'ed, so allocate it now
    if (s->_cap == 0) {
        res = TICL_HSET_init(s, 8, allocator);
        if (res.err != TiclAllocError_None)
            goto cleanup;
    }

    for (uint8_t attempt = 0; attempt < 2; attempt++) {
        // NOTE: important that this cap_mask calculation is INSIDE the loop,
        // because if we need a second attempt because the array had to grow,
        // it has a new cap.
        uint64_t cap_mask = s->_cap - 1;
        uint64_t initial_idx = hash & cap_mask;

        for (uint64_t i = 0; i < s->_cap; i++) {
            uint64_t idx = (initial_idx + i) & cap_mask;
            TICL_HSET_ENTRY_NAME *entry = &s->_entries[idx];

            if (entry->_state == TiclHsetSlotEmpty) {
                if (attempt == 0 && (s->len + 1) * 10 > s->_cap * 7)
                    // this break jumps us out of the probing for loop, and thus
                    // into the grow-block. then we re-probe
                    break;

                *entry = (TICL_HSET_ENTRY_NAME){
                    .key = key, ._hash = hash, ._state = TiclHsetSlotOccupied};
                s->len++;
                goto cleanup;
            }

            if (entry->_hash == hash && TICL_HSET_EQ(entry->key, key))
                goto cleanup;
        }

        // key is absent and the table is past 0.7 load, so we grow and retry by
        // going into the next iteration of the attempt-loop
        uint64_t new_cap = s->_cap * 2;
        res = ticl_alloc_n(allocator, TICL_HSET_ENTRY_NAME, new_cap);
        if (res.err != TiclAllocError_None)
            goto cleanup;

        TICL_HSET_ENTRY_NAME *new_entries = res.ptr;

        // rehash and insert the old entries
        for (uint64_t i = 0; i < s->_cap; i++) {
            TICL_HSET_ENTRY_NAME *entry = &s->_entries[i];

            if (entry->_state == TiclHsetSlotEmpty)
                continue;

            uint64_t new_initial_idx = entry->_hash & (new_cap - 1);

            for (uint64_t j = 0; j < new_cap; j++) {
                uint64_t idx = (new_initial_idx + j) & (new_cap - 1);

                if (new_entries[idx]._state == TiclHsetSlotOccupied)
                    continue;

                new_entries[idx] = (TICL_HSET_ENTRY_NAME){.key = entry->key,
                    ._hash = entry->_hash,
                    ._state = TiclHsetSlotOccupied};
                break;
            }
        }

        // this requires that s was allocated using the same allocator
        ticl_free_n(allocator, s->_entries, s->_cap);

        s->_entries = res.ptr;
        s->_cap = new_cap;
    }

    // unreachable at load factor < 1; if it ever runs the invariant is broken
    // so fail loudly instead of reporting success without inserting
    assert(0);
    res.err = TiclAllocError_Overflow;

cleanup:
    return res;
}

/// Returns whether key is in the set.
TICL_HSET_LINKAGE
bool TICL_HSET_contains(TICL_HSET_NAME *s, TICL_HSET_K key)
{
    assert(s);

    bool res = false;
    uint64_t hash = TICL_HSET_HASH(key);

    uint64_t initial_idx = hash & (s->_cap - 1);
    for (uint64_t i = 0; i < s->_cap; i++) {
        uint64_t idx = (initial_idx + i) & (s->_cap - 1);
        TICL_HSET_ENTRY_NAME *entry = &s->_entries[idx];

        if (entry->_state == TiclHsetSlotEmpty)
            break;

        if (entry->_hash == hash && TICL_HSET_EQ(entry->key, key)) {
            res = true;
            goto cleanup;
        }
    }

cleanup:
    return res;
}

/// Removes key and returns whether it existed. Uses backward-shift
/// deletion: the probe run behind the removed slot shifts back one slot,
/// so there are no tombstones and later probes stay correct.
TICL_HSET_LINKAGE
bool TICL_HSET_remove(TICL_HSET_NAME *s, TICL_HSET_K key)
{
    assert(s);

    bool res = false;

    uint64_t hash = TICL_HSET_HASH(key);
    uint64_t idx_mask = s->_cap - 1;

    uint64_t initial_idx = hash & idx_mask;
    for (uint64_t i = 0; i < s->_cap; i++) {
        uint64_t idx = (initial_idx + i) & idx_mask;
        TICL_HSET_ENTRY_NAME *entry = &s->_entries[idx];

        if (entry->_state == TiclHsetSlotEmpty)
            break;

        if (entry->_hash == hash && TICL_HSET_EQ(entry->key, key)) {
            res = true;
            *entry = (TICL_HSET_ENTRY_NAME){._state = TiclHsetSlotEmpty};

            // close the gap by shifting back every entry whose probe
            // passed through it (backward-shift deletion)
            uint64_t hole = idx;
            for (uint64_t j = (idx + 1) & idx_mask;
                s->_entries[j]._state == TiclHsetSlotOccupied;
                j = (j + 1) & idx_mask) {

                uint64_t home = s->_entries[j]._hash & idx_mask;

                // an entry may only move into the hole if its home is not
                // cyclically within (hole, j], so (in pure distances) when
                // (j - home) < (j - hole)
                if (((j - home) & idx_mask) < ((j - hole) & idx_mask))
                    continue;

                s->_entries[hole] = s->_entries[j];
                hole = j;
            }
            s->_entries[hole]._state = TiclHsetSlotEmpty;
            s->len--;
            goto cleanup;
        }
    }

cleanup:
    return res;
}

#endif

#undef TICL_HSET_init
#undef TICL_HSET_deinit
#undef TICL_HSET_add
#undef TICL_HSET_contains
#undef TICL_HSET_remove
#undef TICL_HSET_LINKAGE
#undef TICL_HSET_PREFIX
#undef TICL_HSET_ENTRY_NAME
#undef TICL_HSET_NAME
#undef TICL_HSET_EQ
#undef TICL_HSET_HASH
#undef TICL_HSET_K

#ifdef TICL_HSET_DECLS_ONLY
#undef TICL_HSET_DECLS_ONLY
#endif
