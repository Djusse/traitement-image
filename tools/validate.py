#!/usr/bin/env python3
"""
tools/validate.py — Valide la conformité d'un lot avant intégration.

Reprend les vérifications du cahier des charges (§10.3) :

  1. `build.sh` compile le binaire (lancé si le binaire est absent, ou avec `--build`) ;
  2. `--list` est un JSON valide et identique à `manifest.json` ;
  3. les identifiants d'algorithmes sont uniques dans tout le dépôt ;
  4. chaque algorithme déclaré répond avec le code retour 0 ;
  5. chaque fichier de sortie déclaré existe réellement dans le dossier `--out` ;
  6. les types de sortie correspondent aux extensions (`.pgm` pour gray/binary, `.ppm` pour rgb) ;
  7. les images `binary` ne contiennent que 0 et 255 ;
  8. une deuxième exécution produit des fichiers identiques (déterminisme) ;
  9. stdout ne contient qu'une seule ligne JSON (aucun message parasite) ;
 10. temps d'exécution < 5 s sur une image 512×512 ;
 11. un paramètre invalide est rejeté avec le code 2 (validation stricte).

Usage :
    python3 tools/validate.py algos/m01
    python3 tools/validate.py m01 --build --verbose
    python3 tools/validate.py algos/m06 --json /tmp/rapport-m06.json

Codes retour : 0 = lot conforme, 1 = au moins un échec, 2 = erreur d'usage.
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
TYPE_EXT = {"gray": {".pgm"}, "binary": {".pgm"}, "rgb": {".ppm"}, "json": {".json"}}
TYPE_MAGIC = {"gray": {"P5", "P2"}, "binary": {"P5", "P2"}, "rgb": {"P6", "P3"}}

CRITERIA = [
    ("build", "build.sh compile le binaire"),
    ("list", "--list valide et identique à manifest.json"),
    ("unique", "identifiants uniques dans le dépôt"),
    ("code0", "chaque algorithme répond avec le code 0"),
    ("outputs", "chaque sortie déclarée existe dans --out"),
    ("extensions", "extension des sorties conforme au type"),
    ("binary", "images binaires limitées à 0 et 255"),
    ("determinism", "deuxième exécution identique (déterminisme)"),
    ("stdout", "stdout = une seule ligne JSON valide"),
    ("timing", "exécution < 5 s sur 512×512"),
    ("params", "paramètre invalide rejeté (code 2)"),
]


# --------------------------------------------------------------------------- #
# Utilitaires généraux
# --------------------------------------------------------------------------- #
def resolve_lot(argument: str) -> Path:
    """Accepte `m01`, `algos/m01` ou un chemin absolu."""
    candidate = Path(argument)
    if candidate.is_dir():
        return candidate.resolve()
    for base in (ALGOS_DIR, ROOT, Path.cwd() / "algos"):
        path = (base / argument).resolve()
        if path.is_dir():
            return path
    raise SystemExit(f"❌ Lot introuvable : {argument}")


def read_json(path: Path):
    """Lit un fichier JSON (None si illisible)."""
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return None


def json_equal(a, b) -> bool:
    return json.dumps(a, sort_keys=True, ensure_ascii=False) == \
        json.dumps(b, sort_keys=True, ensure_ascii=False)


def tail(text: str, lines: int = 4) -> str:
    """Dernières lignes non vides d'un flux."""
    content = [line.strip() for line in (text or "").splitlines() if line.strip()]
    return " | ".join(content[-lines:])


def cli_value(value) -> str:
    """Sérialise une valeur de paramètre comme le ferait l'interface web."""
    if isinstance(value, bool):
        return "true" if value else "false"
    if isinstance(value, float):
        return f"{value:g}"
    return str(value)


def run_binary(binary: Path, args: list[str], cwd: Path, timeout: float):
    """Exécute le binaire, retourne (code, stdout, stderr, durée_ms)."""
    started = time.perf_counter()
    try:
        proc = subprocess.run(
            [str(binary), *args],
            capture_output=True,
            text=True,
            timeout=timeout,
            cwd=str(cwd),
            shell=False,
        )
    except subprocess.TimeoutExpired:
        return 124, "", f"timeout après {timeout:.0f} s", timeout * 1000
    except OSError as exc:
        return 127, "", str(exc), 0.0
    elapsed = (time.perf_counter() - started) * 1000
    return proc.returncode, proc.stdout, proc.stderr, elapsed


