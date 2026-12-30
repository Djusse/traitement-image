#!/usr/bin/env bash
# Tests du lot M01 : selftest, manifeste, sorties de référence et codes d'erreur.
#
#   tests/run_tests.sh                          version C
#   BIN=bin/traitimg-m01-rs tests/run_tests.sh  autre binaire (voir run_tests_rust.sh)
set -uo pipefail
cd "$(dirname "$0")/.."

BIN=${BIN:-bin/traitimg-m01}
IMG=tests/images
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
ok=0; fail=0

if [ ! -x "$BIN" ]; then
    case "$BIN" in *-rs) ./build_rust.sh ;; *) ./build.sh ;; esac || exit 1
fi

pass() { ok=$((ok+1)); }
miss() { fail=$((fail+1)); echo "FAIL $1"; }

# expect <code> <description> <arguments du binaire...>
# Vérifie le code retour, stdout (une ligne JSON) et le message sur stderr.
expect() {
    local want="$1" what="$2" code; shift 2
    "$BIN" "$@" >"$TMP/stdout" 2>"$TMP/stderr"
    code=$?
    if [ "$code" -ne "$want" ]; then miss "$what : code $code, attendu $want"; return; fi
    if python3 - "$TMP/stdout" "$TMP/stderr" "$want" 2>/dev/null <<'PY'
import json, sys
lines = open(sys.argv[1], encoding="utf-8").read().splitlines()
errors = open(sys.argv[2], encoding="utf-8").read()
want = int(sys.argv[3])
assert len(lines) == 1
data = json.loads(lines[0])
if want == 0:
    assert data["status"] == "ok" and len(data["outputs"]) == 1 and data["ms"] >= 0
else:
    assert data["status"] == "error" and data["code"] == want and data["message"] and errors
PY
    then pass; else miss "$what : stdout ou stderr non conforme"; fi
}

# 1. selftest et --list (la version Rust ne diffère que par binary et language)
if "$BIN" selftest 2>"$TMP/selftest"; then pass; else miss selftest; cat "$TMP/selftest"; fi
if "$BIN" --list | python3 -c '
import json, sys
listed, manifest = json.load(sys.stdin), json.load(open("manifest.json", encoding="utf-8"))
assert listed.pop("binary") == sys.argv[1]
assert listed.pop("language") == ("rust" if sys.argv[1].endswith("-rs") else "c")
del manifest["binary"], manifest["language"]
assert listed == manifest' "$(basename "$BIN")"
then pass; else miss "--list différent de manifest.json"; fi

# 2. sorties de référence (images à l'octet près, JSON par valeur)
if python3 - "$BIN" "$TMP/cases" <<'PY'
import json, subprocess, sys
from pathlib import Path
binary, out_root = sys.argv[1], Path(sys.argv[2])
bad, cases = 0, json.load(open("tests/cases.json", encoding="utf-8"))
for number, case in enumerate(cases):
    out = out_root / str(number)
    args = [binary, case["algo"], "--in", case["input"], "--out", str(out)]
    for key, value in case["params"].items():
        args += ["--param", f"{key}={value}"]
    run = subprocess.run(args, capture_output=True, text=True)
    problems = [] if run.returncode == 0 else [f"code {run.returncode}"]
    for name, reference in case["expected"].items():
        if problems:
            break
        got, want = (out / name).read_bytes(), Path(reference).read_bytes()
        if json.loads(run.stdout)["outputs"] != [name]:
            problems.append("outputs ne correspond pas au fichier produit")
        if (json.loads(got) != json.loads(want)) if name.endswith(".json") else got != want:
            problems.append(f"{name} différent de {reference}")
    if problems:
        bad += 1
        print("FAIL", case["name"], ":", ", ".join(problems))
print(f"cas de référence : {len(cases) - bad}/{len(cases)}")
sys.exit(bad > 0)
PY
then pass; else miss "cas de référence"; fi

# 3. paramètres : déduits du manifeste, pour vérifier que le binaire applique
#    bien les bornes et les valeurs qu'il annonce.
while IFS=$'\t' read -r want what args; do
    # shellcheck disable=SC2086 — aucun de ces arguments ne contient d'espace
    expect "$want" "$what" $args --out "$TMP/out"
done < <(python3 - <<'PY'
import json
IN = "tests/images/scene_color.ppm"
for algo in json.load(open("manifest.json", encoding="utf-8"))["algorithms"]:
    def case(want, what, params=""):
        print(want, f"{algo['id']} {what}", f"{algo['id']} --in {IN} {params}", sep="\t")
    case(0, "valeurs par défaut")
    case(2, "paramètre inconnu", "--param inexistant=1")
    for p in algo["params"]:
        name = p["name"]
        case(2, f"{name} sans valeur", f"--param {name}")
        case(2, f"{name} fourni deux fois", f"--param {name}={p['default']} " * 2)
        good = p.get("values") or [p["min"], p["max"]]
        wrong = ["", "abc", "1.5"] + ([] if "values" in p else [p["min"] - 1, p["max"] + 1, 2**32 + p["min"]])
        for value in good:
            case(0, f"{name}={value}", f"--param {name}={value}")
        for value in wrong:
            case(2, f"{name}={value}", f"--param {name}={value}")
PY
)

# 4. erreurs communes
printf 'P5\n4 4\n255\n12' > "$TMP/tronquee.pgm"
expect 2 "algorithme inconnu" inconnu --in "$IMG/test_gray.pgm" --out "$TMP/out"
expect 2 "--in absent"  info --out "$TMP/out"
expect 2 "--out absent" info --in "$IMG/test_gray.pgm"
expect 2 "option inconnue" info --in "$IMG/test_gray.pgm" --out "$TMP/out" --verbose
expect 3 "entrée introuvable" info --in absent.pgm --out "$TMP/out"
expect 3 "entrée tronquée" info --in "$TMP/tronquee.pgm" --out "$TMP/out"
for channel in r g b; do
    for algo in histogram stats channel_extract; do
        expect 4 "$algo $channel sur image grise" \
            "$algo" --in "$IMG/test_gray.pgm" --out "$TMP/out" --param "channel=$channel"
    done
done
expect 5 "dossier de sortie impossible" info --in "$IMG/test_gray.pgm" --out "$TMP/tronquee.pgm/x"

# 5. un nom de dossier n'est jamais interprété par un shell
odd="$TMP/a b/\$(touch \"$TMP/injection\")"
expect 0 "dossier imbriqué, espace et caractères spéciaux" info --in "$IMG/test_gray.pgm" --out "$odd"
if [ -f "$odd/info.json" ] && [ ! -e "$TMP/injection" ]; then pass; else miss "dossier de sortie interprété"; fi

echo "OK=$ok FAIL=$fail"
[ "$fail" -eq 0 ]
