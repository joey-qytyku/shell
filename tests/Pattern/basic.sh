#!/bin/sh
# SPDX-License-Identifier: ISC
# Copyright 2026 Lela Saxton
set -eu

ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)"
BIN="$ROOT/build/test-pattern"

mkdir -p "$ROOT/build"

${CC:-cc} -std=c11 -Wall -Wextra -Wpedantic \
  -DTESTING_PATTERN=1 \
  "$ROOT/src/pattern.c" -o "$BIN"

"$BIN"

printf '%s\n' 'PASS: pattern matcher assertion suite'