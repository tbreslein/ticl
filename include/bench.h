/* ticl/bench.h
 * Version: v0.1.0
 *
 * Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

/*
Usage example (see ticl/examples/bench.c):

  ```c
#include "../include/bench.h"

static int add(int x, int y) { return x + y; }

TICL_BENCH_CASE(add)
{
    ticl_bench_consume(add(1, 1));
}

TICL_BENCH_MAIN(.iterations = 10000) { TICL_RUN_BENCH(add); }
```

Configure via TICL_BENCH_MAIN arguments, which are the init list of
ticl_bench_config_:

- .iterations: number of timed iterations per bench case (0 = 1000)
- .warmup: number of untimed warmup iterations (0 = none)
- .color: TiclBenchColorAuto / TiclBenchColorForce / TiclBenchColorNo
*/

#pragma once

#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

#ifndef MAX_BENCH_NAME_LEN
#define MAX_BENCH_NAME_LEN 64
#endif

#ifndef MAX_BENCH_NUM
#define MAX_BENCH_NUM 1024
#endif

#ifndef TICL_BENCH_DEFAULT_ITERATIONS
#define TICL_BENCH_DEFAULT_ITERATIONS 1000
#endif

enum TiclBenchColor
{
    TiclBenchColorAuto = 0,
    TiclBenchColorForce,
    TiclBenchColorNo,
};

/// Config struct you can pass to the TICL_BENCH_MAIN macro to configure how
/// your benchmarks are run
typedef struct
{
    /// number of timed iterations per bench case; 0 selects the default
    int iterations;

    /// number of untimed warmup iterations per bench case
    int warmup;

    /// enforce colorless output
    int color;
} ticl_bench_config_;

/// Defines a single bench case. The argument needs to be a valid C identifier
/// name, because it's concatenated onto a function name. The body runs once
/// per iteration; wrap results in ticl_bench_consume so the compiler cannot
/// optimize the work away.
#define TICL_BENCH_CASE(name) static void ticl_bench_case_##name(void)

/// Runs the bench case `name`, i.e. registers it with the current
/// TICL_BENCH_MAIN. May only be called from within TICL_BENCH_MAIN.
#define TICL_RUN_BENCH(_name)                                                  \
    do {                                                                       \
        if (tc->len >= MAX_BENCH_NUM) {                                        \
            fprintf(stderr,                                                    \
                "Exceeded max number of benches. MAX_BENCH_NUM = %d\n",        \
                MAX_BENCH_NUM);                                                \
            exit(1);                                                           \
        }                                                                      \
        ticl_bench_ b = {.fn = ticl_bench_case_##_name};                       \
        snprintf(b.name, MAX_BENCH_NAME_LEN, "%s", #_name);                    \
        tc->benches[tc->len++] = b;                                            \
    } while (0);

/// Custom main function to run ticl bench cases using the TICL_RUN_BENCH
/// macro.
#define TICL_BENCH_MAIN(...)                                                   \
    void ticl_bench_proxy_main_(ticl_bench_container_ *tc);                    \
    int main(void)                                                             \
    {                                                                          \
        ticl_bench_config_ config = {__VA_ARGS__};                             \
        if (config.iterations <= 0)                                            \
            config.iterations = TICL_BENCH_DEFAULT_ITERATIONS;                 \
        int use_color = 0;                                                     \
        switch (config.color) {                                                \
        case TiclBenchColorAuto: {                                             \
            use_color = (isatty(1) == 1);                                      \
        }; break;                                                              \
        case TiclBenchColorForce: {                                            \
            use_color = 1;                                                     \
        }; break;                                                              \
        case TiclBenchColorNo: {                                               \
            use_color = 0;                                                     \
        }; break;                                                              \
        }                                                                      \
        ticl_bench_container_ tc = {.len = 0};                                 \
        ticl_bench_proxy_main_(&tc);                                           \
        printf("\n%s=== RUNNING TICL_BENCH BENCHMARKS ===%s\n\n",              \
            use_color ? _ticl_bench_color_bold_fg : "",                        \
            use_color ? _ticl_bench_color_reset : "");                         \
        for (int i = 0; i < tc.len; i++) {                                     \
            for (int w = 0; w < config.warmup; w++)                            \
                tc.benches[i].fn();                                            \
            double sum = 0.0;                                                  \
            double min = 0.0;                                                  \
            double max = 0.0;                                                  \
            for (int it = 0; it < config.iterations; it++) {                   \
                struct timespec t0, t1;                                        \
                clock_gettime(CLOCK_MONOTONIC, &t0);                           \
                tc.benches[i].fn();                                            \
                clock_gettime(CLOCK_MONOTONIC, &t1);                           \
                double ns = (double)(t1.tv_sec - t0.tv_sec) * 1e9 +            \
                            (double)(t1.tv_nsec - t0.tv_nsec);                 \
                sum += ns;                                                     \
                if (it == 0 || ns < min)                                       \
                    min = ns;                                                  \
                if (ns > max)                                                  \
                    max = ns;                                                  \
            }                                                                  \
            ticl_bench_report_(tc.benches[i].name, config.iterations, sum,     \
                min, max, use_color);                                          \
        }                                                                      \
        return 0;                                                              \
    }                                                                          \
    void ticl_bench_proxy_main_(ticl_bench_container_ *tc)

// === TICL IMPLEMENTATION ===

#define _ticl_bench_color_reset "\033[0m"
#define _ticl_bench_color_bold_fg "\033[1m"
#define _ticl_bench_color_bold_cyan "\033[1;36m"

/// Keeps a value alive so the compiler cannot optimize the benchmarked work
/// away. Store the result of what you benchmark with this.
#define ticl_bench_consume(x)                                                  \
    do {                                                                       \
        _ticl_bench_sink_ += (x);                                              \
    } while (0)

[[maybe_unused]] static volatile long _ticl_bench_sink_ = 0;

/// Typedef for bench functions
typedef void ticl_bench_fn_(void);

/// Container for a ticl bench
typedef struct
{
    char name[MAX_BENCH_NAME_LEN];
    ticl_bench_fn_ *fn;
} ticl_bench_;

/// Container for all benches
typedef struct
{
    int len;
    ticl_bench_ benches[MAX_BENCH_NUM];
} ticl_bench_container_;

[[maybe_unused]] static inline void ticl_bench_report_(const char *name,
    int iterations, double sum_ns, double min_ns, double max_ns, int use_color)
{
    printf("[ %sBENCH%s ]: %-*s iterations: %d | avg: %8.1f ns | min: %8.1f "
           "ns | max: %8.1f ns\n",
        use_color ? _ticl_bench_color_bold_cyan : "",
        use_color ? _ticl_bench_color_reset : "", MAX_BENCH_NAME_LEN - 8, name,
        iterations, sum_ns / (double)iterations, min_ns, max_ns);
}
