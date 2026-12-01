/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include "../include/bench.h"

// Let's imagine this is the function we would like to benchmark
static int add(int x, int y) { return x + y; }

// Bench cases take no arguments and return void. The body runs once per
// iteration; wrap the result in ticl_bench_consume so the compiler cannot
// optimize the work away.
TICL_BENCH_CASE(add)
{
    int acc = 0;
    for (int i = 0; i < 100; i++)
        acc += add(i, 1);
    ticl_bench_consume(acc);
}

// Configurable like the test main, via ticl_bench_config_ init list:
// .iterations (0 = 1000), .warmup, .color
// (TiclBenchColorAuto / TiclBenchColorForce / TiclBenchColorNo)
TICL_BENCH_MAIN(.iterations = 10000, .warmup = 100) { TICL_RUN_BENCH(add); }
