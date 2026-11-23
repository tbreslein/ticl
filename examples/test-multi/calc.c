/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later */

// First suite of the multi-TU example: each suite lives in its own
// translation unit, and examples/test-multi/main.c pulls them into one
// binary with one summary.

#include "../../include/test.h"

static int add(int x, int y) { return x + y; }
static int mul(int x, int y) { return x * y; }

TICL_TEST_CASE(addition)
{
    ticl_assert_eq(add(1, 2), 3, "1 + 2 == 3");
    ticl_assert_eq(add(-1, 1), 0, "-1 + 1 == 0");
}

TICL_TEST_CASE(multiplication)
{
    ticl_assert_eq(mul(3, 4), 12, "3 * 4 == 12");
    ticl_assert_gt(mul(2, 5), 9, "2 * 5 > 9");
}

TICL_TEST_SUITE(calc)
{
    TICL_RUN_TEST_CASE(addition);
    TICL_RUN_TEST_CASE(multiplication);
}
