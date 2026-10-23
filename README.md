# ticl

Tommy's itty-bitty C library

Targets 64-bit systems only: sizes, lengths and capacities are fixed-width
(`uint64_t`) throughout, not `size_t`.

## modules

| file name                | description                                         |
| ------------------------ | --------------------------------------------------- |
| DATA STRUCTURES          |                                                     |
| [x] allocator.h          | allocators: bump, bump-arenas, scratch-arenas       |
| [x] string.h             | length based strings                                |
| [x] dynarray.h           | generic dynamic array                               |
| [x] single-linked-list.h | generic single linked list                          |
| [ ] double-linked-list.h | generic double linked list                          |
| [ ] ring-buffer.h        | generic ring buffer                                 |
| [ ] heap.h               | generic min/max heap                                |
| [ ] hashmap.h            | generic hash map                                    |
| [ ] hashset.h            | generic hash set                                    |
| [ ] intmap.h             | semi-generic array map for constrained integer keys |
| [ ] bitset.h             | semi-generic bit set for constrained integer keys   |
| ALGORITHMS               |                                                     |
| [ ] sort.h               | generic sorting algorithms                          |
| PARSERS                  |                                                     |
| [ ] args.h               | minimal cli args parser                             |
| [ ] yaml.h               | minimal yaml parser, not fully spec-compliant       |
| [ ] markdown.h           | minimal markdown parser, not fully spec-compliant   |
| MISC                     |                                                     |
| [x] test.h               | testing framework                                   |
| [ ] bench.h              | microbenchmark framework                            |

## development

Requires a C23 compiler. The make targets require gnumake (duh), clang, gcc,
clang-tidy, and clang-format:

| command             | description                                   |
| ------------------- | --------------------------------------------- |
| `make all`          | test + examples (default target)              |
| `make test`         | build and run all tests with clang and gcc    |
| `make examples`     | build and run all examples with clang and gcc |
| `make lint`         | run clang-tidy over tests and examples        |
| `make format-check` | verify clang-format compliance                |
| `make format`       | apply clang-format                            |
| `make clean`        | remove build artifacts                        |

Every module has a runnable example in `examples/` and tests in `test/`.

## licensing

This library is licensed under the AGPLv3. The licensing text is located at the
root of this repository in the `LICENSE` file.

```
 * Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
```
