"""Upload, liste et aperçu des images d'entrée."""

from __future__ import annotations

import hashlib
import logging
import shutil
from pathlib import Path

from flask import Blueprint, current_app, jsonify, request, send_file

from config import Config
from services.converter import ConversionError
from services.errors import ApiError, NotFoundError
from utils.filemanager import new_id, safe_join, unique_filename

logger = logging.getLogger("traitimg.images")

bp = Blueprint("images", __name__)


def _services():
    return current_app.extensions["traitimg"]


@bp.post("/images/upload")
def upload_image():
    """Reçoit une image, la convertit en PGM/PPM 8 bits et l'enregistre."""
    if "file" not in request.files:
        raise ApiError("aucun fichier reçu (champ `file`)", status=400, code="missing_file")

    upload = request.files["file"]
    if not upload.filename:
        raise ApiError("nom de fichier vide", status=400, code="missing_filename")

    filename = unique_filename(upload.filename)
    extension = Path(filename).suffix.lower().lstrip(".")
    if extension not in Config.ALLOWED_UPLOAD_FORMATS:
        raise ApiError(
            f"format `.{extension}` non supporté (autorisés : "
            f"{', '.join(sorted(Config.ALLOWED_UPLOAD_FORMATS))})",
            status=415, code="unsupported_format",
        )

    upload.stream.seek(0, 2)
    size = upload.stream.tell()
    upload.stream.seek(0)
    if size > Config.MAX_UPLOAD_SIZE:
        raise ApiError(
            f"fichier trop volumineux ({size} o), maximum "
            f"{Config.MAX_UPLOAD_SIZE // (1024 * 1024)} Mo",
            status=413, code="file_too_large",
        )

    image_id = new_id("img_")
    original_path = Config.UPLOAD_DIR / f"{image_id}_{filename}"
    upload.save(original_path)
    return jsonify({"status": "ok",
                    "image": _register(image_id, filename, original_path)}), 201


def _register(image_id: str, filename: str, original_path: Path) -> dict:
    """Convertit une image déjà copiée dans `uploads/` et l'enregistre en base."""
    services = _services()
    size = original_path.stat().st_size
    try:
        probe = services.converter.load_any(original_path)
        # PGM (gris) ou PPM (couleur)
        pnm_path = Config.UPLOAD_DIR / f"{image_id}{'.ppm' if probe.is_color else '.pgm'}"
        info = services.converter.to_pgm_ppm(original_path, pnm_path)
    except ConversionError as exc:
        original_path.unlink(missing_ok=True)
        raise ApiError(str(exc), status=422, code="invalid_image") from exc

    # Version PNG normalisée pour l'affichage « avant »
    try:
        services.converter.to_png(pnm_path, Config.UPLOAD_DIR / f"{image_id}.png")
    except Exception:  # l'aperçu sera régénéré à la demande
        logger.warning("aperçu impossible pour %s", image_id, exc_info=True)

    services.db.add_image(
        image_id=image_id,
        filename=filename,
        width=info["width"],
        height=info["height"],
        channels=info["channels"],
        fmt=info["format"],
        pgm_path=str(pnm_path),
        original_path=str(original_path),
        file_size=size,
    )
    return _public(services.db.get_image(image_id))


def _public(image: dict) -> dict:
    """Description envoyée au client (mêmes champs pour toutes les routes)."""
    image_id = image["id"]
    return {
        "id": image_id,
        "filename": image["filename"],
        "width": image["width"],
        "height": image["height"],
        "channels": image["channels"],
        "type": "rgb" if image["channels"] == 3 else "gray",
        "format": image["format"],
        "size": image["file_size"],
        "uploaded_at": image["upload_timestamp"],
        "preview_url": f"/api/images/{image_id}/preview",
        "original_url": f"/api/images/{image_id}/original",
    }


# ------------------------------------------------------------ images d'exemple

def _sample_files() -> dict[str, Path]:
    """Images du dépôt utilisables en un clic, indexées par chemin relatif."""
    folders = [Config.SHARED_IMAGES_DIR,
               *sorted(Config.ALGOS_DIR.glob("m[0-9][0-9]/tests/images"))]
    return {
        path.relative_to(Config.BASE_DIR).as_posix(): path
        for folder in folders if folder.is_dir()
        for path in sorted(folder.iterdir())
        if path.is_file() and path.suffix.lower().lstrip(".") in Config.ALLOWED_UPLOAD_FORMATS
    }


