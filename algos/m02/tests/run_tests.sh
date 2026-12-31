#!/usr/bin/env bash
# Exécute les cas de tests/cases.json du lot M02.
#
# Délègue à tools/run_tests.py (outil commun du chef), qui gère la
# tolérance par pixel décrite au §10.2 du cahier des charges.
# Compile d'abord le lot si le binaire n'existe pas.
set -euo pipefail
cd "$(dirname "$0")/.."

# Ne pas régénérer les .pyc de tools/ (suivis par Git, hors de notre dossier)
export PYTHONDONTWRITEBYTECODE=1

[ -x bin/traitimg-m02 ] || ./build.sh >/dev/null

./bin/traitimg-m02 selftest
exec python3 ../../tools/run_tests.py --only m02 "$@"
