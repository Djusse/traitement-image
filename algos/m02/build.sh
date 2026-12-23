#!/usr/bin/env bash
# Script de compilation pour le lot M02
set -euo pipefail

cd "$(dirname "$0")"
mkdir -p bin build

echo "🔨 Compilation du lot M02..."

# 1. manifest.json -> build/manifest_gen.h
#    --list doit afficher EXACTEMENT manifest.json : on l'embarque dans le
#    binaire à chaque compilation, il ne peut donc jamais être désynchronisé.
#    Chaque ligne devient une chaîne C ("\" et '"' échappés, '?' aussi pour
#    éviter les trigraphes). build/ est ignoré par Git.
{
  echo '/* Généré par build.sh depuis manifest.json : ne pas éditer. */'
  echo 'static const char MANIFEST_JSON[] ='
  sed -e 's/\\/\\\\/g' -e 's/"/\\"/g' -e 's/?/\\?/g' -e 's/^/"/' -e 's/$/\\n"/' manifest.json
  echo ';'
} > build/manifest_gen.h

# 2. Compilation C (libc + libm uniquement)
gcc -O2 -std=c11 -Wall -Wextra -Ibuild -o bin/traitimg-m02 src/*.c -lm

chmod +x bin/traitimg-m02

echo "✅ Compilation terminée : bin/traitimg-m02"
