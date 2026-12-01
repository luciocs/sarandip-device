#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Builds and runs every host test in test/ with the system C++ compiler (no board, no Arduino).
set -euo pipefail
cd "$(dirname "$0")/.."
CXX=${CXX:-g++}
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
fail=0
for t in test/test_*.cpp; do
  n=$(basename "$t" .cpp)
  if ! "$CXX" -std=c++17 -Wall -Wextra -Werror -Iinclude "$t" -o "$out/$n"; then echo "BUILD FAIL $n"; fail=1; continue; fi
  if ! "$out/$n"; then echo "TEST FAIL $n"; fail=1; fi
done
exit $fail
