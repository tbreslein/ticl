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
  Usage example (for a possibly more up-to-date example, check
ticl/examples/test.c:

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
```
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
#define __TICL_ASSERT__(lhs, op, rhs, desc)                                    \
    do {                                                                       \
        if (lhs op rhs) {                                                      \
            __TICL_ASSERT_SUCCESS__(                                           \
                #lhs " " #op " " #rhs, desc, __config, __output);              \
        } else {                                                               \
            __TICL_ASSERT_FAILURE__(#lhs " " #op " " #rhs, __FILE__, __LINE__, \
                desc, __config, __output);                                     \
            if (__config->fail_fast) {                                         \
                return;                                                        \
            }                                                                  \
        }                                                                      \
    } while (0)

#define __TICL_ASSERT_NO_OP__(lhs, op, rhs, desc)                              \
    do {                                                                       \
        if (lhs op rhs) {                                                      \
            __TICL_ASSERT_SUCCESS__(#lhs, desc, __config, __output);           \
        } else {                                                               \
            __TICL_ASSERT_FAILURE__(                                           \
                #lhs, __FILE__, __LINE__, desc, __config, __output);           \
            if (__config->fail_fast) {                                         \
                return;                                                        \
            }                                                                  \
        }                                                                      \
    } while (0)

// === TICL ASSERT MACROS ===
// For most of these, the arguments of the __TICL_ASSERT__ macro tell you what
// the macro tests for

/// lhs == rhs
#define ticl_assert_eq(lhs, rhs, desc) __TICL_ASSERT__(lhs, ==, rhs, desc)

/// lhs != rhs
#define ticl_assert_neq(lhs, rhs, desc) __TICL_ASSERT__(lhs, !=, rhs, desc)

/// lhs > rhs
#define ticl_assert_gt(lhs, rhs, desc) __TICL_ASSERT__(lhs, >, rhs, desc)

/// lhs < rhs
#define ticl_assert_lt(lhs, rhs, desc) __TICL_ASSERT__(lhs, <, rhs, desc)

/// lhs >= rhs
#define ticl_assert_geq(lhs, rhs, desc) __TICL_ASSERT__(lhs, >=, rhs, desc)

/// lhs <= rhs
#define ticl_assert_leq(lhs, rhs, desc) __TICL_ASSERT__(lhs, <=, rhs, desc)

/// tests that two null terminated strings are equal to one another
#define ticl_assert_streq(lhs, rhs, desc)                                      \
    do {                                                                       \
        if (strcmp(lhs, rhs) == 0) {                                           \
            __TICL_ASSERT_SUCCESS__(                                           \
                #lhs " == " #rhs, desc, __config, __output);                   \
        } else {                                                               \
            __TICL_ASSERT_FAILURE__(#lhs " == " #rhs, __FILE__, __LINE__,      \
                desc, __config, __output);                                     \
            if (__config->fail_fast) {                                         \
                return;                                                        \
            }                                                                  \
        }                                                                      \
    } while (0)

/// tests that two null terminated strings are unequal to one another
#define ticl_assert_strneq(lhs, rhs, desc)                                     \
    do {                                                                       \
        if (strcmp(lhs, rhs) != 0) {                                           \
            __TICL_ASSERT_SUCCESS__(                                           \
                #lhs " != " #rhs, desc, __config, __output);                   \
        } else {                                                               \
            __TICL_ASSERT_FAILURE__(#lhs " != " #rhs, __FILE__, __LINE__,      \
                desc, __config, __output);                                     \
            if (__config->fail_fast) {                                         \
                return;                                                        \
            }                                                                  \
        }                                                                      \
    } while (0)

/// just an assert that you can pass an arbitrary expression to that must
/// evaluate to an int or bool
#define ticl_assert(cond, desc) __TICL_ASSERT_NO_OP__(cond, !=, 0, desc)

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
    void __ticl_test_case_##name(                                              \
        const __TICL_TEST_CONFIG__ *__config, __TICL_TEST_OUTPUT__ *__output); \
    void __ticl_test_case_proxy_##name(                                        \
        const __TICL_TEST_CONFIG__ *__config, __TICL_TEST_OUTPUT__ *__output)  \
    {                                                                          \
        __ticl_test_case_##name(__config, __output);                           \
    }                                                                          \
    void __ticl_test_case_##name(                                              \
        const __TICL_TEST_CONFIG__ *__config, __TICL_TEST_OUTPUT__ *__output)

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
    int fail_fast;

    /// enforce colorless output
    int color;

    /// this field only exists to make the main macro work pre C23
    int _ignore_this;
} __TICL_TEST_CONFIG__;

/// Runs the ticl test case `name`. The argument for this macro is the name of a
/// prior `TICL_TEST_CASE` call. May only be called from within the
/// `TICL_TEST_MAIN` macro.
///
/// For usage, see `TICL_TEST_MAIN`.
#define TICL_RUN_TEST_CASE(_name)                                              \
    do {                                                                       \
        if (__tc->len >= MAX_TEST_NUM) {                                       \
            fprintf(stderr,                                                    \
                "Exceeded max number of tests. MAX_TEST_NUM = %d\n",           \
                MAX_TEST_NUM);                                                 \
            exit(1);                                                           \
        }                                                                      \
        __tc->tests[__tc->len++] = (__TICL_TEST__){                            \
            .name = #_name, .fn = __ticl_test_case_proxy_##_name};             \
    } while (0);

/// Custom main function to run ticl test cases using the TICL_RUN_TEST_CASE
/// macro.
#define TICL_TEST_MAIN(...)                                                    \
    void __ticl_test_proxy_main__(__TICL_TEST_CONTAINER__ *__tc);              \
    int main(void)                                                             \
    {                                                                          \
        __TICL_TEST_CONFIG__ config = {._ignore_this = 0, __VA_ARGS__};        \
        int use_color;                                                         \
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
        __TICL_TEST_CONTAINER__ tc = {.len = 0};                               \
        __ticl_test_proxy_main__(&tc);                                         \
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
    void __ticl_test_proxy_main__(__TICL_TEST_CONTAINER__ *__tc)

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
} __TICL_TEST_OUTPUT__;

/// Typedef for test functions
typedef void __TICL_TEST_FN__(
    const __TICL_TEST_CONFIG__ *, __TICL_TEST_OUTPUT__ *);

/// Container for a ticl test
typedef struct
{
    __TICL_TEST_OUTPUT__ output;
    char name[MAX_TEST_NAME_LEN];
    __TICL_TEST_FN__ *fn;
} __TICL_TEST__;

/// Container for all tests
typedef struct
{
    int len;
    __TICL_TEST__ tests[MAX_TEST_NUM];
} __TICL_TEST_CONTAINER__;

// === TICL TEST PRINTING ===
int __TICL_ASSERT_SUCCESS__(const char *const expr,
    const char *const description, const __TICL_TEST_CONFIG__ *c,
    __TICL_TEST_OUTPUT__ *o)
{
    o->succ_assertions++;
    fprintf(stdout, "[ %sSUCCESS%s ]: %s (%s)\n",
        c->color ? _ticl_test_color_bold_green : "",
        c->color ? _ticl_test_color_reset : "", description, expr);
    return 0;
}

int __TICL_ASSERT_FAILURE__(const char *const expr, const char *const file,
    const int line, const char *const description,
    const __TICL_TEST_CONFIG__ *c, __TICL_TEST_OUTPUT__ *o)
{
    o->fail_assertions++;
    fprintf(stderr, "[ %sFAILURE%s ]: %s (%s) ===> assert location: %s:%d\n",
        c->color ? _ticl_test_color_bold_red : "",
        c->color ? _ticl_test_color_reset : "", description, expr, file, line);
    return 1;
}
