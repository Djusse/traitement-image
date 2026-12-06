#!/usr/bin/env bash
# Script de compilation pour le lot MXX
set -euo pipefail

cd "$(dirname "$0")"
mkdir -p bin

echo "🔨 Compilation du lot MXX..."

# VERSION C
# gcc -O2 -std=c11 -Wall -Wextra -o bin/traitimg-mXX src/*.c -lm

# VERSION RUST
# cargo build --release
# cp target/release/traitimg-mXX bin/traitimg-mXX

chmod +x bin/traitimg-mXX

echo "✅ Compilation terminée : bin/traitimg-mXX"
