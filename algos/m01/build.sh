#!/usr/bin/env bash
# Script de compilation pour le lot M01
set -euo pipefail

cd "$(dirname "$0")"
mkdir -p bin

echo "🔨 Compilation du lot M01 (C)..."

gcc -O2 -std=c11 -Wall -Wextra -o bin/traitimg-m01 src/*.c -lm

chmod +x bin/traitimg-m01

echo "✅ Compilation terminée : bin/traitimg-m01"

