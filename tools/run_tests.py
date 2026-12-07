#!/usr/bin/env python3
"""
tools/run_tests.py — Exécute les cas de test de tous les lots (`tests/cases.json`).

Format d'un cas (cahier des charges §10.2) :

    {
      "algo": "median",
      "input": "tests/images/lena.pgm",                 # relatif au dossier du lot
      "params": { "ksize": 3 },
      "expected": { "result.pgm": "tests/expected/median_k3.pgm" },
      "tolerance": 0
    }

`tolerance` est l'écart absolu maximal autorisé par pixel (0 = octet à octet).
Les fichiers `.pgm`/`.ppm` sont comparés pixel à pixel, les `.json` structurellement,
les autres octet à octet.

Usage :
    python3 tools/run_tests.py
    python3 tools/run_tests.py --only m01
    python3 tools/run_tests.py --json /tmp/rapport-tests.json

Codes retour : 0 = tous les cas passent, 1 = au moins un échec.
"""

from __future__ import annotations

import argparse
import json
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

TOOLS_DIR = Path(__file__).resolve().parent
ROOT = TOOLS_DIR.parent
ALGOS_DIR = ROOT / "algos"

sys.path.insert(0, str(TOOLS_DIR))
from img_compare import PnmError, compare_images, read_pnm  # noqa: E402

PNM_EXTS = {".pgm", ".ppm", ".pnm"}


# --------------------------------------------------------------------------- #
# Découverte des lots et des cas
# --------------------------------------------------------------------------- #
def lot_dirs(only: str | None = None) -> list[Path]:
    """Dossiers de lots contenant un manifest.json."""
    dirs = sorted(
        path for path in ALGOS_DIR.glob("m[0-9][0-9]")
        if path.is_dir() and (path / "manifest.json").is_file()
    )
    if only:
        wanted = only.lower()
        if not wanted.startswith("m"):
            wanted = f"m{wanted}"
        dirs = [path for path in dirs if path.name.lower() == wanted]
        if not dirs:
            raise SystemExit(f"❌ Lot introuvable : {only}")
    return dirs


