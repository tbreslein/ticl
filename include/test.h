/* ticl/test.h
 * Version: v0.1.0
 *
 * Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

// NOTE: this was blatantly ripped off of my previous test framework `sest`:
// codeberg.org/tbreslein/sest. That one compiles under C99, whereas this one
// requires at least C23

/*
Usage example (for possibly more up-to-date examples, check
ticl/examples/test.c for a single-TU setup and ticl/examples/test-multi/
for a multi-TU setup with test suites:

  ```c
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
// ticl_test_config_ struct defined in ticl's test.h. At the time of writing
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
```

To split tests across translation units (one binary, one summary), define a
suite per file with TICL_TEST_SUITE and pull it into the main with
TICL_RUN_TEST_SUITE:

```c
// math.c
TICL_TEST_CASE(add_success) { ticl_assert_eq(add(1, 1), 2, "1 + 1 == 2"); }

TICL_TEST_SUITE(math) { TICL_RUN_TEST_CASE(add_success); }

// main.c
TICL_TEST_MAIN() { TICL_RUN_TEST_SUITE(math); }
```

A full multi-TU setup lives in ticl/examples/test-multi/.
*/

#pragma once

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifndef MAX_TEST_NAME_LEN
#define MAX_TEST_NAME_LEN 64
#endif

#ifndef MAX_TEST_NUM
#define MAX_TEST_NUM 1024
#endif

