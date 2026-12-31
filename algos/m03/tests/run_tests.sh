#!/usr/bin/env bash
# Tests du lot M03 : selftest, manifeste, cas de référence et codes d'erreur.
set -uo pipefail
cd "$(dirname "$0")/.."

BIN=./bin/traitimg-m03
IMG=tests/images
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
ok=0; fail=0

[ -x "$BIN" ] || ./build.sh || exit 1

pass() { ok=$((ok+1)); }
miss() { fail=$((fail+1)); echo "FAIL $1"; }

# expect <code> <description> <arguments du binaire...>
# Vérifie le code retour et que stdout est une unique ligne JSON cohérente.
expect() {
    local want="$1" what="$2" code; shift 2
    "$BIN" "$@" >"$TMP/stdout" 2>/dev/null
    code=$?
    if [ "$code" -ne "$want" ]; then miss "$what : code $code, attendu $want"; return; fi
    if python3 - "$TMP/stdout" "$want" <<'PY'
import json, sys
lines = open(sys.argv[1], encoding="utf-8").read().splitlines()
want = int(sys.argv[2])
assert len(lines) == 1
data = json.loads(lines[0])
assert data["status"] == ("ok" if want == 0 else "error")
assert want == 0 or (data["code"] == want and data["message"])
PY
    then pass; else miss "$what : stdout non conforme"; fi
}

# 1. selftest et --list
if "$BIN" selftest 2>"$TMP/selftest"; then pass; else miss selftest; cat "$TMP/selftest"; fi
if "$BIN" --list | cmp -s - manifest.json; then pass; else miss "--list différent de manifest.json"; fi

# 2. sorties de référence (tests/cases.json, tolérance comprise)
if python3 ../../tools/run_tests.py --only m03; then pass; else miss "cas de référence"; fi

# 3. bornes et paramètres obligatoires : déduits du manifeste, pour vérifier que
#    le binaire applique bien ce que le manifeste annonce.
while IFS=$'\t' read -r want what args; do
    # shellcheck disable=SC2086 — aucun chemin de test ne contient d'espace
    expect "$want" "$what" $args --out "$TMP/out"
done < <(python3 - <<'PY'
import json
IN = "tests/images/scene_a.pgm"
for algo in json.load(open("manifest.json", encoding="utf-8"))["algorithms"]:
    images = {p["name"]: IN for p in algo["params"] if p["type"].startswith("image")}
    def case(want, what, extra):
        params = " ".join(f"--param {k}={v}" for k, v in {**images, **extra}.items() if v is not None)
        print(want, f"{algo['id']} {what}", f"{algo['id']} --in {IN} {params}", sep="\t")
    case(0, "valeurs par défaut", {})
    case(2, "paramètre inconnu", {"inexistant": 1})
    for p in algo["params"]:
        name = p["name"]
        if name in images:
            case(2, f"sans {name}", {name: None})
            case(3, f"{name} introuvable", {name: "absent.pgm"})
            case(3, f"{name} de taille différente", {name: "tests/images/small.pgm"})
            case(3, f"{name} couleur sur entrée grise", {name: "tests/images/color_a.ppm"})
            continue
        case(2, f"{name}=abc", {name: "abc"})
        case(2, f"{name} vide", {name: ""})
        if "max" in p:
            case(0, f"{name}=min", {name: p["min"]})
            case(0, f"{name}=max", {name: p["max"]})
            case(2, f"{name}<min", {name: p["min"] - 1})
            case(2, f"{name}>max", {name: p["max"] + 1})
        if p["type"] == "int":
            case(2, f"{name} décimal", {name: "1.5"})
        if p["type"] == "float":
            case(2, f"{name} avec virgule", {name: "0,5"})
            case(2, f"{name}=nan", {name: "nan"})
PY
)

# 4. erreurs communes
expect 2 "algorithme inconnu" inconnu --in "$IMG/scene_a.pgm" --out "$TMP/out"
expect 2 "--in absent"  logic_not --out "$TMP/out"
expect 2 "--out absent" logic_not --in "$IMG/scene_a.pgm"
expect 3 "entrée introuvable" logic_not --in absent.pgm --out "$TMP/out"
expect 0 "dossier de sortie imbriqué avec espace" \
    logic_not --in "$IMG/scene_a.pgm" --out "$TMP/a b/c/d"
[ -f "$TMP/a b/c/d/result.pgm" ] && pass || miss "sortie absente du dossier imbriqué"

echo "OK=$ok FAIL=$fail"
[ "$fail" -eq 0 ]
