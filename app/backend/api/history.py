"""Historique des exécutions et statistiques."""

from __future__ import annotations

from pathlib import Path

from flask import Blueprint, current_app, jsonify, request, send_file

from services.errors import NotFoundError
from services.runner import readable_params
from utils.filemanager import remove_tree

bp = Blueprint("history", __name__)


def _services():
    return current_app.extensions["traitimg"]


def _decorate(services, item: dict) -> dict:
    """Ajoute l'aperçu de l'entrée et les paramètres lisibles."""
    image_id = item.get("image_id")
    item["input_preview_url"] = f"/api/images/{image_id}/preview" if image_id else None
    item["readable_params"] = readable_params(services, item.get("params") or {})
    return item


@bp.get("/history")
def list_history():
    services = _services()
    try:
        limit = min(max(int(request.args.get("limit", 30)), 1), 200)
        offset = max(int(request.args.get("offset", 0)), 0)
    except ValueError:
        limit, offset = 30, 0

    items, total = services.db.list_executions(limit=limit, offset=offset)
    for item in items:
        _decorate(services, item)
        # Vignette de la première sortie image
        preview = next(
            (o.get("preview_url") for o in item.get("outputs", []) if o.get("preview_url")),
            None,
        )
        item["output_preview_url"] = preview
        item["outputs_count"] = len(item.get("outputs", []))
    return jsonify({
        "history": items,
        "total": total,
        "limit": limit,
        "offset": offset,
        "stats": services.db.stats(),
    })


@bp.get("/history/<execution_id>")
def get_history_item(execution_id: str):
    services = _services()
    item = services.db.get_execution(execution_id)
    if not item:
        raise NotFoundError(f"exécution inconnue : {execution_id}")
    return jsonify({"execution": _decorate(services, item)})


@bp.delete("/history/<execution_id>")
def delete_history_item(execution_id: str):
    services = _services()
    item = services.db.get_execution(execution_id)
    if not item:
        raise NotFoundError(f"exécution inconnue : {execution_id}")
    services.db.delete_execution(execution_id)
    if item.get("work_dir"):
        remove_tree(Path(item["work_dir"]))
    return jsonify({"status": "ok", "deleted": execution_id})


@bp.delete("/history")
def clear_history():
    """Vide l'historique et les dossiers de travail (action explicite)."""
    services = _services()
    items, _ = services.db.list_executions(limit=10000)
    for item in items:
        services.db.delete_execution(item["id"])
        if item.get("work_dir"):
            remove_tree(Path(item["work_dir"]))
    return jsonify({"status": "ok", "deleted": len(items)})


@bp.get("/report")
def export_report():
    """Rapport texte de toutes les exécutions (pour la soutenance)."""
    import io

    services = _services()
    items, total = services.db.list_executions(limit=500)
    lines = [
        "Rapport d'exécutions — Interface de test Traitement d'Image",
        "=" * 64,
        f"Généré le : {items[0]['timestamp'] if items else '—'}",
        f"Exécutions : {total}",
        "",
    ]
    for item in items:
        params = ", ".join(f"{k}={v}" for k, v in readable_params(services, item.get("params")).items()) or "—"
        lines.append(f"[{item['timestamp']}] {item['algorithm_group']} — "
                     f"{item['algorithm_label']} ({item['algorithm_id']})")
        lines.append(f"    statut : {item['status']}"
                     f" | durée : {item['execution_time_ms'] or '—'} ms")
        lines.append(f"    paramètres : {params}")
        for output in item.get("outputs", []):
            lines.append(f"    sortie : {output.get('filename')} "
                         f"({output.get('label', '')})")
        if item.get("error_message"):
            lines.append(f"    erreur : {item['error_message']}")
        lines.append("")

    payload = io.BytesIO("\n".join(lines).encode("utf-8"))
    return send_file(
        payload,
        mimetype="text/plain; charset=utf-8",
        as_attachment=True,
        download_name="rapport_executions.txt",
    )


@bp.get("/stats")
def stats():
    services = _services()
    return jsonify({
        **services.db.stats(),
        "registry": services.registry.summary(),
    })
