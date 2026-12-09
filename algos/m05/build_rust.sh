#!/usr/bin/env bash
# Compilation de la version Rust du lot M05 -> bin/traitimg-m05-rs
# Prérequis : cargo (https://rustup.rs/). Aucune crate externe.
# Le binaire officiel du manifeste reste la version C (build.sh).
set -euo pipefail
cd "$(dirname "$0")"
command -v cargo >/dev/null || { echo "cargo absent : installer Rust depuis https://rustup.rs/" >&2; exit 1; }
mkdir -p bin
(cd rust && cargo build --release --quiet)
cp rust/target/release/traitimg-m05-rs bin/traitimg-m05-rs
chmod +x bin/traitimg-m05-rs
echo "OK -> bin/traitimg-m05-rs" >&2
