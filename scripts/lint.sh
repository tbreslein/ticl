#!/bin/sh
# Runs clang-tidy over the tests and examples (which pull in the headers).
CFLAGS="${CFLAGS:--std=c23 -Wall -Wextra -Wpedantic}"
# strict -std=c23 hides MAP_ANONYMOUS in macOS's sys/mman.h
if [ "$(uname -s)" = Darwin ]; then
    CFLAGS="$CFLAGS -D_DARWIN_C_SOURCE"
fi

# nix-provided clang-tidy needs the macOS SDK path spelled out
sysroot=""
if command -v xcrun >/dev/null 2>&1; then
    sysroot="-isysroot $(xcrun --show-sdk-path)"
fi

status=0
for src in test/*.c examples/*.c examples/test-multi/*.c; do
    # one invocation per file: per-directory .clang-tidy configs (like
    # test/.clang-tidy) are only discovered reliably this way
    # shellcheck disable=SC2086 # CFLAGS and sysroot must word-split
    clang-tidy "$src" -- $CFLAGS $sysroot || status=1
done
exit $status
