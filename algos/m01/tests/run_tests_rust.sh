#!/usr/bin/env bash
# Mêmes tests que la version C, puis comparaison des deux binaires à l'octet près.
set -uo pipefail
cd "$(dirname "$0")/.."

BIN=bin/traitimg-m01-rs tests/run_tests.sh || exit 1
[ -x bin/traitimg-m01 ] || ./build.sh || exit 1

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
python3 - "$TMP" <<'PY'
import json, subprocess, sys
from pathlib import Path
root, different = Path(sys.argv[1]), 0
cases = json.load(open("tests/cases.json", encoding="utf-8"))
for number, case in enumerate(cases):
    produced = []
    for binary in ("traitimg-m01", "traitimg-m01-rs"):
        out = root / binary / str(number)
        args = [f"bin/{binary}", case["algo"], "--in", case["input"], "--out", str(out)]
        for key, value in case["params"].items():
            args += ["--param", f"{key}={value}"]
        subprocess.run(args, check=True, stdout=subprocess.DEVNULL)
        produced.append({f.name: f.read_bytes() for f in out.iterdir()})
    if produced[0] != produced[1]:
        different += 1
        print("FAIL sorties C et Rust différentes :", case["name"])
print(f"sorties identiques en C et en Rust : {len(cases) - different}/{len(cases)}")
sys.exit(different > 0)
PY
