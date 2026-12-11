#!/usr/bin/env bash
# algos/m04/build.sh
# Compile le binaire traitimg-m04 (lot M04 — Géométrie et interpolation)
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p bin
gcc -O2 -std=c11 -Wall -Wextra -o bin/traitimg-m04 src/imgio.c src/main.c -lm
chmod +x bin/traitimg-m04
echo "OK -> bin/traitimg-m04"
