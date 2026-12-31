#!/usr/bin/env bash
# Script de compilation de la version Rust du lot M01 (cargo, aucune crate tierce)
set -euo pipefail

cd "$(dirname "$0")"
if ! command -v cargo > /dev/null; then
    echo "cargo introuvable : installer Rust depuis https://rustup.rs/" >&2
    exit 1
fi

cargo build --release --locked --manifest-path rust/Cargo.toml
mkdir -p bin
cp rust/target/release/traitimg-m01-rs bin/

echo "OK -> bin/traitimg-m01-rs"
