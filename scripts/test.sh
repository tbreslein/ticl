#!/usr/bin/env bash
# Builds every .c file in the given directories with clang and gcc,
# then runs the resulting binaries. Usage: test.sh [dir...] (default: test)
CFLAGS="${CFLAGS:--std=c23 -Wall -Wextra -Wpedantic}"

dirs="$*"
if [ $# -eq 0 ]; then
    dirs="test"
fi

status=0
rm -rf build # flat layout from previous runs collides with per-dir subdirs
for cc in clang gcc; do
    # clang builds run under sanitizers: ASan/UBSan on every platform, plus
    # MSan on Linux (clang has no MSan on macOS). MSan cannot be combined
    # with ASan in one binary, so each config gets its own. gcc builds run
    # without: gcc has no working sanitizers on macOS
    san_list=""
    if [ "$cc" = clang ]; then
        san_list="address,undefined"
        if [ "$(uname -s)" = Linux ]; then
            san_list="$san_list memory"
        fi
    fi
    for dir in $dirs; do
        mkdir -p "build/$cc/$dir"
        for src in "$dir"/*.c; do
            name="$(basename "$src" .c)"
            if [ -z "$san_list" ]; then
                bin="build/$cc/$dir/$name"
                # shellcheck disable=SC2086 # CFLAGS must word-split
                "$cc" $CFLAGS -o "$bin" "$src" || exit 1
                echo "=== $bin ==="
                "$bin" || status=1
            else
                for san in $san_list; do
                    bin="build/$cc/$dir/$name-${san%%,*}"
                    # shellcheck disable=SC2086 # CFLAGS must word-split
                    "$cc" $CFLAGS -fsanitize="$san" -o "$bin" "$src" || exit 1
                    echo "=== $bin ==="
                    # leak detection is off by default on macOS; the libobjc
                    # init noise is suppressed via scripts/lsan.supp
                    ASAN_OPTIONS=detect_leaks=1 \
                    LSAN_OPTIONS=suppressions=scripts/lsan.supp \
                        "$bin" || status=1
                done
            fi
        done
    done
done
exit "$status"
