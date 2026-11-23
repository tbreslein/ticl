/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later */

// Second suite of the multi-TU example.

#include <string.h>

#include "../../include/test.h"

TICL_TEST_CASE(string_equality)
{
    ticl_assert_streq("ticl", "ticl", "\"ticl\" == \"ticl\"");
    ticl_assert_strneq("ticl", "sest", "\"ticl\" != \"sest\"");
}

TICL_TEST_CASE(string_length)
{
    ticl_assert_eq(strlen("hello"), 5, "strlen(\"hello\") == 5");
    ticl_assert_eq(strlen(""), 0, "empty string has length 0");
}

TICL_TEST_SUITE(text)
{
    TICL_RUN_TEST_CASE(string_equality);
    TICL_RUN_TEST_CASE(string_length);
}