@bp.get("/samples")
def list_samples():
    """Images de test fournies par les lots et par `shared/images`."""
    return jsonify({"samples": [
        {
            "path": relative,
            "name": path.name,
            "source": "Images communes" if relative.startswith("shared/")
            else f"Lot {path.parents[2].name.upper()}",
        }
        for relative, path in _sample_files().items()
    ]})


@bp.post("/samples/import")
def import_sample():
    """Importe une image d'exemple (`{"path": …}` pris dans `/samples`)."""
    relative = (request.get_json(silent=True) or {}).get("path")
    source = _sample_files().get(str(relative))
    if source is None:
        raise NotFoundError(f"image d'exemple inconnue : {relative}")
    # Même fichier, même contenu : même identifiant, donc pas de doublon.
    digest = hashlib.sha1(relative.encode() + b"\0" + source.read_bytes()).hexdigest()
    image_id = f"img_{digest[:12]}"
    existing = _services().db.get_image(image_id)
    if existing and Path(existing["pgm_path"]).is_file():
        return jsonify({"status": "ok", "image": _public(existing)})
    if existing:
        _services().db.delete_image(image_id)
    copy = Config.UPLOAD_DIR / f"{image_id}_{source.name}"
    shutil.copyfile(source, copy)
    return jsonify({"status": "ok", "image": _register(image_id, source.name, copy)}), 201


@bp.get("/images")
def list_images():
    """Dernières images importées (pour le sélecteur d'entrée)."""
    services = _services()
    limit = min(max(request.args.get("limit", 30, type=int), 1), 200)
    items = [_public(image) for image in services.db.list_images(limit=limit)]
    return jsonify({"images": items, "count": len(items)})


@bp.get("/images/<image_id>")
def get_image(image_id: str):
    services = _services()
    image = services.db.get_image(image_id)
    if not image:
        raise NotFoundError(f"image inconnue : {image_id}")
    return jsonify({"image": _public(image)})


@bp.get("/images/<image_id>/preview")
def image_preview(image_id: str):
    services = _services()
    image = services.db.get_image(image_id)
    if not image:
        raise NotFoundError(f"image inconnue : {image_id}")
    png = Config.UPLOAD_DIR / f"{image_id}.png"
    if not png.is_file():
        try:
            services.converter.to_png(Path(image["pgm_path"]), png)
        except Exception as exc:
            raise ApiError(f"aperçu indisponible : {exc}", status=500) from exc
    return send_file(png, mimetype="image/png", max_age=3600)


@bp.get("/images/<image_id>/original")
def image_original(image_id: str):
    services = _services()
    image = services.db.get_image(image_id)
    if not image:
        raise NotFoundError(f"image inconnue : {image_id}")
    path = Path(image["original_path"] or image["pgm_path"])
    if not path.is_file():
        raise NotFoundError("fichier original supprimé")
    return send_file(path, as_attachment=True, download_name=image["filename"])


@bp.get("/images/<image_id>/download")
def image_pnm_download(image_id: str):
    """Télécharge l'image convertie en PGM/PPM (entrée exacte du binaire)."""
    services = _services()
    image = services.db.get_image(image_id)
    if not image:
        raise NotFoundError(f"image inconnue : {image_id}")
    path = Path(image["pgm_path"])
    if not path.is_file():
        raise NotFoundError("fichier PGM/PPM supprimé")
    return send_file(path, as_attachment=True, download_name=path.name)


@bp.delete("/images/<image_id>")
def delete_image(image_id: str):
    services = _services()
    image = services.db.get_image(image_id)
    if not image:
        raise NotFoundError(f"image inconnue : {image_id}")
    for raw in (image.get("pgm_path"), image.get("original_path")):
        if raw:
            try:
                safe_join(Config.UPLOAD_DIR, Path(raw).name).unlink(missing_ok=True)
            except (ValueError, OSError):
                pass
    (Config.UPLOAD_DIR / f"{image_id}.png").unlink(missing_ok=True)
    services.db.delete_image(image_id)
    return jsonify({"status": "ok", "deleted": image_id})
