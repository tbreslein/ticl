/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include "../include/allocator.h"
#include <stdio.h>

int main(void)
{
    // an allocator bundles a vtable with user data; the libc allocator needs
    // no state and just forwards to malloc/realloc/free
    TiclAllocator a = ticl_allocator_libc_init();

    // allocate a single item
    TiclAllocResult res = ticl_alloc(a, int);
    if (res.err != TiclAllocError_None) {
        fputs("allocation failed\n", stderr);
        return 1;
    }
    int *x = res.ptr;
    *x = 42;
    printf("single: %d\n", *x);
    ticl_free(a, x);

    // allocate an array of n items
    res = ticl_alloc_n(a, int, 4);
    if (res.err != TiclAllocError_None) {
        fputs("allocation failed\n", stderr);
        return 1;
    }
    int *arr = res.ptr;
    for (int i = 0; i < 4; i++) {
        arr[i] = i * i;
    }

    // grow it via the interface directly; old contents are preserved
    res = a.m->realloc(
        a.self, arr, 4 * sizeof(int), 8 * sizeof(int), alignof(int));
    if (res.err != TiclAllocError_None) {
        fputs("reallocation failed\n", stderr);
        ticl_free_n(a, arr, 4);
        return 1;
    }
    arr = res.ptr;
    printf("array:");
    for (int i = 0; i < 4; i++) {
        printf(" %d", arr[i]);
    }
    putchar('\n');
    ticl_free_n(a, arr, 8);

    return 0;
}
