#!/usr/bin/env bash
# Script de compilation pour le lot M10 (C, gcc + libm uniquement)
set -euo pipefail

cd "$(dirname "$0")"
mkdir -p bin

echo "Compilation du lot M10 (C)..."
gcc -O2 -std=c11 -Wall -Wextra -o bin/traitimg-m10 src/*.c -lm
chmod +x bin/traitimg-m10

echo "OK -> bin/traitimg-m10"
