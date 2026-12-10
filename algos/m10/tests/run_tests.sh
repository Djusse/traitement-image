#!/usr/bin/env bash
# Tests automatisés du lot M10 : selftest, --list, cas de tests/cases.json,
# codes d'erreur et déterminisme. Usage : ./build.sh && tests/run_tests.sh
set -uo pipefail
cd "$(dirname "$0")/.."

BIN=./bin/traitimg-m10
if [ ! -x "$BIN" ]; then
    echo "Binaire absent : lancer ./build.sh d'abord" >&2
    exit 1
fi
fail=0; ok=0
pass() { ok=$((ok + 1)); }
bad()  { echo "FAIL $1"; fail=$((fail + 1)); }

# 1. selftest
if "$BIN" selftest >/dev/null 2>&1; then pass; else bad "selftest"; fi

# 2. --list identique à manifest.json
if cmp -s manifest.json <("$BIN" --list); then pass; else bad "--list différent de manifest.json"; fi

# 3. cas de tests (comparaison pixel à pixel avec tolérance pour les PGM/PPM)
python3 - "$BIN" <<'PY'
import json, pathlib, subprocess, sys, tempfile

binary = sys.argv[1]

def read_pnm(path):
    data = pathlib.Path(path).read_bytes()
    tok, i = [], 0
    while len(tok) < 4:
        while data[i:i+1].isspace(): i += 1
        j = i
        while not data[j:j+1].isspace(): j += 1
        tok.append(data[i:j]); i = j
    return tok[0], tok[1], tok[2], data[i + 1:]

def same(a, b, tol):
    if tol == 0 or not str(a).endswith((".pgm", ".ppm")):
        return pathlib.Path(a).read_bytes() == pathlib.Path(b).read_bytes()
    ma, wa, ha, pa = read_pnm(a); mb, wb, hb, pb = read_pnm(b)
    return (ma, wa, ha) == (mb, wb, hb) and len(pa) == len(pb) and \
        all(abs(x - y) <= tol for x, y in zip(pa, pb))

ok = fail = 0
for case in json.load(open("tests/cases.json", encoding="utf-8")):
    out = pathlib.Path(tempfile.mkdtemp())
    cmd = [binary, case["algo"], "--in", case["input"], "--out", str(out)]
    for k, v in case.get("params", {}).items():
        cmd += ["--param", f"{k}={v}"]
    r = subprocess.run(cmd, capture_output=True, text=True)
    name = case.get("name", case["algo"])
    if r.returncode != 0:
        print(f"FAIL {name} (code {r.returncode}) {r.stderr.strip()}"); fail += 1; continue
    try:
        line = json.loads(r.stdout)           # stdout = une seule ligne JSON
        assert r.stdout.count("\n") == 1 and line["status"] == "ok"
    except Exception:
        print(f"FAIL {name} : stdout invalide : {r.stdout!r}"); fail += 1; continue
    good = True
    for produced, expected in case["expected"].items():
        if not (out / produced).is_file() or not same(out / produced, expected, case.get("tolerance", 0)):
            print(f"FAIL {name} : {produced} différent de {expected}"); good = False
    ok += good; fail += not good
print(f"cas : OK={ok} FAIL={fail}")
sys.exit(1 if fail else 0)
PY
if [ $? -eq 0 ]; then pass; else fail=$((fail + 1)); fi

# 4. paramètres invalides -> code 2 ; entrée illisible -> 3 ; couleur sur image grise -> 4
G=tests/images/test_gray_256.pgm
TMP=$(mktemp -d)
expect() { # code attendu, description, commande...
    local want="$1" what="$2"; shift 2
    "$BIN" "$@" --out "$TMP/e" >/dev/null 2>&1
    local got=$?
    if [ "$got" -eq "$want" ]; then pass; else bad "$what : code $got au lieu de $want"; fi
}
expect 2 "threshold hors bornes"        threshold --in $G --param threshold=256
expect 2 "threshold non entier"         threshold --in $G --param threshold=1.5
expect 2 "thresholds décroissants"      threshold_multi --in $G --param thresholds=170,85
expect 2 "window pair"                  threshold_adaptive --in $G --param window=14
expect 2 "method inconnue"              threshold_adaptive --in $G --param method=foo
expect 2 "k hors bornes"                kmeans --in $G --param k=17
expect 2 "max_iter nul"                 isodata --in $G --param max_iter=0
expect 2 "algorithme inconnu"           inconnu --in $G
expect 3 "image illisible"              otsu --in "$TMP/absente.pgm"
expect 4 "kmeans rgb sur image grise"   kmeans --in $G --param space=rgb

# 5. déterminisme : deux exécutions -> fichiers identiques à l'octet près
for algo in otsu threshold_optimal kmeans; do
    "$BIN" $algo --in $G --out "$TMP/d1" >/dev/null 2>&1
    "$BIN" $algo --in $G --out "$TMP/d2" >/dev/null 2>&1
    if diff -r "$TMP/d1" "$TMP/d2" >/dev/null; then pass; else bad "déterminisme $algo"; fi
    rm -rf "$TMP/d1" "$TMP/d2"
done

rm -rf "$TMP"
echo "OK=$ok FAIL=$fail"
[ "$fail" -eq 0 ]