def find_binary(lot: Path) -> Path | None:
    """Chemin du binaire déclaré dans le manifest du lot."""
    try:
        manifest = json.loads((lot / "manifest.json").read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        manifest = {}
    name = manifest.get("binary") or f"traitimg-{lot.name}"
    binary = lot / "bin" / name
    return binary if binary.is_file() else None


def load_cases(lot: Path) -> tuple[list[dict], str]:
    """Charge tests/cases.json (liste ou objet `{"cases": [...]}`)."""
    path = lot / "tests" / "cases.json"
    if not path.is_file():
        return [], "pas de tests/cases.json"
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except json.JSONDecodeError as exc:
        return [], f"cases.json invalide ({exc.msg})"
    if isinstance(data, dict):
        data = data.get("cases", [])
    if not isinstance(data, list):
        return [], "cases.json doit contenir une liste"
    return [case for case in data if isinstance(case, dict)], ""


# --------------------------------------------------------------------------- #
# Exécution et comparaison
# --------------------------------------------------------------------------- #
def cli_value(value) -> str:
    """Sérialise une valeur de paramètre comme la CLI l'attend."""
    if isinstance(value, bool):
        return "true" if value else "false"
    if isinstance(value, float):
        return f"{value:g}"
    return str(value)


def tail(text: str, lines: int = 3) -> str:
    content = [line.strip() for line in (text or "").splitlines() if line.strip()]
    return " | ".join(content[-lines:])


def compare_files(produced: Path, expected: Path, tolerance: int) -> list[str]:
    """Compare une sortie produite à sa référence."""
    suffix = produced.suffix.lower()
    if suffix in PNM_EXTS:
        try:
            image_a = read_pnm(produced)
            image_b = read_pnm(expected)
        except (OSError, PnmError) as exc:
            return [f"{produced.name} : illisible ({exc})"]
        report = compare_images(image_a, image_b, tolerance)
        if report["identical"]:
            return []
        if not report["dimensions_match"]:
            return [f"{produced.name} : dimensions {report['shape_a'][:2]} ≠ {report['shape_b'][:2]}"]
        if not report["channels_match"]:
            return [f"{produced.name} : canaux {report['shape_a'][2]} ≠ {report['shape_b'][2]}"]
        return [f"{produced.name} : {report['differing_pixels']} pixel(s) au-delà de "
                f"la tolérance {tolerance} (écart max {report['max_diff']})"]

    if suffix == ".json":
        try:
            data_a = json.loads(produced.read_text(encoding="utf-8"))
            data_b = json.loads(expected.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            return [] if produced.read_bytes() == expected.read_bytes() else \
                [f"{produced.name} : JSON illisible/différent"]
        if json.dumps(data_a, sort_keys=True, ensure_ascii=False) == \
                json.dumps(data_b, sort_keys=True, ensure_ascii=False):
            return []
        return [f"{produced.name} : contenu JSON différent"]

    try:
        return [] if produced.read_bytes() == expected.read_bytes() else \
            [f"{produced.name} : contenu différent"]
    except OSError as exc:
        return [f"{produced.name} : illisible ({exc})"]


def run_case(binary: Path, lot: Path, case: dict, work_dir: Path,
             timeout: float) -> tuple[bool, float, list[str]]:
    """Exécute un cas et vérifie code retour, stdout et sorties attendues."""
    problems: list[str] = []
    algo = case.get("algo")
    if not algo:
        return False, 0.0, ["champ `algo` manquant"]

    raw_input = case.get("input")
    if not raw_input:
        return False, 0.0, ["champ `input` manquant"]
    input_path = (lot / raw_input).resolve()
    if not input_path.is_file():
        return False, 0.0, [f"entrée absente : {raw_input}"]

    params = case.get("params") or {}
    expected = case.get("expected") or {}
    tolerance = int(case.get("tolerance", 0))

    work_dir.mkdir(parents=True, exist_ok=True)
    command = [str(binary), algo, "--in", str(input_path), "--out", str(work_dir)]
    for name, value in params.items():
        command.extend(["--param", f"{name}={cli_value(value)}"])

    started = time.perf_counter()
    try:
        proc = subprocess.run(
            command, capture_output=True, text=True,
            timeout=timeout, cwd=str(lot), shell=False,
        )
    except subprocess.TimeoutExpired:
        return False, timeout * 1000, [f"timeout après {timeout:.0f} s"]
    except OSError as exc:
        return False, 0.0, [f"exécution impossible ({exc})"]
    elapsed = (time.perf_counter() - started) * 1000

    if proc.returncode != 0:
        problems.append(f"code retour {proc.returncode} {tail(proc.stderr)}".strip())

    lines = [line for line in (proc.stdout or "").splitlines() if line.strip()]
    if not lines:
        problems.append("stdout vide")
    elif len(lines) > 1:
        problems.append(f"stdout : {len(lines)} lignes (une seule attendue)")
    else:
        try:
            payload = json.loads(lines[0])
        except json.JSONDecodeError:
            problems.append("stdout : JSON invalide")
        else:
            if isinstance(payload, dict) and payload.get("status") not in (None, "ok"):
                problems.append(f"statut {payload.get('status')!r}")

    if not expected:
        problems.append("aucune sortie de référence déclarée dans `expected`")

    for filename, reference in expected.items():
        produced = work_dir / filename
        expected_path = (lot / reference).resolve()
        if not produced.is_file():
            problems.append(f"{filename} absent de --out")
            continue
        if not expected_path.is_file():
            problems.append(f"référence absente : {reference}")
            continue
        problems.extend(compare_files(produced, expected_path, tolerance))

    return not problems, elapsed, problems


# --------------------------------------------------------------------------- #
# Programme principal
# --------------------------------------------------------------------------- #
def case_label(case: dict) -> str:
    label = case.get("name")
    if label:
        return str(label)
    parts = [str(case.get("algo", "?"))]
    params = case.get("params") or {}
    if params:
        rendered = ", ".join(f"{key}={cli_value(value)}" for key, value in params.items())
        parts.append(f"({rendered})")
    return " ".join(parts)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Exécute les cas de test (tests/cases.json) de tous les lots."
    )
    parser.add_argument("--only", help="ne tester qu'un lot (ex. m01)")
    parser.add_argument("--timeout", type=float, default=10.0,
                        help="timeout d'un cas en secondes (défaut 10)")
    parser.add_argument("--json", type=Path, help="écrit un rapport JSON")
    parser.add_argument("--keep", action="store_true", help="conserve les sorties produites")
    parser.add_argument("--verbose", action="store_true")
    args = parser.parse_args(argv)

    print("🧪 Tests des lots")
    results: list[dict] = []
    passed = failed = skipped = 0

    for lot in lot_dirs(args.only):
        cases, note = load_cases(lot)
        binary = find_binary(lot)

        if note:
            print(f"\n📦 {lot.name} — {note}")
            skipped += 1
            results.append({"lot": lot.name, "status": "skipped", "reason": note, "cases": []})
            continue
        if binary is None:
            print(f"\n📦 {lot.name} — ❌ binaire absent (lance build.sh)")
            skipped += 1
            results.append({"lot": lot.name, "status": "skipped",
                            "reason": "binaire absent", "cases": []})
            continue

        print(f"\n📦 {lot.name} — {len(cases)} cas")
        work_root = Path(tempfile.mkdtemp(prefix=f"traitimg-tests-{lot.name}-"))
        lot_results: list[dict] = []
        try:
            for index, case in enumerate(cases, start=1):
                work_dir = work_root / f"case_{index:02d}"
                ok, elapsed, problems = run_case(binary, lot, case, work_dir, args.timeout)
                label = case_label(case)
                if ok:
                    passed += 1
                    print(f"  ✅ {label:38s} {elapsed:7.1f} ms")
                else:
                    failed += 1
                    print(f"  ❌ {label:38s} {elapsed:7.1f} ms  — {'; '.join(problems)}")
                if args.verbose:
                    produced = sorted(
                        path.relative_to(work_dir) for path in work_dir.rglob("*") if path.is_file()
                    )
                    print(f"       fichiers : {produced}")
                lot_results.append({
                    "index": index, "label": label, "ok": ok,
                    "ms": round(elapsed, 2), "problems": problems,
                })
        finally:
            if args.keep:
                print(f"  ·  sorties conservées : {work_root}")
            else:
                shutil.rmtree(work_root, ignore_errors=True)

        ok_count = sum(1 for case in lot_results if case["ok"])
        print(f"  → {ok_count}/{len(lot_results)} cas passés")
        results.append({"lot": lot.name, "status": "ok" if ok_count == len(lot_results) else "failed",
                        "cases": lot_results})

    total = passed + failed
    print(f"\n📊 Résultat global : {passed}/{total} cas passés"
          + (f", {failed} échec(s)" if failed else "")
          + (f", {skipped} lot(s) ignoré(s)" if skipped else ""))

    report = {
        "total": total,
        "passed": passed,
        "failed": failed,
        "skipped": skipped,
        "lots": results,
    }
    if args.json:
        args.json.write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n",
                            encoding="utf-8")
        print(f"📄 Rapport JSON : {args.json}")

    if failed:
        return 1
    if total == 0:
        print("ℹ️  Aucun cas de test trouvé")
    return 0


if __name__ == "__main__":
    sys.exit(main())
