#!/usr/bin/env bash
# Tests du lot M05.
#  1. selftest du binaire
#  2. --list identique à manifest.json
#  3. chaque cas de tests/cases.json : code retour 0, une ligne JSON sur stdout,
#     sortie comparée à tests/expected/ avec la tolérance du cas
#  4. cas d'erreur du contrat (codes 2 et 3)
#
# Usage : tests/run_tests.sh            (depuis n'importe où)
#         tests/run_tests.sh --regen    régénère tests/expected/ (à utiliser
#                                       seulement après vérification visuelle !)
set -uo pipefail
cd "$(dirname "$0")/.."

BIN=${BIN:-./bin/traitimg-m05}   # BIN=./bin/traitimg-m05-rs pour tester la version Rust
[ -x "$BIN" ] || { echo "binaire absent : lance ./build.sh" >&2; exit 1; }

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
fail=0; ok=0

pass() { ok=$((ok+1)); echo "  ok   $1"; }
ko()   { fail=$((fail+1)); echo "  FAIL $1"; }

echo "== selftest"
if "$BIN" selftest 2>"$TMP/selftest.log" >/dev/null; then pass selftest
else ko selftest; cat "$TMP/selftest.log"; fi

echo "== --list"
if python3 - "$BIN" <<'EOF'
import json, subprocess, sys
listed = json.loads(subprocess.run([sys.argv[1], "--list"], capture_output=True, check=True).stdout)
with open("manifest.json", encoding="utf-8") as f:
    sys.exit(0 if listed == json.load(f) else 1)
EOF
then pass "--list == manifest.json"; else ko "--list == manifest.json"; fi

echo "== cas de tests/cases.json"
python3 - "$BIN" "$TMP" "${1:-}" <<'EOF' > "$TMP/cases.out"
import json, os, shutil, subprocess, sys

binary, tmp, mode = sys.argv[1], sys.argv[2], sys.argv[3]

def read_pnm(path):
    data = open(path, "rb").read()
    tokens, i = [], 0
    while len(tokens) < 4:
        while data[i:i+1].isspace(): i += 1
        if data[i:i+1] == b"#":
            while data[i:i+1] not in (b"\n", b""): i += 1
            continue
        j = i
        while not data[j:j+1].isspace(): j += 1
        tokens.append(data[i:j]); i = j
    return tokens[0], int(tokens[1]), int(tokens[2]), data[i+1:]

with open("tests/cases.json", encoding="utf-8") as f:
    cases = json.load(f)
for n, case in enumerate(cases):
    name = f"{case['algo']} {case.get('params', {})}"
    out = os.path.join(tmp, f"case{n}")
    cmd = [binary, case["algo"], "--in", case["input"], "--out", out]
    for k, v in case.get("params", {}).items():
        cmd += ["--param", f"{k}={str(v).lower() if isinstance(v, bool) else v}"]
    r = subprocess.run(cmd, capture_output=True, text=True)
    lines = r.stdout.splitlines()
    try:
        status = json.loads(lines[0])["status"] if len(lines) == 1 else "bad stdout"
    except Exception:
        status = "bad stdout"
    if r.returncode != 0 or status != "ok":
        print(f"FAIL {name} (code {r.returncode}, {status}) {r.stderr.strip()}"); continue
    problems = []
    for produced, expected in case["expected"].items():
        p = os.path.join(out, produced)
        if mode == "--regen":
            # ne régénère que les références propres au cas (tolérance 0, sous tests/expected/)
            if expected.startswith("tests/expected/") and case.get("tolerance", 0) == 0:
                shutil.copyfile(p, expected)
            continue
        if not os.path.isfile(expected):
            problems.append(f"référence absente {expected}"); continue
        ma, wa, ha, a = read_pnm(p)
        mb, wb, hb, b = read_pnm(expected)
        if (ma, wa, ha) != (mb, wb, hb) or len(a) != len(b):
            problems.append(f"{produced}: format/dimensions différents"); continue
        diff = max((abs(x - y) for x, y in zip(a, b)), default=0)
        if diff > case.get("tolerance", 0):
            problems.append(f"{produced}: écart max {diff} > tolérance {case.get('tolerance', 0)}")
    print(f"FAIL {name} : {'; '.join(problems)}" if problems else f"ok   {name}")
EOF
while IFS= read -r line; do
    case "$line" in ok*) pass "${line#ok   }";; *) ko "${line#FAIL }";; esac
done < "$TMP/cases.out"

echo "== cas d'erreur du contrat"
expect_code() {  # expect_code <code attendu> <description> <args...>
    local want="$1" what="$2"; shift 2
    "$BIN" "$@" >"$TMP/err.out" 2>/dev/null
    local got=$?
    if [ "$got" -eq "$want" ] && grep -q '"status":"error"' "$TMP/err.out" \
       && [ "$(wc -l <"$TMP/err.out")" -eq 1 ]; then pass "$what (code $want)"
    else ko "$what (attendu $want, obtenu $got)"; fi
}
IMG=tests/images/gray256.pgm
expect_code 2 "algorithme inconnu"     nexiste_pas --in "$IMG" --out "$TMP/e"
for ALGO in $(python3 -c 'import json; print(" ".join(a["id"] for a in json.load(open("manifest.json"))["algorithms"]))'); do
    expect_code 3 "$ALGO : image illisible"   "$ALGO" --in "$TMP/absente.pgm" --out "$TMP/e"
    expect_code 2 "$ALGO : paramètre inconnu" "$ALGO" --in "$IMG" --out "$TMP/e" --param foo=1
    expect_code 2 "$ALGO : --in manquant"     "$ALGO" --out "$TMP/e"
    expect_code 2 "$ALGO : --out manquant"    "$ALGO" --in "$IMG"
done
# cas d'erreur spécifiques aux algorithmes
[ -f tests/error_cases.sh ] && . tests/error_cases.sh

echo
echo "OK=$ok FAIL=$fail"
[ "$fail" -eq 0 ]
