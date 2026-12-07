#!/usr/bin/env python3
"""
tools/scan.py — Construit `registry.json` à partir des lots `algos/mXX`.

Pour chaque lot :
  1. lit `algos/mXX/manifest.json` ;
  2. si `bin/traitimg-mXX` existe, interroge `--list` (source de vérité du contrat) ;
  3. compare manifest fichier / sortie binaire et signale les écarts ;
  4. agrège le tout dans `registry.json` (lu par le backend web).

Usage :
    python3 tools/scan.py                 # tous les lots
    python3 tools/scan.py --only m01      # un lot précis
    python3 tools/scan.py --check         # ne rien écrire, code retour != 0 si problème

Codes retour : 0 = OK, 1 = au moins un lot en erreur.
"""

from __future__ import annotations

import argparse
import json
import subprocess
import sys
from datetime import datetime, timezone
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ALGOS_DIR = ROOT / "algos"
DEFAULT_OUTPUT = ROOT / "registry.json"

# Libellés des lots (cahier des charges §7)
GROUP_LABELS = {
    "M01": "Socle : I/O, statistiques, conversions",
    "M02": "Transformations ponctuelles et histogramme",
    "M03": "Arithmétique et logique entre images",
    "M04": "Géométrie et interpolation",
    "M05": "Convolution et filtres linéaires",
    "M06": "Filtres non linéaires et bruit",
    "M07": "Transformée de Fourier et filtrage spectral",
    "M08": "Contours : dérivées premières",
    "M09": "Contours : dérivées secondes et Hough",
    "M10": "Segmentation par seuillage et k-moyennes",
    "M11": "Segmentation en régions et images binaires",
    "M12": "Morphologie mathématique",
}

REQUIRED_ALGO_FIELDS = ("id", "label", "input", "outputs", "params")


def lot_dirs(only: str | None = None) -> list[Path]:
    """Liste les dossiers de lots existants (m01, m02, ...)."""
    dirs = sorted(p for p in ALGOS_DIR.glob("m[0-9][0-9]") if p.is_dir())
    if only:
        wanted = only.lower()
        if not wanted.startswith("m"):
            wanted = f"m{wanted}"
        dirs = [d for d in dirs if d.name.lower() == wanted]
        if not dirs:
            raise SystemExit(f"❌ Lot introuvable : {only}")
    # Les lots pas encore démarrés (dossier vide) sont ignorés
    return [d for d in dirs if any(d.iterdir())]


def read_manifest_file(lot_dir: Path) -> dict | None:
    """Lit algos/mXX/manifest.json."""
    path = lot_dir / "manifest.json"
    if not path.is_file():
        return None
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except json.JSONDecodeError as exc:
        print(f"  ⚠️  manifest.json invalide ({exc})")
        return None


def query_binary(binary: Path, timeout: float = 10.0) -> tuple[dict | None, str]:
    """Exécute `traitimg-mXX --list` et retourne (manifest, erreur)."""
    if not binary.is_file():
        return None, "binaire absent"
    try:
        proc = subprocess.run(
            [str(binary), "--list"],
            capture_output=True,
            text=True,
            timeout=timeout,
            cwd=str(binary.parent.parent),
            shell=False,
        )
    except (OSError, subprocess.TimeoutExpired) as exc:
        return None, f"exécution impossible ({exc})"

    if proc.returncode != 0:
        tail = (proc.stderr or proc.stdout or "").strip().splitlines()[-1:] or [""]
        return None, f"--list a retourné {proc.returncode} ({tail[0]})"

    raw = proc.stdout.strip()
    if not raw:
        return None, "--list n'a rien écrit sur stdout"
    try:
        return json.loads(raw), ""
    except json.JSONDecodeError:
        return None, "--list n'a pas produit un JSON valide"


def compare_manifests(file_manifest: dict, bin_manifest: dict) -> list[str]:
    """Compare les algorithmes des deux sources (ids, statut, params)."""
    problems: list[str] = []

    def index(manifest: dict) -> dict[str, dict]:
        return {a.get("id"): a for a in manifest.get("algorithms", []) if a.get("id")}

    file_algos = index(file_manifest)
    bin_algos = index(bin_manifest)

    for algo_id in sorted(set(file_algos) - set(bin_algos)):
        problems.append(f"algorithme `{algo_id}` présent dans manifest.json mais absent de --list")
    for algo_id in sorted(set(bin_algos) - set(file_algos)):
        problems.append(f"algorithme `{algo_id}` renvoyé par --list mais absent de manifest.json")

    for algo_id in sorted(set(file_algos) & set(bin_algos)):
        fa, ba = file_algos[algo_id], bin_algos[algo_id]
        if fa.get("status") != ba.get("status"):
            problems.append(f"`{algo_id}` : status {fa.get('status')!r} ≠ {ba.get('status')!r} (--list)")
        file_params = sorted(p.get("name") for p in fa.get("params") or [])
        bin_params = sorted(p.get("name") for p in ba.get("params") or [])
        if file_params != bin_params:
            problems.append(f"`{algo_id}` : params {file_params} ≠ {bin_params} (--list)")
    return problems


