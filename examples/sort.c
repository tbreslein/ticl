/* Copyright © 2026 Tommy Breslein <https://www.codeberg.org/tbreslein>
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include "../include/sort.h"
#include <stdio.h>

// ticl sort works on arrays of any element type; ordering is decided by a
// comparator function pointer, so ascending and descending need no separate
// instantiations, just different comparators.

typedef struct
{
    int x, y;
} Point;

static int cmp_point_x_asc(const void *lhs, const void *rhs)
{
    const Point *a = lhs, *b = rhs;
    return a->x - b->x;
}

static int cmp_point_x_desc(const void *lhs, const void *rhs)
{
    return cmp_point_x_asc(rhs, lhs); // flip arguments to flip order
}

static void print_points(const Point *points, uint64_t len)
{
    for (uint64_t i = 0; i < len; i++)
        printf("{%d, %d} ", points[i].x, points[i].y);
    puts("");
}

int main(void)
{
    Point points[] = {{3, 1}, {1, 2}, {2, 3}, {5, 0}, {4, 4}};
    uint64_t len = sizeof(points) / sizeof(points[0]);

    ticl_sort(points, len, sizeof(Point), cmp_point_x_asc);
    print_points(points, len);
    for (uint64_t i = 1; i < len; i++)
        if (points[i - 1].x > points[i].x)
            return 1;

    ticl_sort(points, len, sizeof(Point), cmp_point_x_desc);
    print_points(points, len);
    for (uint64_t i = 1; i < len; i++)
        if (points[i - 1].x < points[i].x)
            return 1;

    // merge sort is stable and takes a TiclAllocator for its scratch buffer
    TiclAllocator a = ticl_allocator_libc_init();
    if (ticl_merge_sort(points, len, sizeof(Point), cmp_point_x_asc, a) !=
        TiclAllocError_None)
        return 1;
    print_points(points, len);
    for (uint64_t i = 1; i < len; i++)
        if (points[i - 1].x > points[i].x)
            return 1;

    return 0;
}
