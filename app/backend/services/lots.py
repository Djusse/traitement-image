"""État des 12 lots et lancement des outils d'intégration depuis l'interface.

Les vérifications elles-mêmes restent dans `tools/` : ce service appelle
`scan.py`, `run_tests.py` et `validate.py`, puis lit leur rapport JSON.
"""

from __future__ import annotations

import json
import logging
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

from config import Config
from services.errors import ApiError, NotFoundError
from utils.filemanager import iso_now, truncate

logger = logging.getLogger("traitimg.lots")

# Intitulé et nombre d'algorithmes attendus (cahier des charges §6)
LOTS = {
    "m01": ("Socle : I/O, statistiques, conversions", 7),
    "m02": ("Transformations ponctuelles et histogramme", 10),
    "m03": ("Arithmétique et logique entre images", 9),
    "m04": ("Géométrie et interpolation", 7),
    "m05": ("Convolution et filtres linéaires", 6),
    "m06": ("Filtres non linéaires et bruit", 6),
    "m07": ("Transformée de Fourier et filtrage spectral", 8),
    "m08": ("Contours : dérivées premières", 8),
    "m09": ("Contours : dérivées secondes et Hough", 7),
    "m10": ("Segmentation par seuillage et k-moyennes", 7),
    "m11": ("Segmentation en régions et images binaires", 8),
    "m12": ("Morphologie mathématique", 8),
}

BUILD_TIMEOUT = 180
TOOL_TIMEOUT = 300


def _read_json(path: Path):
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, UnicodeDecodeError, json.JSONDecodeError):
        return None


def _run(command: list[str], timeout: float) -> tuple[int, str]:
    """Lance une commande sans shell ; retourne (code, sortie texte)."""
    try:
        proc = subprocess.run(
            command, cwd=str(Config.BASE_DIR), capture_output=True,
            text=True, errors="replace", timeout=timeout, shell=False,
        )
    except subprocess.TimeoutExpired:
        return 124, f"délai de {timeout:.0f} s dépassé"
    except OSError as exc:
        return 127, f"exécution impossible : {exc}"
    return proc.returncode, f"{proc.stdout}\n{proc.stderr}".strip()


def scan_registry() -> tuple[bool, str]:
    """Régénère registry.json à partir des lots présents."""
    code, output = _run(
        [sys.executable, str(Config.TOOLS_DIR / "scan.py")], timeout=60
    )
    if code != 0:
        logger.warning("scan.py : code %d\n%s", code, output)
    return code == 0, output


