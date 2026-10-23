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
 * and stored by value, like the other modules.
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

typedef struct
{
    TICL_HMAP_K key;
    TICL_HMAP_V value;
    uint8_t state; // TiclHmapSlot*
} TICL_HMAP_ENTRY_NAME;

typedef struct
{
    TICL_HMAP_ENTRY_NAME *entries; // one flat allocation
    uint64_t cap;                  // always a power of two
    uint64_t len;                  // live entries
} TICL_HMAP_NAME;

#ifdef TICL_HMAP_DECLS_ONLY

TICL_HMAP_LINKAGE
TiclAllocError TICL_HMAP_init(
    TICL_HMAP_NAME *m, uint64_t min_cap, TiclAllocator allocator);

TICL_HMAP_LINKAGE
void TICL_HMAP_deinit(TICL_HMAP_NAME *m, TiclAllocator allocator);

TICL_HMAP_LINKAGE
TiclAllocError TICL_HMAP_put(TICL_HMAP_NAME *m, TICL_HMAP_K key,
    TICL_HMAP_V value, TiclAllocator allocator);

TICL_HMAP_LINKAGE
TICL_HMAP_V *TICL_HMAP_get(TICL_HMAP_NAME *m, TICL_HMAP_K key);

TICL_HMAP_LINKAGE
bool TICL_HMAP_remove(TICL_HMAP_NAME *m, TICL_HMAP_K key);

#else

TICL_HMAP_LINKAGE
TiclAllocError TICL_HMAP_init(
    TICL_HMAP_NAME *m, uint64_t min_cap, TiclAllocator allocator)
{
    // TODO: round min_cap up to a power of two (min 8 is plenty), alloc the
    // entries array, zero it (TiclHmapSlotEmpty == 0)
}

TICL_HMAP_LINKAGE
void TICL_HMAP_deinit(TICL_HMAP_NAME *m, TiclAllocator allocator)
{
    // TODO: free the entries array and re-zero the struct
}

TICL_HMAP_LINKAGE
TiclAllocError TICL_HMAP_put(TICL_HMAP_NAME *m, TICL_HMAP_K key,
    TICL_HMAP_V value, TiclAllocator allocator)
{
    // TODO: upsert. Grow (rehash into a doubled table) when
    // (len + 1) * 10 > cap * 7, i.e. load factor 0.7. Probe linearly from
    // TICL_HMAP_HASH(key) & (cap - 1), comparing occupied slots with
    // TICL_HMAP_EQ; stop at the first TiclHmapSlotEmpty.
}

TICL_HMAP_LINKAGE
TICL_HMAP_V *TICL_HMAP_get(TICL_HMAP_NAME *m, TICL_HMAP_K key)
{
    // TODO: same linear probe as put; return &entry->value on a TICL_HMAP_EQ
    // match, nullptr at the first empty slot
}

TICL_HMAP_LINKAGE
bool TICL_HMAP_remove(TICL_HMAP_NAME *m, TICL_HMAP_K key)
{
    // TODO: probe for the key, then BACKWARD-SHIFT deletion: walk the probe
    // run forward and shift entries whose home slot is now reachable back by
    // one, until an empty slot. Do NOT just mark the slot empty — that would
    // break later probes (or require tombstones).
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
