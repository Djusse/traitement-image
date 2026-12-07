"""Gestion des fichiers, identifiants et chemins sûrs."""

from __future__ import annotations

import json
import shutil
import uuid
from datetime import datetime, timezone
from pathlib import Path
from typing import Any


def new_id(prefix: str = "") -> str:
    """Identifiant court et unique (ex. `img_1a2b3c4d5e6f`)."""
    token = uuid.uuid4().hex[:12]
    return f"{prefix}{token}" if prefix else token


def iso_now() -> str:
    """Horodatage ISO 8601 UTC (secondes)."""
    return datetime.now(timezone.utc).isoformat(timespec="seconds")


def safe_join(base: Path, *parts: str) -> Path:
    """Joint `parts` sous `base` en refusant toute sortie du dossier.

    Protège contre les traversées de chemin (`../`, chemins absolus, etc.).
    """
    base = Path(base).resolve()
    target = base.joinpath(*[str(p) for p in parts]).resolve()
    if target != base and base not in target.parents:
        raise ValueError(f"chemin non autorisé : {target}")
    return target


def human_size(num_bytes: int | None) -> str:
    """Formate une taille en octets de façon lisible."""
    if num_bytes is None:
        return "—"
    size = float(num_bytes)
    for unit in ("o", "Ko", "Mo", "Go"):
        if size < 1024 or unit == "Go":
            return f"{size:.0f} {unit}" if unit == "o" else f"{size:.1f} {unit}"
        size /= 1024
    return f"{size:.1f} Go"


def read_json_file(path: Path, max_bytes: int = 512 * 1024) -> tuple[Any, str | None]:
    """Lit un JSON en limitant sa taille. Retourne (contenu, erreur)."""
    path = Path(path)
    try:
        size = path.stat().st_size
    except OSError as exc:
        return None, f"fichier illisible : {exc}"
    if size > max_bytes:
        return None, f"JSON trop volumineux ({human_size(size)}), non affiché"
    try:
        return json.loads(path.read_text(encoding="utf-8")), None
    except (OSError, UnicodeDecodeError, json.JSONDecodeError) as exc:
        return None, f"JSON invalide : {exc}"


def truncate(text: str | None, limit: int = 4000) -> str:
    """Tronque un texte pour l'exposition via l'API."""
    if not text:
        return ""
    text = text.strip()
    if len(text) <= limit:
        return text
    return text[: limit - 3] + "…"


def remove_tree(path: Path) -> None:
    """Supprime un dossier sans échouer s'il est déjà absent."""
    shutil.rmtree(path, ignore_errors=True)


def unique_filename(filename: str) -> str:
    """Nettoie un nom de fichier fourni par le client."""
    raw = Path(filename or "image").name
    stem = "".join(ch for ch in Path(raw).stem if ch.isalnum() or ch in "-_ ")[:60].strip()
    suffix = Path(raw).suffix.lower()
    return f"{stem or 'image'}{suffix}"
