"""Upload, liste et aperçu des images d'entrée."""

from __future__ import annotations

from pathlib import Path

from flask import Blueprint, current_app, jsonify, request, send_file

from config import Config
from services.converter import ConversionError
from services.errors import ApiError, NotFoundError
from utils.filemanager import new_id, safe_join, unique_filename

bp = Blueprint("images", __name__)

ALLOWED_MIME = {
    "image/png", "image/jpeg", "image/jpg", "image/pjpeg",
    "image/x-portable-graymap", "image/x-portable-pixmap",
    "image/x-portable-anymap", "application/octet-stream",
}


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

    services = _services()
    image_id = new_id("img_")
    original_path = Config.UPLOAD_DIR / f"{image_id}_{filename}"
    upload.save(original_path)

    # Conversion en PGM (gris) ou PPM (couleur)
    try:
        probe = services.converter.load_any(original_path)
    except ConversionError as exc:
        original_path.unlink(missing_ok=True)
        raise ApiError(str(exc), status=422, code="invalid_image") from exc

    suffix = ".ppm" if probe.is_color else ".pgm"
    pnm_path = Config.UPLOAD_DIR / f"{image_id}{suffix}"
    try:
        info = services.converter.to_pgm_ppm(original_path, pnm_path)
    except ConversionError as exc:
        raise ApiError(str(exc), status=422, code="conversion_failed") from exc

    # Version PNG normalisée pour l'affichage « avant »
    preview_path = Config.UPLOAD_DIR / f"{image_id}.png"
    try:
        services.converter.to_png(pnm_path, preview_path)
    except Exception:  # l'aperçu est optionnel
        preview_path = None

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

    return jsonify({
        "status": "ok",
        "image": {
            "id": image_id,
            "filename": filename,
            "width": info["width"],
            "height": info["height"],
            "channels": info["channels"],
            "type": info["type"],
            "format": info["format"],
            "size": size,
            "pgm_path": str(pnm_path),
            "preview_url": f"/api/images/{image_id}/preview",
            "original_url": f"/api/images/{image_id}/original",
        },
    }), 201


@bp.get("/images")
def list_images():
    """Dernières images importées (pour le sélecteur d'entrée)."""
    services = _services()
    limit = min(int(request.args.get("limit", 30)), 200)
    items = []
    for image in services.db.list_images(limit=limit):
        item = dict(image)
        item["preview_url"] = f"/api/images/{item['id']}/preview"
        item["original_url"] = f"/api/images/{item['id']}/original"
        items.append(item)
    return jsonify({"images": items, "count": len(items)})


@bp.get("/images/<image_id>")
def get_image(image_id: str):
    services = _services()
    image = services.db.get_image(image_id)
    if not image:
        raise NotFoundError(f"image inconnue : {image_id}")
    image["preview_url"] = f"/api/images/{image_id}/preview"
    image["original_url"] = f"/api/images/{image_id}/original"
    return jsonify({"image": image})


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
    with services.db._lock:  # suppression directe (pas de cascade nécessaire)
        services.db._conn.execute("DELETE FROM images WHERE id = ?", (image_id,))
        services.db._conn.commit()
    return jsonify({"status": "ok", "deleted": image_id})
