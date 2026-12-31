"""Lecture et exposition de `registry.json`."""

from __future__ import annotations

import json
import logging
import threading
from pathlib import Path
from typing import Any

from config import Config

logger = logging.getLogger("traitimg.registry")


class RegistryService:
    """Charge registry.json et indexe les algorithmes par identifiant."""

    def __init__(self, registry_path: Path | None = None) -> None:
        self.path = Path(registry_path) if registry_path else Config.REGISTRY_PATH
        self._lock = threading.Lock()
        self._mtime: float | None = None
        self._data: dict[str, Any] = {"groups": []}
        self._by_id: dict[str, dict[str, Any]] = {}
        self.reload()

    # ------------------------------------------------------------------ chargement

    def reload(self, force: bool = False) -> dict[str, Any]:
        """Relit le fichier (si modifié, ou si `force`) et reconstruit l'index."""
        with self._lock:
            try:
                mtime = self.path.stat().st_mtime
            except OSError:
                logger.warning("registry.json introuvable : %s", self.path)
                self._data = {"schema": 1, "groups": [], "missing": True}
                self._by_id = {}
                self._mtime = None
                return self._data

            if not force and self._mtime == mtime and self._data.get("groups"):
                return self._data

            try:
                raw = json.loads(self.path.read_text(encoding="utf-8"))
            except (OSError, json.JSONDecodeError) as exc:
                logger.error("registry.json illisible : %s", exc)
                self._data = {"schema": 1, "groups": [], "error": str(exc)}
                self._by_id = {}
                return self._data

            groups = raw.get("groups", [])
            by_id: dict[str, dict[str, Any]] = {}
            for group in groups:
                for algo in group.get("algorithms", []):
                    entry = dict(algo)
                    entry["group"] = group.get("id", algo.get("group", ""))
                    entry["group_label"] = group.get("label", "")
                    entry["binary"] = group.get("binary", algo.get("binary", ""))
                    entry["group_path"] = group.get("path", "")
                    entry["available"] = bool(group.get("available", False))
                    by_id[entry["id"]] = entry

            self._data = raw
            self._by_id = by_id
            self._mtime = mtime
            logger.info("Registry chargé : %d lot(s), %d algorithme(s)",
                        len(groups), len(by_id))
            return self._data

    # ------------------------------------------------------------------- lecture

    @property
    def data(self) -> dict[str, Any]:
        self.reload()
        return self._data

    @property
    def groups(self) -> list[dict[str, Any]]:
        return self.data.get("groups", [])

    def get_algorithm(self, algo_id: str) -> dict[str, Any] | None:
        self.reload()
        return self._by_id.get(algo_id)

    def list_algorithms(self, group_id: str | None = None) -> list[dict[str, Any]]:
        """Liste plate des algorithmes, éventuellement filtrée par lot."""
        algorithms = []
        for group in self.groups:
            if group_id and group.get("id", "").lower() != group_id.lower():
                continue
            for algo in group.get("algorithms", []):
                entry = dict(algo)
                entry["group"] = group.get("id", "")
                entry["group_label"] = group.get("label", "")
                entry["available"] = bool(group.get("available", False))
                algorithms.append(entry)
        return algorithms

    def binary_path(self, group_id: str) -> Path:
        """Chemin absolu du binaire d'un lot."""
        algo = next(
            (a for a in self._by_id.values() if a.get("group", "").lower() == group_id.lower()),
            None,
        )
        group_dir = Config.ALGOS_DIR / group_id.lower()
        binary_name = (algo or {}).get("binary") or f"traitimg-{group_id.lower()}"
        return group_dir / "bin" / binary_name

    def summary(self) -> dict[str, Any]:
        data = self.data
        return {
            "schema": data.get("schema", 1),
            "generated_at": data.get("generated_at"),
            "total_groups": len(data.get("groups", [])),
            "total_algorithms": sum(
                len(g.get("algorithms", [])) for g in data.get("groups", [])
            ),
            "available_groups": [
                g.get("id") for g in data.get("groups", []) if g.get("available")
            ],
            "missing": data.get("missing", False),
            "error": data.get("error"),
        }
