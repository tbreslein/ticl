/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include "../include/test.h"

TICL_TEST_MAIN()
{
    TICL_RUN_TEST_SUITE(allocator);
    TICL_RUN_TEST_SUITE(bitset);
    TICL_RUN_TEST_SUITE(double_linked_list);
    TICL_RUN_TEST_SUITE(dynarray);
    TICL_RUN_TEST_SUITE(hashmap);
    TICL_RUN_TEST_SUITE(hashset);
    TICL_RUN_TEST_SUITE(heap);
    TICL_RUN_TEST_SUITE(intmap);
    TICL_RUN_TEST_SUITE(ring_buffer);
    TICL_RUN_TEST_SUITE(single_linked_list);
    TICL_RUN_TEST_SUITE(sort);
    TICL_RUN_TEST_SUITE(str);
    TICL_RUN_TEST_SUITE(test);
}
