/* ticl/args.h
 * Version: v0.1.0
 *
 * Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

/* TODO: when implementing this module, add a fuzz harness for the parser
 * entry point (clang -fsanitize=fuzzer,address, e.g. fuzz/args.c driven by
 * LLVMFuzzerTestOneInput). Parsers are the highest-value fuzzing target in
 * this library.
 */

/* REFERENCES:
 * how easyargs works
 * https://youtu.be/pZUPBraZAps?si=b_kjC0-177TKWIU1
 */
