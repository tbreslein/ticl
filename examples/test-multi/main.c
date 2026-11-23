/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later */

// One binary, two suites from separate translation units (calc.c, text.c):
// ticl summarizes every suite in a single run. For a single-TU setup, see
// examples/test.c.

#include "../../include/test.h"

TICL_TEST_MAIN()
{
    TICL_RUN_TEST_SUITE(calc);
    TICL_RUN_TEST_SUITE(text);
}