def parse_single_json(stdout: str):
    """Vérifie que stdout ne contient qu'une ligne JSON valide."""
    lines = [line for line in (stdout or "").splitlines() if line.strip()]
    if not lines:
        return None, "stdout vide"
    if len(lines) > 1:
        return None, f"{len(lines)} lignes sur stdout (une seule attendue)"
    try:
        payload = json.loads(lines[0])
    except json.JSONDecodeError as exc:
        return None, f"JSON invalide ({exc.msg})"
    if not isinstance(payload, dict):
        return None, "objet JSON attendu"
    return payload, ""


def compare_files(first: Path, second: Path, tolerance: int = 0) -> list[str]:
    """Compare deux fichiers de sortie (pnm pixel à pixel, json, octets)."""
    suffix = first.suffix.lower()
    if suffix in PNM_EXTS:
        try:
            img_a = read_pnm(first)
            img_b = read_pnm(second)
        except (OSError, PnmError) as exc:
            return [f"{first.name} : illisible ({exc})"]
        report = compare_images(img_a, img_b, tolerance)
        if report["identical"]:
            return []
        if not report["dimensions_match"]:
            return [f"{first.name} : dimensions {report['shape_a'][:2]} ≠ {report['shape_b'][:2]}"]
        if not report["channels_match"]:
            return [f"{first.name} : canaux {report['shape_a'][2]} ≠ {report['shape_b'][2]}"]
        return [f"{first.name} : écart max {report['max_diff']} (tolérance {tolerance})"]

    if suffix == ".json":
        try:
            data_a = json.loads(first.read_text(encoding="utf-8"))
            data_b = json.loads(second.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            return [] if first.read_bytes() == second.read_bytes() else [f"{first.name} : JSON illisible/différent"]
        return [] if json_equal(data_a, data_b) else [f"{first.name} : contenu JSON différent"]

    try:
        return [] if first.read_bytes() == second.read_bytes() else [f"{first.name} : contenu différent"]
    except OSError as exc:
        return [f"{first.name} : illisible ({exc})"]


def compare_dirs(first: Path, second: Path) -> list[str]:
    """Compare le contenu de deux dossiers de sortie."""
    names_a = {p.name for p in first.iterdir() if p.is_file()}
    names_b = {p.name for p in second.iterdir() if p.is_file()}
    problems: list[str] = []
    if names_a != names_b:
        problems.append(f"fichiers {sorted(names_a)} ≠ {sorted(names_b)}")
    for name in sorted(names_a & names_b):
        problems.extend(compare_files(first / name, second / name))
    return problems


# --------------------------------------------------------------------------- #
# Manifests et images
# --------------------------------------------------------------------------- #
def diff_manifests(file_manifest: dict, bin_manifest: dict) -> list[str]:
    """Signale les différences entre manifest.json et la sortie de --list."""
    problems: list[str] = []
    for field in ("schema", "group", "binary", "language", "owner"):
        if not json_equal(file_manifest.get(field), bin_manifest.get(field)):
            problems.append(
                f"{field} : {file_manifest.get(field)!r} ≠ {bin_manifest.get(field)!r}"
            )

    file_algos = {a.get("id"): a for a in file_manifest.get("algorithms", []) if a.get("id")}
    bin_algos = {a.get("id"): a for a in bin_manifest.get("algorithms", []) if a.get("id")}
    for algo_id in sorted(set(file_algos) - set(bin_algos)):
        problems.append(f"`{algo_id}` absent de --list")
    for algo_id in sorted(set(bin_algos) - set(file_algos)):
        problems.append(f"`{algo_id}` absent de manifest.json")
    for algo_id in sorted(set(file_algos) & set(bin_algos)):
        if not json_equal(file_algos[algo_id], bin_algos[algo_id]):
            problems.append(f"`{algo_id}` diffère entre manifest.json et --list")
    return problems


def repo_ids(exclude: Path) -> dict[str, list[str]]:
    """Indexe les identifiants d'algorithmes de tous les autres lots."""
    index: dict[str, list[str]] = {}
    for manifest_path in sorted(ALGOS_DIR.glob("m[0-9][0-9]/manifest.json")):
        if manifest_path.parent.resolve() == exclude:
            continue
        manifest = read_json(manifest_path)
        if not isinstance(manifest, dict):
            continue
        for algo in manifest.get("algorithms", []):
            algo_id = algo.get("id")
            if algo_id:
                index.setdefault(algo_id, []).append(manifest_path.parent.name)
    return index


def load_test_images(lot: Path) -> list[Path]:
    """Images disponibles pour valider le lot (tests/images puis shared/images)."""
    images: list[Path] = []
    for directory in (lot / "tests" / "images", ROOT / "shared" / "images"):
        if directory.is_dir():
            images.extend(
                path for path in sorted(directory.iterdir())
                if path.is_file() and path.suffix.lower() in PNM_EXTS
            )
    return images


def image_info(path: Path):
    """(largeur, hauteur, canaux) ou None si illisible."""
    try:
        image = read_pnm(path)
    except (OSError, PnmError):
        return None
    return image.width, image.height, image.channels


def pick_image(images: list[Path], kind: str):
    """Choisit une image compatible avec le type d'entrée déclaré."""
    wanted = 3 if kind == "rgb" else 1
    candidates = [p for p in images if image_info(p) and image_info(p)[2] == wanted]
    if kind == "any":
        candidates = candidates or images
    return candidates[0] if candidates else None


def make_test_image(path: Path, channels: int, size: int = 512, seed: int = 7) -> Path:
    """Génère une image de test déterministe 512×512 (P5 ou P6)."""
    width = height = size
    rows: list[bytes] = []
    for y in range(height):
        row = bytearray(width * channels)
        for x in range(width):
            base = (x * 3 + y * 5 + seed * 11) & 0xFF
            if channels == 1:
                row[x] = base
            else:
                offset = x * 3
                row[offset] = base
                row[offset + 1] = (base * 7 + y * 13) & 0xFF
                row[offset + 2] = (255 - base) & 0xFF
        rows.append(bytes(row))
    magic = "P5" if channels == 1 else "P6"
    header = f"{magic}\n{width} {height}\n255\n".encode("ascii")
    path.write_bytes(header + b"".join(rows))
    return path


def default_params(algo: dict, input_image: Path) -> dict[str, str]:
    """Valeurs par défaut des paramètres, sérialisées pour la CLI."""
    params: dict[str, str] = {}
    for param in algo.get("params") or []:
        name = param.get("name")
        if not name:
            continue
        kind = param.get("type")
        if kind in ("image", "image_list"):
            params[name] = str(input_image)
            continue
        if "default" in param:
            value = param["default"]
        elif kind == "enum":
            values = param.get("values") or [""]
            value = values[0]
        elif kind == "int":
            value = param.get("min", 1)
        elif kind == "float":
            value = param.get("min", 0.0)
        elif kind == "bool":
            value = False
        else:
            value = ""
        params[name] = cli_value(value)
    return params


def inspect_outputs(out_dir: Path, algo: dict) -> tuple[list[str], list[str]]:
    """Contrôle présence, extension et type des sorties déclarées.

    Retourne (problèmes, image binaire à contrôler).
    """
    problems: list[str] = []
    binary_images: list[str] = []
    for output in algo.get("outputs") or []:
        filename = output.get("file")
        if not filename:
            continue
        declared_type = output.get("type", "")
        path = out_dir / filename
        if not path.is_file():
            problems.append(f"{filename} absent de --out")
            continue

        allowed = TYPE_EXT.get(declared_type)
        if allowed and path.suffix.lower() not in allowed:
            problems.append(
                f"{filename} : extension {path.suffix!r} incompatible avec le type {declared_type!r}"
            )
            continue

        if declared_type in TYPE_MAGIC:
            try:
                image = read_pnm(path)
            except (OSError, PnmError) as exc:
                problems.append(f"{filename} : illisible ({exc})")
                continue
            if image.magic not in TYPE_MAGIC[declared_type]:
                problems.append(f"{filename} : magie {image.magic} inattendue pour {declared_type}")
            if declared_type == "binary":
                if any(value not in (0, 255) for value in image.pixels):
                    problems.append(f"{filename} : valeurs hors {{0, 255}}")
    return problems, binary_images


# --------------------------------------------------------------------------- #
# Validation
# --------------------------------------------------------------------------- #
def validate(lot: Path, args) -> tuple[dict, bool]:
    criteria = {key: {"ok": True, "detail": ""} for key, _ in CRITERIA}

    def mark(key: str, ok: bool, detail: str = "") -> None:
        if not ok:
            criteria[key]["ok"] = False
            if detail and not criteria[key]["detail"]:
                criteria[key]["detail"] = detail

    manifest = read_json(lot / "manifest.json")
    if not isinstance(manifest, dict):
        for key, _ in CRITERIA:
            mark(key, False, "manifest.json absent ou illisible")
        return criteria, False

    binary_name = manifest.get("binary") or f"traitimg-{lot.name}"
    binary = lot / "bin" / binary_name
    algorithms = [a for a in manifest.get("algorithms", []) if a.get("id")]

    # 1. build.sh ------------------------------------------------------------
    build_script = lot / "build.sh"
    should_build = args.build or (not binary.is_file() and not args.no_build)
    if not build_script.is_file():
        mark("build", False, "build.sh absent")
    elif args.no_build:
        mark("build", binary.is_file(), "binaire absent et --no-build demandé")
    elif not should_build and binary.is_file():
        print(f"  ·  binaire déjà compilé ({binary.relative_to(ROOT)})")
    else:
        print("  ·  compilation via build.sh…")
        try:
            proc = subprocess.run(
                ["bash", str(build_script)],
                cwd=str(lot),
                capture_output=True,
                text=True,
                timeout=args.build_timeout,
                shell=False,
            )
            built = proc.returncode == 0 and binary.is_file()
            mark("build", built, f"code {proc.returncode} {tail(proc.stderr)}".strip())
        except (OSError, subprocess.TimeoutExpired) as exc:
            mark("build", False, f"exécution impossible ({exc})")

    # 2. --list --------------------------------------------------------------
    bin_manifest = None
    if binary.is_file():
        code, stdout, stderr, _ = run_binary(binary, ["--list"], lot, args.timeout)
        if code != 0:
            mark("list", False, f"--list code {code} {tail(stderr)}".strip())
        else:
            try:
                bin_manifest = json.loads(stdout)
            except json.JSONDecodeError as exc:
                mark("list", False, f"JSON invalide ({exc.msg})")
            else:
                differences = diff_manifests(manifest, bin_manifest)
                mark("list", not differences, "; ".join(differences[:3]))
    else:
        mark("list", False, "binaire absent")

    # 3. identifiants uniques ------------------------------------------------
    ids = [algo["id"] for algo in algorithms]
    duplicates = sorted({algo_id for algo_id in ids if ids.count(algo_id) > 1})
    index = repo_ids(lot)
    conflicts = sorted({algo_id for algo_id in ids if algo_id in index})
    if duplicates:
        mark("unique", False, f"doublons internes : {', '.join(duplicates)}")
    elif conflicts:
        mark("unique", False,
             "déjà déclarés ailleurs : " + ", ".join(f"{a} ({index[a][0]})" for a in conflicts))

    # 4-9. Exécution de chaque algorithme -----------------------------------
    work_root = Path(tempfile.mkdtemp(prefix=f"traitimg-validate-{lot.name}-"))
    images = load_test_images(lot)
    big_images: dict[int, Path] = {}
    algo_reports: list[dict] = []

    try:
        for algo in algorithms:
            algo_id = algo["id"]
            kind = algo.get("input", "any")
            input_image = pick_image(images, kind)
            if input_image is None:
                mark("code0", False, f"{algo_id} : aucune image de test")
                algo_reports.append({"id": algo_id, "ok": False, "ms": 0.0,
                                     "problems": ["aucune image de test"]})
                continue

            params = default_params(algo, input_image)
            out_first = work_root / algo_id / "run1"
            out_second = work_root / algo_id / "run2"
            out_first.mkdir(parents=True)
            out_second.mkdir(parents=True)

            extra: list[str] = []
            for name, value in params.items():
                extra.extend(["--param", f"{name}={value}"])

            code, stdout, stderr, ms = run_binary(
                binary, [algo_id, "--in", str(input_image), "--out", str(out_first), *extra],
                lot, args.timeout,
            )
            problems: list[str] = []

            # 4. code retour
            if code != 0:
                problems.append(f"code {code} {tail(stderr)}".strip())
                mark("code0", False, f"{algo_id} : code {code}")

            # 9. stdout
            payload, stdout_problem = parse_single_json(stdout)
            if stdout_problem:
                problems.append(f"stdout : {stdout_problem}")
                mark("stdout", False, f"{algo_id} : {stdout_problem}")
            elif payload.get("status") != "ok":
                problems.append(f"statut {payload.get('status')!r}")
                mark("stdout", False, f"{algo_id} : statut {payload.get('status')!r}")

            # 5-7. sorties déclarées
            output_problems, _ = inspect_outputs(out_first, algo)
            if output_problems:
                problems.extend(output_problems)
                if any("absent" in p for p in output_problems):
                    mark("outputs", False, f"{algo_id} : {output_problems[0]}")
                if any("extension" in p or "magie" in p for p in output_problems):
                    mark("extensions", False, f"{algo_id} : {output_problems[0]}")
                if any("hors" in p for p in output_problems):
                    mark("binary", False, f"{algo_id} : {output_problems[0]}")

            # 8. déterminisme
            second_code, _, second_stderr, _ = run_binary(
                binary, [algo_id, "--in", str(input_image), "--out", str(out_second), *extra],
                lot, args.timeout,
            )
            if second_code != 0:
                problems.append(f"2e exécution code {second_code}")
                mark("determinism", False, f"{algo_id} : 2e exécution code {second_code}")
            else:
                differences = compare_dirs(out_first, out_second)
                if differences:
                    problems.extend(differences)
                    mark("determinism", False, f"{algo_id} : {differences[0]}")

            # 10. temps sur 512×512
            channels = 3 if kind == "rgb" else 1
            if channels not in big_images:
                big_images[channels] = make_test_image(
                    work_root / f"big_{channels}.pnm", channels
                )
            big_out = work_root / algo_id / "big"
            big_out.mkdir()
            # Les images passées en paramètre doivent suivre la taille de l'entrée
            # (sinon les opérations entre images refusent, à raison, le calcul).
            big_extra: list[str] = []
            for name, value in default_params(algo, big_images[channels]).items():
                big_extra.extend(["--param", f"{name}={value}"])
            big_code, _, big_stderr, big_ms = run_binary(
                binary,
                [algo_id, "--in", str(big_images[channels]), "--out", str(big_out), *big_extra],
                lot, args.timeout,
            )
            if big_code != 0:
                problems.append(f"512×512 : code {big_code}")
                mark("timing", False, f"{algo_id} : 512×512 code {big_code} {tail(big_stderr)}")
            elif big_ms > args.max_ms:
                problems.append(f"{big_ms:.0f} ms sur 512×512")
                mark("timing", False,
                     f"{algo_id} : {big_ms:.0f} ms > {args.max_ms:.0f} ms")

            status = "✅" if not problems else "❌"
            detail = f"  — {'; '.join(problems)}" if problems else ""
            print(f"  {status} {algo_id:20s} {ms:7.1f} ms{detail}")
            if args.verbose and payload:
                print(f"       sorties : {sorted(p.name for p in out_first.iterdir())}")
            algo_reports.append({"id": algo_id, "ok": not problems,
                                 "ms": round(ms, 2), "problems": problems})

        # 11. rejet d'un paramètre invalide
        if algorithms:
            target = next(
                (a for a in algorithms
                 if any(p.get("type") == "int" and "max" in p for p in a.get("params") or [])),
                algorithms[0],
            )
            params = default_params(target, pick_image(images, target.get("input", "any")) or images[0])
            int_param = next(
                (p for p in target.get("params") or [] if p.get("type") == "int" and "max" in p),
                None,
            )
            if int_param:
                params[int_param["name"]] = str(int(int_param["max"]) + 1000)
            else:
                params["__invalide__"] = "1"
            invalid_out = work_root / "invalid"
            invalid_out.mkdir(exist_ok=True)
            extra = []
            for name, value in params.items():
                extra.extend(["--param", f"{name}={value}"])
            input_image = pick_image(images, target.get("input", "any")) or images[0]
            code, _, stderr, _ = run_binary(
                binary, [target["id"], "--in", str(input_image), "--out", str(invalid_out), *extra],
                lot, args.timeout,
            )
            mark("params", code == 2,
                 f"{target['id']} : code {code} au lieu de 2 {tail(stderr)}".strip())
            print(f"  {'✅' if code == 2 else '❌'} rejet d'un paramètre invalide (code {code})")
    finally:
        if args.keep:
            print(f"  ·  fichiers conservés : {work_root}")
        else:
            shutil.rmtree(work_root, ignore_errors=True)

    ok = all(entry["ok"] for entry in criteria.values())
    report = {
        "lot": str(lot.relative_to(ROOT)) if lot.is_relative_to(ROOT) else str(lot),
        "group": manifest.get("group"),
        "binary": str(binary.relative_to(ROOT)) if binary.is_relative_to(ROOT) else str(binary),
        "ok": ok,
        "checks": [
            {"key": key, "label": label, "ok": criteria[key]["ok"],
             "detail": criteria[key]["detail"]}
            for key, label in CRITERIA
        ],
        "algorithms": algo_reports,
    }
    return report, ok


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Valide un lot (build, manifest, sorties, déterminisme, codes retour)."
    )
    parser.add_argument("lot", help="dossier du lot (ex. algos/m01 ou m01)")
    parser.add_argument("--build", action="store_true", help="force la recompilation")
    parser.add_argument("--no-build", action="store_true", help="ne jamais lancer build.sh")
    parser.add_argument("--timeout", type=float, default=10.0,
                        help="timeout d'une exécution en secondes (défaut 10)")
    parser.add_argument("--build-timeout", type=float, default=180.0,
                        help="timeout de build.sh en secondes (défaut 180)")
    parser.add_argument("--max-ms", type=float, default=5000.0,
                        help="durée maximale sur 512×512 en ms (défaut 5000)")
    parser.add_argument("--json", type=Path, help="écrit un rapport JSON")
    parser.add_argument("--keep", action="store_true", help="conserve les fichiers temporaires")
    parser.add_argument("--verbose", action="store_true")
    args = parser.parse_args(argv)

    lot = resolve_lot(args.lot)
    manifest = read_json(lot / "manifest.json") or {}
    group = manifest.get("group") or lot.name.upper()
    count = len(manifest.get("algorithms", []))

    print(f"🔎 Validation de {lot.name} ({group}, {count} algorithme(s))")
    report, ok = validate(lot, args)

    print(f"\n🎯 Bilan — {report['lot']}")
    for check in report["checks"]:
        mark = "✅" if check["ok"] else "❌"
        detail = f" — {check['detail']}" if check["detail"] and not check["ok"] else ""
        print(f"  {mark} {check['label']}{detail}")

    passed = sum(1 for check in report["checks"] if check["ok"])
    algo_ok = sum(1 for algo in report["algorithms"] if algo["ok"])
    total = len(report["algorithms"])
    print(f"\n📊 {passed}/{len(report['checks'])} vérifications, "
          f"{algo_ok}/{total} algorithmes conformes")

    if args.json:
        args.json.write_text(
            json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8"
        )
        print(f"📄 Rapport JSON : {args.json}")

    if not ok:
        print("❌ Lot non conforme")
        return 1
    print("✅ Lot conforme")
    return 0


if __name__ == "__main__":
    sys.exit(main())
