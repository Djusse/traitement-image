#!/usr/bin/env bash
# Prépare et lance l'interface de test sur un seul port.
#
#   app/start.sh              compile ce qui manque puis démarre
#   app/start.sh --port 8080  les options sont transmises à app.py
set -euo pipefail

cd "$(dirname "$0")/.."
VENV=app/backend/venv

echo "▸ Compilation des lots"
for script in algos/m[0-9][0-9]/build.sh; do
    lot=$(basename "$(dirname "$script")")
    # Un lot qui ne compile pas ne doit pas empêcher de tester les autres.
    if log=$(bash "$script" 2>&1); then
        echo "  $lot : compilé"
    else
        echo "  $lot : ÉCHEC de build.sh"
        printf '%s\n' "$log" | tail -n 5 | sed 's/^/      /'
    fi
done

if [ ! -x "$VENV/bin/python" ]; then
    echo "▸ Installation du backend"
    python3 -m venv "$VENV"
fi
"$VENV/bin/python" -c 'import flask, flask_cors, PIL, numpy' 2>/dev/null \
    || "$VENV/bin/python" -m pip install -q -r app/backend/requirements.txt

echo "▸ Construction de l'interface"
cd app/frontend
[ -d node_modules ] || npm ci --no-fund --no-audit
npm run build --silent
cd ../backend

exec ./venv/bin/python app.py --serve-frontend "$@"
