#!/usr/bin/env bash
# algos/m04/tests/run_tests.sh
# Exécute les cas de test du lot M04 et compare les sorties aux références.
set -uo pipefail
cd "$(dirname "$0")/.."

BIN=./bin/traitimg-m04
TMP=$(mktemp -d)
fail=0
ok=0

# Compare deux fichiers PGM/PPM avec tolérance pixel à pixel.
# Utilise Python3 si disponible, sinon cmp strict.
img_compare() {
    local a="$1" b="$2" tol="${3:-0}"
    if [ "$tol" -eq 0 ]; then
        cmp -s "$a" "$b" && return 0 || return 1
    fi
    python3 - "$a" "$b" "$tol" <<'EOF'
import sys

def read_pgm_ppm(path):
    with open(path, 'rb') as f:
        data = f.read()
    lines = []
    i = 0
    while True:
        end = data.index(b'\n', i)
        line = data[i:end].strip()
        i = end + 1
        if not line.startswith(b'#'):
            lines.append(line)
        if len(lines) == 3:
            break
    offset = i
    pixels = list(data[offset:])
    return pixels

try:
    a = read_pgm_ppm(sys.argv[1])
    b = read_pgm_ppm(sys.argv[2])
    tol = int(sys.argv[3])
    if len(a) != len(b):
        sys.exit(1)
    max_diff = max(abs(int(x) - int(y)) for x, y in zip(a, b))
    sys.exit(0 if max_diff <= tol else 1)
except Exception as e:
    print(f"img_compare error: {e}", file=sys.stderr)
    sys.exit(1)
EOF
}

run_case() {
    local algo="$1"
    local expected_file="$2"
    local expected_ref="$3"
    local tolerance="${4:-0}"
    shift 4
    local extra_args=("$@")

    "$BIN" "$algo" --in tests/images/test_gray.pgm --out "$TMP" "${extra_args[@]}" \
        >"$TMP/stdout" 2>"$TMP/stderr"
    local exit_code=$?

    if [ $exit_code -ne 0 ]; then
        echo "FAIL [$algo] exit=$exit_code"
        cat "$TMP/stderr" >&2
        fail=$((fail + 1))
        return
    fi

    # Vérifier que stdout est un JSON valide avec status ok
    if ! grep -q '"status":"ok"' "$TMP/stdout"; then
        echo "FAIL [$algo] stdout ne contient pas status:ok"
        cat "$TMP/stdout"
        fail=$((fail + 1))
        return
    fi

    # Vérifier que le fichier de sortie existe
    if [ ! -f "$TMP/$expected_file" ]; then
        echo "FAIL [$algo] fichier de sortie absent : $expected_file"
        fail=$((fail + 1))
        return
    fi

    # Comparer avec la référence si elle existe
    if [ -f "$expected_ref" ]; then
        if img_compare "$TMP/$expected_file" "$expected_ref" "$tolerance"; then
            echo "OK   [$algo]"
            ok=$((ok + 1))
        else
            echo "FAIL [$algo] sortie différente de $expected_ref (tolérance=$tolerance)"
            fail=$((fail + 1))
        fi
    else
        # Pas encore de référence : on génère
        cp "$TMP/$expected_file" "$expected_ref"
        echo "REF  [$algo] référence créée : $expected_ref"
        ok=$((ok + 1))
    fi
}

# Vérification préalable : le binaire existe
if [ ! -x "$BIN" ]; then
    echo "ERREUR : binaire non trouvé ($BIN). Lance ./build.sh d'abord."
    exit 1
fi

# Vérification préalable : l'image de test existe
if [ ! -f tests/images/test_gray.pgm ]; then
    echo "ERREUR : image de test absente (tests/images/test_gray.pgm)."
    echo "Copie une image PGM grise dans ce dossier pour lancer les tests."
    exit 1
fi

echo "=== Tests M04 — Géométrie et interpolation ==="

run_case resize_nearest result.pgm tests/expected/resize_nearest_x2.pgm   0  --param scale=2.0
run_case resize_nearest result.pgm tests/expected/resize_nearest_x0.5.pgm 0  --param scale=0.5
run_case resize_bilinear result.pgm tests/expected/resize_bilinear_x2.pgm 1  --param scale=2.0
run_case resize_bicubic  result.pgm tests/expected/resize_bicubic_x2.pgm  1  --param scale=2.0
run_case flip            result.pgm tests/expected/flip_h.pgm             0  --param axis=h
run_case flip            result.pgm tests/expected/flip_v.pgm             0  --param axis=v
run_case flip            result.pgm tests/expected/flip_both.pgm          0  --param axis=both
run_case rotate90        result.pgm tests/expected/rotate90_q1.pgm        0  --param quarter=1
run_case rotate90        result.pgm tests/expected/rotate90_q2.pgm        0  --param quarter=2
run_case crop            result.pgm tests/expected/crop_1_1_4_4.pgm             0  --param x=1 --param y=1 --param width=4 --param height=4

echo ""
echo "Résultat : OK=$ok  FAIL=$fail"

rm -rf "$TMP"
[ "$fail" -eq 0 ]
