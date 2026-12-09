#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
flags="-std=c++17 -Wall -Wextra -Werror -pedantic"
"${CXX:-g++}" $flags -O2 budget.cpp -o "$tmp/release"
python3 tests/cli.py "$tmp/release"
"${CXX:-g++}" $flags -O1 -fsanitize=undefined -fno-sanitize-recover=all budget.cpp -o "$tmp/ubsan"
python3 tests/cli.py "$tmp/ubsan"
