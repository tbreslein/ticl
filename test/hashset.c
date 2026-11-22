/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include <stdint.h>

#include "../include/test.h"

[[maybe_unused]] static uint64_t hash_int(int k)
{
    return (uint64_t)k * 2654435769u;
}
#define TICL_HSET_K int
#define TICL_HSET_HASH hash_int
#include "../include/hashset.h"

// TODO: tests land together with the function implementations
TICL_TEST_SUITE(hashset) { (void)tc; }