def validate_manifest(manifest: dict, source: str) -> list[str]:
    """Vérifie les champs minimaux du descripteur."""
    problems: list[str] = []
    if manifest.get("schema") != 1:
        problems.append(f"{source} : `schema` devrait valoir 1")
    for field in ("group", "binary", "algorithms"):
        if field not in manifest:
            problems.append(f"{source} : champ `{field}` manquant")
    algorithms = manifest.get("algorithms")
    if not isinstance(algorithms, list) or not algorithms:
        problems.append(f"{source} : aucun algorithme déclaré")
        return problems
    seen: set[str] = set()
    for algo in algorithms:
        algo_id = algo.get("id", "<sans id>")
        for field in REQUIRED_ALGO_FIELDS:
            if field not in algo:
                problems.append(f"{source} : algorithme `{algo_id}` sans `{field}`")
        if algo_id in seen:
            problems.append(f"{source} : algorithme `{algo_id}` en double")
        seen.add(algo_id)
        outputs = algo.get("outputs") or []
        if not outputs:
            problems.append(f"{source} : `{algo_id}` ne déclare aucune sortie")
        for param in algo.get("params") or []:
            if "name" not in param or "type" not in param:
                problems.append(f"{source} : `{algo_id}` paramètre incomplet {param!r}")
            if param.get("type") == "enum" and not param.get("values"):
                problems.append(f"{source} : `{algo_id}` paramètre enum `{param.get('name')}` sans values")
    return problems


def scan_lot(lot_dir: Path) -> tuple[dict | None, list[str], list[str]]:
    """Scanne un lot. Retourne (groupe, avertissements, erreurs)."""
    warnings: list[str] = []
    errors: list[str] = []
    manifest = read_manifest_file(lot_dir)
    if manifest is None:
        errors.append("manifest.json absent ou illisible")
        return None, warnings, errors

    errors.extend(validate_manifest(manifest, "manifest.json"))

    binary_name = manifest.get("binary") or f"traitimg-{lot_dir.name}"
    binary = lot_dir / "bin" / binary_name
    available = binary.is_file()
    bin_manifest: dict | None = None

    if available:
        bin_manifest, err = query_binary(binary)
        if err:
            errors.append(f"--list : {err}")
        else:
            errors.extend(validate_manifest(bin_manifest, "--list"))
            warnings.extend(compare_manifests(manifest, bin_manifest))
    else:
        warnings.append(f"binaire non compilé ({binary.relative_to(ROOT)}), manifest.json utilisé")

    data = bin_manifest if (bin_manifest and not errors) else manifest
    group_id = data.get("group") or lot_dir.name.upper()

    algorithms = []
    for algo in data.get("algorithms", []):
        enriched = dict(algo)
        enriched["group"] = group_id
        enriched["binary"] = binary_name
        enriched["available"] = available
        enriched.setdefault("status", "obligatoire")
        enriched.setdefault("params", [])
        enriched.setdefault("outputs", [])
        algorithms.append(enriched)

    group = {
        "id": group_id,
        "label": GROUP_LABELS.get(group_id, data.get("group") or group_id),
        "owner": data.get("owner", ""),
        "language": data.get("language", ""),
        "binary": binary_name,
        "path": str(lot_dir.relative_to(ROOT)),
        "available": available,
        "algorithm_count": len(algorithms),
        "algorithms": algorithms,
    }
    return group, warnings, errors


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Génère registry.json à partir des lots.")
    parser.add_argument("--only", help="ne scanner qu'un lot (ex. m01)")
    parser.add_argument("--output", type=Path, default=DEFAULT_OUTPUT, help="fichier de sortie")
    parser.add_argument("--check", action="store_true", help="ne pas écrire, échouer si erreur")
    args = parser.parse_args(argv)

    print(f"🔍 Scan de {ALGOS_DIR}…")
    groups: list[dict] = []
    total_warnings = 0
    failed = False

    for lot_dir in lot_dirs(args.only):
        print(f"\n📦 {lot_dir.name}")
        group, warnings, errors = scan_lot(lot_dir)
        for warning in warnings:
            print(f"  ⚠️  {warning}")
        for error in errors:
            print(f"  ❌ {error}")
        total_warnings += len(warnings)
        if group is not None:
            groups.append(group)
            count = group["algorithm_count"]
            state = "✅" if group["available"] else "🟡"
            print(f"  {state} {count} algorithme(s) — {group['label']}")
        if errors:
            failed = True

    total_algos = sum(g["algorithm_count"] for g in groups)
    print(f"\n📊 {len(groups)} lot(s), {total_algos} algorithme(s), {total_warnings} avertissement(s)")

    if args.check:
        if failed:
            print("❌ Scan en échec (--check)")
            return 1
        return 0

    registry = {
        "schema": 1,
        "generated_at": datetime.now(timezone.utc).isoformat(timespec="seconds"),
        "source": str(ALGOS_DIR.relative_to(ROOT)),
        "total_groups": len(groups),
        "total_algorithms": total_algos,
        "groups": groups,
    }
    args.output.write_text(json.dumps(registry, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(f"✅ registry.json écrit ({total_algos} algorithmes) → {args.output}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
