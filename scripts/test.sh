#!/bin/sh
# Builds every test in test/ with clang and gcc, then runs them.
CFLAGS="${CFLAGS:--std=c23 -Wall -Wextra}"

status=0
for cc in clang gcc; do
    mkdir -p "build/$cc"
    for src in test/*.c; do
        bin="build/$cc/$(basename "$src" .c)"
        # shellcheck disable=SC2086 # CFLAGS must word-split
        "$cc" $CFLAGS -o "$bin" "$src" || exit 1
        echo "=== $bin ==="
        "$bin" || status=1
    done
done
exit "$status"
