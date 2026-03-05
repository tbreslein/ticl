# ticl

Tommy's itty-bitty C library

## modules

| file name                | description                                         |
|--------------------------|-----------------------------------------------------|
| DATA STRUCTURES          |                                                     |
| [ ] allocator.h          | allocators: bump, bump-arenas, scratch-arenas       |
| [ ] string.h             | length based strings                                |
| [ ] dynarray.h           | generic dynamic array                               |
| [ ] single-linked-list.h | generic single linked list                          |
| [ ] doubly-linked-list.h | generic doubly linked list                          |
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
| [ ] test.h               | testing framework                                   |
| [ ] bench.h              | microbenchmark framework                            |

## licensing

This library is licensed under the AGPLv3. The licensing text is located at the
root of this repository in the `LICENSE` file.

```
 * Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
```
