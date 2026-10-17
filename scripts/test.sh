#!/bin/sh
# Builds every .c file in the given directories with clang and gcc,
# then runs the resulting binaries. Usage: test.sh [dir...] (default: test)
CFLAGS="${CFLAGS:--std=c23 -Wall -Wextra}"

dirs="$*"
if [ $# -eq 0 ]; then
    dirs="test"
fi

status=0
rm -rf build # flat layout from previous runs collides with per-dir subdirs
for cc in clang gcc; do
    for dir in $dirs; do
        mkdir -p "build/$cc/$dir"
        for src in "$dir"/*.c; do
            bin="build/$cc/$dir/$(basename "$src" .c)"
            # shellcheck disable=SC2086 # CFLAGS must word-split
            "$cc" $CFLAGS -o "$bin" "$src" || exit 1
            echo "=== $bin ==="
            "$bin" || status=1
        done
    done
done
exit "$status"
