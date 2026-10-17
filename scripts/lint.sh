#!/bin/sh
# Runs clang-tidy over the tests and examples (which pull in the headers).
CFLAGS="${CFLAGS:--std=c23 -Wall -Wextra}"

# nix-provided clang-tidy needs the macOS SDK path spelled out
sysroot=""
if command -v xcrun >/dev/null 2>&1; then
    sysroot="-isysroot $(xcrun --show-sdk-path)"
fi

# shellcheck disable=SC2046,SC2086 # CFLAGS and sysroot must word-split
clang-tidy test/*.c examples/*.c -- $CFLAGS $sysroot
