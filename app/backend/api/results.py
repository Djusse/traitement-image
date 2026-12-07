"""Service des fichiers produits dans app/workdir/<run_id>/."""

from __future__ import annotations

import io
import zipfile
from pathlib import Path

from flask import Blueprint, jsonify, request, send_file

from config import Config
from services.errors import ApiError, NotFoundError
from utils.filemanager import safe_join

bp = Blueprint("results", __name__)

IMAGE_SUFFIXES = {".png", ".pgm", ".ppm", ".pnm"}
MIME_BY_SUFFIX = {
    ".png": "image/png",
    ".jpg": "image/jpeg",
    ".jpeg": "image/jpeg",
    ".pgm": "image/x-portable-graymap",
    ".ppm": "image/x-portable-pixmap",
    ".json": "application/json",
    ".txt": "text/plain; charset=utf-8",
    ".csv": "text/csv; charset=utf-8",
}


def _resolve(run_id: str, filename: str) -> Path:
    """Résout un fichier de résultat en bloquant les traversées de chemin."""
    try:
        path = safe_join(Config.WORKDIR / run_id, Path(filename).name)
    except ValueError as exc:
        raise ApiError(f"chemin refusé : {exc}", status=400) from exc
    if not path.is_file():
        raise NotFoundError(f"fichier introuvable : {filename}")
    return path


@bp.get("/results/<run_id>/<path:filename>")
def get_result_file(run_id: str, filename: str):
    path = _resolve(run_id, filename)
    mimetype = MIME_BY_SUFFIX.get(path.suffix.lower(), "application/octet-stream")
    return send_file(path, mimetype=mimetype, max_age=300, conditional=True)


@bp.get("/results/<run_id>")
def list_result_files(run_id: str):
    run_dir = Config.WORKDIR / run_id
    if not run_dir.is_dir():
        raise NotFoundError(f"exécution inconnue : {run_id}")
    files = []
    for path in sorted(run_dir.iterdir()):
        if path.is_file() and not path.name.startswith("."):
            files.append({
                "filename": path.name,
                "size": path.stat().st_size,
                "type": "image" if path.suffix.lower() in IMAGE_SUFFIXES else "file",
                "url": f"/api/results/{run_id}/{path.name}",
            })
    return jsonify({"run_id": run_id, "files": files, "count": len(files)})


@bp.get("/results/<run_id>/download.zip")
def download_zip(run_id: str):
    """Archive ZIP de toutes les sorties d'une exécution (rapport soutenance)."""
    run_dir = Config.WORKDIR / run_id
    if not run_dir.is_dir():
        raise NotFoundError(f"exécution inconnue : {run_id}")

    buffer = io.BytesIO()
    with zipfile.ZipFile(buffer, "w", zipfile.ZIP_DEFLATED) as archive:
        for path in sorted(run_dir.iterdir()):
            if path.is_file() and not path.name.startswith("."):
                archive.write(path, arcname=path.name)
    buffer.seek(0)
    return send_file(
        buffer,
        mimetype="application/zip",
        as_attachment=True,
        download_name=f"{run_id}.zip",
    )


@bp.get("/results/<run_id>/<path:filename>/json")
def get_result_json(run_id: str, filename: str):
    """Retourne un JSON de sortie déjà parsé."""
    import json

    path = _resolve(run_id, filename)
    if path.suffix.lower() != ".json":
        raise ApiError("le fichier demandé n'est pas un JSON", status=400)
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, UnicodeDecodeError, json.JSONDecodeError) as exc:
        raise ApiError(f"JSON illisible : {exc}", status=422) from exc
    return jsonify(data)