// === INTERNAL MACROS ===
// helper macros to make ticl_assert_* macros easier to read and write
#define ticl_test_assert_(lhs, op, rhs, desc)                                  \
    do {                                                                       \
        if (lhs op rhs) {                                                      \
            ticl_test_report_success_(#lhs " " #op " " #rhs, desc, cfg, out);  \
        } else {                                                               \
            ticl_test_report_failure_(                                         \
                #lhs " " #op " " #rhs, __FILE__, __LINE__, desc, cfg, out);    \
            if (cfg->fail_fast) {                                              \
                return;                                                        \
            }                                                                  \
        }                                                                      \
    } while (0)

#define ticl_test_assert_no_op_(lhs, op, rhs, desc)                            \
    do {                                                                       \
        if (lhs op rhs) {                                                      \
            ticl_test_report_success_(#lhs, desc, cfg, out);                   \
        } else {                                                               \
            ticl_test_report_failure_(                                         \
                #lhs, __FILE__, __LINE__, desc, cfg, out);                     \
            if (cfg->fail_fast) {                                              \
                return;                                                        \
            }                                                                  \
        }                                                                      \
    } while (0)

// === TICL ASSERT MACROS ===
// For most of these, the arguments of the ticl_test_assert_ macro tell you what
// the macro tests for

/// lhs == rhs
#define ticl_assert_eq(lhs, rhs, desc) ticl_test_assert_(lhs, ==, rhs, desc)

/// lhs != rhs
#define ticl_assert_neq(lhs, rhs, desc) ticl_test_assert_(lhs, !=, rhs, desc)

/// lhs > rhs
#define ticl_assert_gt(lhs, rhs, desc) ticl_test_assert_(lhs, >, rhs, desc)

/// lhs < rhs
#define ticl_assert_lt(lhs, rhs, desc) ticl_test_assert_(lhs, <, rhs, desc)

/// lhs >= rhs
#define ticl_assert_geq(lhs, rhs, desc) ticl_test_assert_(lhs, >=, rhs, desc)

/// lhs <= rhs
#define ticl_assert_leq(lhs, rhs, desc) ticl_test_assert_(lhs, <=, rhs, desc)

/// tests that two null terminated strings are equal to one another
#define ticl_assert_streq(lhs, rhs, desc)                                      \
    do {                                                                       \
        if (strcmp(lhs, rhs) == 0) {                                           \
            ticl_test_report_success_(#lhs " == " #rhs, desc, cfg, out);       \
        } else {                                                               \
            ticl_test_report_failure_(                                         \
                #lhs " == " #rhs, __FILE__, __LINE__, desc, cfg, out);         \
            if (cfg->fail_fast) {                                              \
                return;                                                        \
            }                                                                  \
        }                                                                      \
    } while (0)

/// tests that two null terminated strings are unequal to one another
#define ticl_assert_strneq(lhs, rhs, desc)                                     \
    do {                                                                       \
        if (strcmp(lhs, rhs) != 0) {                                           \
            ticl_test_report_success_(#lhs " != " #rhs, desc, cfg, out);       \
        } else {                                                               \
            ticl_test_report_failure_(                                         \
                #lhs " != " #rhs, __FILE__, __LINE__, desc, cfg, out);         \
            if (cfg->fail_fast) {                                              \
                return;                                                        \
            }                                                                  \
        }                                                                      \
    } while (0)

/// just an assert that you can pass an arbitrary expression to that must
/// evaluate to an int or bool
#define ticl_assert(cond, desc) ticl_test_assert_no_op_(cond, !=, 0, desc)

/// Defines a single test case. The macro argument needs to be a valid C
/// identifier name, because it's being concatenated onto a function name.
///
/// Usage:
///
/// ```c
/// int add(int x, int y) { return x + y; }
///
/// TICL_TEST_CASE(test_add) {
///    ticl_assert_eq(add(1, 1), 2, "1 + 1 == 2");
/// }
/// ```
#define TICL_TEST_CASE(name)                                                   \
    static void ticl_test_case_##name(                                         \
        const ticl_test_config_ *cfg, ticl_test_output_ *out);                 \
    static void ticl_test_case_proxy_##name(                                   \
        const ticl_test_config_ *cfg, ticl_test_output_ *out)                  \
    {                                                                          \
        ticl_test_case_##name(cfg, out);                                       \
    }                                                                          \
    static void ticl_test_case_##name(                                         \
        const ticl_test_config_ *cfg, ticl_test_output_ *out)

enum TiclTestColor
{
    TiclTestColorAuto = 0,
    TiclTestColorForce,
    TiclTestColorNo,
};

/// Config struct you can pass to the TICL_TEST_MAIN macro to configure how your
/// tests are run
typedef struct
{
    /// exit the test immediately after the first failed assertion
    bool fail_fast;

    /// enforce colorless output
    int color;
} ticl_test_config_;

/// Runs the ticl test case `name`. The argument for this macro is the name of a
/// prior `TICL_TEST_CASE` call. May only be called from within the
/// `TICL_TEST_MAIN` macro.
///
/// For usage, see `TICL_TEST_MAIN`.
#define TICL_RUN_TEST_CASE(_name)                                              \
    do {                                                                       \
        if (tc->len >= MAX_TEST_NUM) {                                         \
            fprintf(stderr,                                                    \
                "Exceeded max number of tests. MAX_TEST_NUM = %d\n",           \
                MAX_TEST_NUM);                                                 \
            exit(1);                                                           \
        }                                                                      \
        ticl_test_ t = {.fn = ticl_test_case_proxy_##_name};                   \
        snprintf(t.name, MAX_TEST_NAME_LEN, "%s%s", tc->prefix, #_name);       \
        tc->tests[tc->len++] = t;                                              \
    } while (0);

/// Defines a test suite: a group of TICL_RUN_TEST_CASE registrations that a
/// TICL_TEST_MAIN in another translation unit pulls in via TICL_RUN_TEST_SUITE,
/// so a single test binary can summarize every suite in one run. Test case
/// names registered inside a suite are prefixed with the suite name.
#define TICL_TEST_SUITE(_name)                                                 \
    void ticl_test_suite_##_name(ticl_test_container_ *tc);                    \
    void ticl_test_suite_##_name(ticl_test_container_ *tc)

/// Registers the suite `name` (defined with TICL_TEST_SUITE in another
/// translation unit) into the current TICL_TEST_MAIN. May only be called from
/// within the TICL_TEST_MAIN macro.
#define TICL_RUN_TEST_SUITE(_name)                                             \
    do {                                                                       \
        extern void ticl_test_suite_##_name(ticl_test_container_ *);           \
        tc->prefix = #_name ".";                                               \
        ticl_test_suite_##_name(tc);                                           \
    } while (0)

/// Custom main function to run ticl test cases using the TICL_RUN_TEST_CASE
/// macro.
#define TICL_TEST_MAIN(...)                                                    \
    void ticl_test_proxy_main_(ticl_test_container_ *tc);                      \
    int main(void)                                                             \
    {                                                                          \
        ticl_test_config_ config = {__VA_ARGS__};                              \
        int use_color = 0;                                                     \
        printf("color = %d\n", config.color);                                  \
        switch (config.color) {                                                \
        case TiclTestColorAuto: {                                              \
            use_color = (isatty(1) == 1);                                      \
        }; break;                                                              \
        case TiclTestColorForce: {                                             \
            use_color = 0;                                                     \
        }; break;                                                              \
        case TiclTestColorNo: {                                                \
            use_color = 1;                                                     \
        }; break;                                                              \
        }                                                                      \
        ticl_test_container_ tc = {.len = 0};                                  \
        ticl_test_proxy_main_(&tc);                                            \
        printf("\n%s=== STARTING TICL_TEST TESTS ===%s\n\n",                   \
            use_color ? _ticl_test_color_bold_fg : "",                         \
            use_color ? _ticl_test_color_reset : "");                          \
        int num_fail_tests = 0;                                                \
        int num_succ_tests = 0;                                                \
        int num_fail_asserts = 0;                                              \
        int num_succ_asserts = 0;                                              \
        for (int i = 0; i < tc.len; i++) {                                     \
            printf("  >>> Test case: %s\n", tc.tests[i].name);                 \
            (tc.tests[i].fn)(&config, &tc.tests[i].output);                    \
            num_succ_asserts += tc.tests[i].output.succ_assertions;            \
            num_succ_tests += tc.tests[i].output.succ_assertions > 0;          \
            num_fail_asserts += tc.tests[i].output.fail_assertions;            \
            num_fail_tests += tc.tests[i].output.fail_assertions > 0;          \
            puts("");                                                          \
        }                                                                      \
        printf("\n%s=== TICL_TEST TEST SUMMARY ===%s\n\n",                     \
            use_color ? _ticl_test_color_bold_fg : "",                         \
            use_color ? _ticl_test_color_reset : "");                          \
        printf("%sTests run: %d%s\n",                                          \
            use_color ? _ticl_test_color_bold_fg : "", tc.len,                 \
            use_color ? _ticl_test_color_reset : "");                          \
        printf("%sPassed: %d%s (%d successfull assertions)\n",                 \
            use_color ? _ticl_test_color_bold_green : "", num_succ_tests,      \
            use_color ? _ticl_test_color_reset : "", num_succ_asserts);        \
        printf("%sFailed: %d%s (%d failed assertions)\n",                      \
            use_color ? _ticl_test_color_bold_red : "", num_fail_tests,        \
            use_color ? _ticl_test_color_reset : "", num_fail_asserts);        \
        if (num_fail_tests > 0) {                                              \
            puts("\nThe following tests failed");                              \
            for (int i = 0; i < tc.len; i++) {                                 \
                if (tc.tests[i].output.fail_assertions > 0) {                  \
                    printf("  - %s | %d failed assertions\n",                  \
                        tc.tests[i].name, tc.tests[i].output.fail_assertions); \
                }                                                              \
            }                                                                  \
        }                                                                      \
        return num_fail_tests > 0;                                             \
    }                                                                          \
    void ticl_test_proxy_main_(ticl_test_container_ *tc)

// This is where the "user" stuff ends, now come the implementation details
// === TICL IMPLEMENTATION ===

#define _ticl_test_color_reset "\033[0m"
#define _ticl_test_color_bold_green "\033[1;32m"
#define _ticl_test_color_bold_red "\033[1;31m"
#define _ticl_test_color_bold_blue "\033[1;34m"
#define _ticl_test_color_bold_magenta "\033[1;35m"
#define _ticl_test_color_bold_fg "\033[1m"

/// Container for the number of successful and failed test assertions
typedef struct
{
    /// number of successful assertions
    int succ_assertions;

    /// number of failed assertions
    int fail_assertions;
} ticl_test_output_;

/// Typedef for test functions
typedef void ticl_test_fn_(const ticl_test_config_ *, ticl_test_output_ *);

/// Container for a ticl test
typedef struct
{
    ticl_test_output_ output;
    char name[MAX_TEST_NAME_LEN];
    ticl_test_fn_ *fn;
} ticl_test_;

/// Container for all tests
typedef struct
{
    int len;

    /// name prefix applied to subsequently registered test cases, set by
    /// TICL_RUN_TEST_SUITE so summaries can tell suites apart
    const char *prefix;
    ticl_test_ tests[MAX_TEST_NUM];
} ticl_test_container_;

// === TICL TEST PRINTING ===
[[maybe_unused]] static inline int ticl_test_report_success_(
    const char *const expr, const char *const description,
    const ticl_test_config_ *c, ticl_test_output_ *o)
{
    o->succ_assertions++;
    fprintf(stdout, "[ %sSUCCESS%s ]: %s (%s)\n",
        c->color ? _ticl_test_color_bold_green : "",
        c->color ? _ticl_test_color_reset : "", description, expr);
    return 0;
}

[[maybe_unused]] static inline int ticl_test_report_failure_(
    const char *const expr, const char *const file, const int line,
    const char *const description, const ticl_test_config_ *c,
    ticl_test_output_ *o)
{
    o->fail_assertions++;
    fprintf(stderr, "[ %sFAILURE%s ]: %s (%s) ===> assert location: %s:%d\n",
        c->color ? _ticl_test_color_bold_red : "",
        c->color ? _ticl_test_color_reset : "", description, expr, file, line);
    return 1;
}
