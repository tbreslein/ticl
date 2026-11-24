#!/usr/bin/env bash
# Builds the .c files in the given directories with clang and gcc,
# then runs the resulting binaries. Usage: test.sh [dir...] (default: test)
#
# A directory containing a main.c is built as a single binary linking every
# source in the directory (ticl test suites with one shared summary); other
# directories build one binary per .c file (standalone programs).
CFLAGS="${CFLAGS:--std=c23 -Wall -Wextra -Wpedantic}"
# strict -std=c23 hides MAP_ANONYMOUS in macOS's sys/mman.h
if [ "$(uname -s)" = Darwin ]; then
    CFLAGS="$CFLAGS -D_DARWIN_C_SOURCE"
fi

dirs="$*"
if [ $# -eq 0 ]; then
    dirs="test"
fi

status=0
rm -rf build # flat layout from previous runs collides with per-dir subdirs

# compile_and_run <cc> <sanitizer|""> <output binary> <sources...>
compile_and_run()
{
    local cc="$1" san="$2" bin="$3"
    shift 3
    if [ -n "$san" ]; then
        # shellcheck disable=SC2086 # CFLAGS must word-split
        "$cc" $CFLAGS -fsanitize="$san" -o "$bin" "$@" || exit 1
    else
        # shellcheck disable=SC2086 # CFLAGS must word-split
        "$cc" $CFLAGS -o "$bin" "$@" || exit 1
    fi
    echo "=== $bin ==="
    # leak detection is off by default on macOS; the libobjc init noise is
    # suppressed via scripts/lsan.supp
    ASAN_OPTIONS=detect_leaks=1 \
    LSAN_OPTIONS=suppressions=scripts/lsan.supp \
        "$bin" || status=1
}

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
        if [ -f "$dir/main.c" ]; then
            # one test binary for the whole dir, so ticl summarizes all
            # suites in a single run
            if [ -n "$san_list" ]; then
                for san in $san_list; do
                    compile_and_run "$cc" "$san" \
                        "build/$cc/$dir/tests-${san%%,*}" "$dir"/*.c
                done
            else
                compile_and_run "$cc" "" "build/$cc/$dir/tests" "$dir"/*.c
            fi
        else
            for src in "$dir"/*.c; do
                name="$(basename "$src" .c)"
                if [ -n "$san_list" ]; then
                    for san in $san_list; do
                        compile_and_run "$cc" "$san" \
                            "build/$cc/$dir/$name-${san%%,*}" "$src"
                    done
                else
                    compile_and_run "$cc" "" "build/$cc/$dir/$name" "$src"
                fi
            done
        fi
    done
done
exit "$status"