class LotService:
    """Décrit chaque lot et conserve le dernier résultat de chaque vérification."""

    def __init__(self) -> None:
        self._reports: dict[str, dict] = {lot: {} for lot in LOTS}
        self._locks = {lot: threading.Lock() for lot in LOTS}

    # ----------------------------------------------------------------- lecture

    def describe(self, lot: str) -> dict:
        label, expected = LOTS[lot]
        folder = Config.ALGOS_DIR / lot
        manifest = _read_json(folder / "manifest.json") or {}
        cases = _read_json(folder / "tests" / "cases.json")
        if isinstance(cases, dict):
            cases = cases.get("cases")
        return {
            "id": lot.upper(),
            "label": label,
            "owner": manifest.get("owner", ""),
            "language": manifest.get("language", ""),
            "state": self._state(lot, folder, manifest),
            "algorithms": len(manifest.get("algorithms") or []),
            "expected_algorithms": expected,
            "cases": len(cases) if isinstance(cases, list) else 0,
            "reports": self._reports[lot],
        }

    def list(self) -> list[dict]:
        return [self.describe(lot) for lot in LOTS]

    @staticmethod
    def _state(lot: str, folder: Path, manifest: dict) -> str:
        """absent | to_build | outdated | ready"""
        if not manifest:
            return "absent"
        binary = folder / "bin" / (manifest.get("binary") or f"traitimg-{lot}")
        if not binary.is_file():
            return "to_build"
        built = binary.stat().st_mtime
        sources = [folder / "manifest.json", folder / "build.sh"]
        sources += [p for p in (folder / "src").rglob("*") if p.is_file()]
        if any(p.is_file() and p.stat().st_mtime > built for p in sources):
            return "outdated"
        return "ready"

    # ----------------------------------------------------------------- actions

    def run(self, lot: str, action: str) -> dict:
        """Exécute `build`, `tests` ou `validate` sur un lot."""
        lot = lot.lower()
        actions = {"build": self._build, "tests": self._tests, "validate": self._validate}
        if lot not in LOTS:
            raise NotFoundError(f"lot inconnu : {lot}")
        if action not in actions:
            raise NotFoundError(f"action inconnue : {action}")
        state = self.describe(lot)["state"]
        if state == "absent":
            raise ApiError(f"le lot {lot.upper()} n'a pas encore été livré", status=409,
                           code="lot_absent")
        if action != "build" and state == "to_build":
            raise ApiError(f"compilez d'abord le lot {lot.upper()}", status=409,
                           code="binary_unavailable")
        if not self._locks[lot].acquire(blocking=False):
            raise ApiError(f"une vérification du lot {lot.upper()} est déjà en cours",
                           status=409, code="lot_busy")
        try:
            started = time.perf_counter()
            report = actions[action](lot)
            report["duration_ms"] = round((time.perf_counter() - started) * 1000)
            report["finished_at"] = iso_now()
            self._reports[lot][action] = report
            if action == "build":
                # Les résultats obtenus avec l'ancien binaire ne valent plus rien.
                self._reports[lot].pop("tests", None)
                self._reports[lot].pop("validate", None)
        finally:
            self._locks[lot].release()
        return self.describe(lot)

    @staticmethod
    def _build(lot: str) -> dict:
        script = Config.ALGOS_DIR / lot / "build.sh"
        if not script.is_file():
            return {"ok": False, "summary": "build.sh absent", "log": ""}
        code, output = _run(["bash", str(script)], BUILD_TIMEOUT)
        return {
            "ok": code == 0,
            "summary": "compilé" if code == 0 else f"échec (code {code})",
            "log": truncate(output, 6000),
        }

    @staticmethod
    def _tool_report(script: str, arguments: list[str]) -> tuple[dict | None, str]:
        with tempfile.TemporaryDirectory(prefix="traitimg-") as folder:
            path = Path(folder) / "report.json"
            _, output = _run(
                [sys.executable, str(Config.TOOLS_DIR / script), *arguments,
                 "--json", str(path)],
                TOOL_TIMEOUT,
            )
            return _read_json(path), truncate(output, 6000)

    def _tests(self, lot: str) -> dict:
        data, output = self._tool_report("run_tests.py", ["--only", lot])
        if data is None:
            return {"ok": False, "summary": "tests interrompus", "log": output, "items": []}
        items = [
            {"label": case["label"], "ok": case["ok"], "ms": case["ms"],
             "problems": case["problems"]}
            for entry in data.get("lots", []) for case in entry.get("cases", [])
        ]
        total = data.get("total", 0)
        return {
            "ok": total > 0 and data.get("failed") == 0,
            "summary": f"{data.get('passed', 0)}/{total} cas" if total else "aucun cas de test",
            "items": items,
            "log": output,
        }

    def _validate(self, lot: str) -> dict:
        data, output = self._tool_report("validate.py", [lot, "--no-build"])
        if data is None:
            return {"ok": False, "summary": "validation interrompue", "log": output, "items": []}
        items = [
            {"label": check["label"], "ok": check["ok"],
             "problems": [check["detail"]] if check["detail"] and not check["ok"] else []}
            for check in data.get("checks", [])
        ]
        passed = sum(1 for item in items if item["ok"])
        return {
            "ok": bool(data.get("ok")),
            "summary": f"{passed}/{len(items)} critères",
            "items": items,
            "log": output,
        }
