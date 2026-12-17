#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"

echo "Building traitimg-m07..."

mkdir -p bin

gcc -O2 -std=c11 -Wall -Wextra -o bin/traitimg-m07 \
    src/main.c \
    src/imgio.c \
    src/fft.c \
    -lm

chmod +x bin/traitimg-m07

echo "✓ Build successful -> bin/traitimg-m07"
