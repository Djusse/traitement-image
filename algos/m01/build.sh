#!/usr/bin/env bash
# Script de compilation du lot M01 en C (gcc + outils POSIX uniquement)
set -euo pipefail

cd "$(dirname "$0")"
mkdir -p bin build

# manifest.json est la source unique de `--list` : on le convertit en chaîne C
# pour que les deux ne puissent jamais diverger.
{
    echo "/* Généré par build.sh depuis manifest.json — ne pas éditer. */"
    echo "static const char MANIFEST_JSON[] ="
    sed -e 's/\\/\\\\/g' -e 's/"/\\"/g' -e 's/^/"/' -e 's/$/\\n"/' manifest.json
    echo ";"
} > build/manifest_gen.h

# On tait seulement l'avertissement de mise en page que déclenche imgio.c.
gcc -O2 -std=c11 -Wall -Wextra -Wno-misleading-indentation -Ibuild -o bin/traitimg-m01 src/*.c -lm
chmod +x bin/traitimg-m01

echo "OK -> bin/traitimg-m01"
