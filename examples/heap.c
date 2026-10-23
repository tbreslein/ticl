/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

static int cmp_int(int a, int b) { return (a > b) - (a < b); }
#define TICL_HEAP_T int
#define TICL_HEAP_CMP cmp_int
#include "../include/heap.h"
#include <stdio.h>

int main(void) { puts("TODO: example heap"); }
