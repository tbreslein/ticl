/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include <stdint.h>

#include "../include/allocator.h"
#include "../include/test.h"

static int cmp_int(int a, int b) { return (a > b) - (a < b); }
#define TICL_HEAP_T int
#define TICL_HEAP_CMP cmp_int
#include "../include/heap.h"

// TODO: tests land together with the function implementations

TICL_TEST_MAIN() {}
