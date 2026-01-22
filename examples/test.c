/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include "../include/test.h"

// These are a couple of example test functions
// The only important pieces when you write test functions are:
//   - they must not take any arguments
//   - they must return an int indicating failure if the return value is != 0

// Let's imagine this is the function we would like to test
static int add(int x, int y) { return x + y; }

// This macro defines a test case. The argument for this case needs to be a
// valid function name.
// This test will simply succeed, and thus be listed as a successful test
TICL_TEST_CASE(add_success) { ticl_assert_eq(add(1, 1), 2, "1 + 1 == 2"); }

// One of these asserts will fail, so this test function will be listed as
// failed
TICL_TEST_CASE(add_fail)
{
    ticl_assert_gt(add(0, 1), 2, "0 + 1 > 2");
    ticl_assert_gt(add(2, 1), 2, "2 + 1 > 2");
}

// This one's going to fail too
TICL_TEST_CASE(foobar)
{
    ticl_assert_streq("foo", "foo", "\"foo\" == \"foo\"");
    ticl_assert_strneq("bar", "bar", "\"bar\" != \"bar\"");
}

// Your test executable needs a main function. You can write your own, but you
// should probably just use this macro which defines a main function and a bunch
// of boilerplate code to make ticl test work.
// Inside of this function, you call the test cases you want to run using the
// TICL_RUN_TEST_CASE macros. You may also pass arguments to this function to
// configure the tests, as if the argument list was the init list of the
// __TICL_TEST_CONFIG__ struct defined in ticl's test.h. At the time of writing
// this, these are the things you can configure (all default values are 0):
//
// - .fail_fast: set this to 1 in order for any test case to return immediately
//     upon encountering a failed assertion
// - .color: set this to
//   - TiclTestColorAuto: supress color output on TTY
//   - TiclTestColorForce: force color output
//   - TiclTestColorNo: always supress color output
//
// For example, if you wanted to set both of these options, you would call the
// main macro like this:
// TICL_TEST_MAIN(.fail_fast = 1, .color = TiclTestColorNo)
// or if you just wanted to enable fail_fast, then invoke the macro like this:
// TICL_TEST_MAIN(.fail_fast = 1)
TICL_TEST_MAIN()
{
    // register this test case to run. argument must match the name of a test
    // case.
    TICL_RUN_TEST_CASE(add_success);
    TICL_RUN_TEST_CASE(add_fail);
    TICL_RUN_TEST_CASE(foobar);
}
