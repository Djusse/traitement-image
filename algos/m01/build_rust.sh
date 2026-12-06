#!/bin/bash
# Script de compilation de la version Rust de M01

set -e

echo "🦀 Compilation du lot M01 (Rust)..."

cd rust

# Vérifier que cargo est disponible
if ! command -v cargo &> /dev/null; then
    echo "❌ Erreur : cargo n'est pas installé"
    echo "   Installez Rust depuis : https://rustup.rs/"
    exit 1
fi

# Compilation en mode release
cargo build --release

# Copier le binaire
mkdir -p ../bin
cp target/release/traitimg-m01-rs ../bin/

echo "✅ Compilation terminée : bin/traitimg-m01-rs"
