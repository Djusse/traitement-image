#!/usr/bin/env bash
# Script de compilation du lot M05 — Convolution et filtres linéaires
# Prérequis : gcc + awk (aucune dépendance externe).
set -euo pipefail

cd "$(dirname "$0")"
mkdir -p bin build

# 1) Le manifeste est embarqué dans le binaire à partir de manifest.json
#    (source unique de vérité : --list affiche exactement ce fichier).
awk 'BEGIN { print "/* Généré par build.sh depuis manifest.json — ne pas éditer */";
             print "static const char MANIFEST_JSON[] =" }
     { gsub(/\\/, "\\\\"); gsub(/"/, "\\\""); print "\"" $0 "\\n\"" }
     END { print ";" }' manifest.json > build/manifest_gen.h

# 2) Compilation
gcc -O2 -std=c11 -Wall -Wextra -Wno-misleading-indentation -Ibuild -o bin/traitimg-m05 src/*.c -lm

chmod +x bin/traitimg-m05
echo "OK -> bin/traitimg-m05" >&2
