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

typedef struct TICL_HSET_ENTRY_NAME TICL_HSET_ENTRY_NAME;
struct TICL_HSET_ENTRY_NAME
{
    TICL_HSET_K key;
    uint8_t state; // TiclHsetSlot*
};

typedef struct TICL_HSET_NAME TICL_HSET_NAME;
struct TICL_HSET_NAME
{
    TICL_HSET_ENTRY_NAME *entries; // one flat allocation
    uint64_t cap;                  // always a power of two
    uint64_t len;                  // live entries
};

#ifdef TICL_HSET_DECLS_ONLY

TICL_HSET_LINKAGE
TiclAllocError TICL_HSET_init(
    TICL_HSET_NAME *s, uint64_t min_cap, TiclAllocator allocator);

TICL_HSET_LINKAGE
void TICL_HSET_deinit(TICL_HSET_NAME *s, TiclAllocator allocator);

TICL_HSET_LINKAGE
TiclAllocError TICL_HSET_add(
    TICL_HSET_NAME *s, TICL_HSET_K key, TiclAllocator allocator);

TICL_HSET_LINKAGE
bool TICL_HSET_contains(TICL_HSET_NAME *s, TICL_HSET_K key);

TICL_HSET_LINKAGE
bool TICL_HSET_remove(TICL_HSET_NAME *s, TICL_HSET_K key);

#else

TICL_HSET_LINKAGE
TiclAllocError TICL_HSET_init(
    TICL_HSET_NAME *s, uint64_t min_cap, TiclAllocator allocator)
{
    // TODO: round min_cap up to a power of two (min 8 is plenty), alloc the
    // entries array, zero it (TiclHsetSlotEmpty == 0)
}

TICL_HSET_LINKAGE
void TICL_HSET_deinit(TICL_HSET_NAME *s, TiclAllocator allocator)
{
    // TODO: free the entries array and re-zero the struct
}

TICL_HSET_LINKAGE
TiclAllocError TICL_HSET_add(
    TICL_HSET_NAME *s, TICL_HSET_K key, TiclAllocator allocator)
{
    // TODO: insert if absent. Grow (rehash into a doubled table) when
    // (len + 1) * 10 > cap * 7, i.e. load factor 0.7. Probe linearly from
    // TICL_HSET_HASH(key) & (cap - 1), comparing occupied slots with
    // TICL_HSET_EQ; stop at the first TiclHsetSlotEmpty.
}

TICL_HSET_LINKAGE
bool TICL_HSET_contains(TICL_HSET_NAME *s, TICL_HSET_K key)
{
    // TODO: same linear probe as add; true on a TICL_HSET_EQ match, false at
    // the first empty slot
}

TICL_HSET_LINKAGE
bool TICL_HSET_remove(TICL_HSET_NAME *s, TICL_HSET_K key)
{
    // TODO: probe for the key, then BACKWARD-SHIFT deletion: walk the probe
    // run forward and shift entries whose home slot is now reachable back by
    // one, until an empty slot. Do NOT just mark the slot empty — that would
    // break later probes (or require tombstones).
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
