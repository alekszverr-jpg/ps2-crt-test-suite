#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
cc -std=c99 -O2 -Wall -Wextra -Werror -Itests/stubs tests/host_tests.c ui_font.c ui_text.c -lm -o "$tmp/host_tests"
if [ "$#" -gt 0 ]; then
    mkdir -p "$1"
    "$tmp/host_tests" "$1"
else
    "$tmp/host_tests"
fi
