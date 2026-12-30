"""Catalogue des algorithmes exposé au frontend."""

from __future__ import annotations

from flask import Blueprint, current_app, jsonify, request

from services.errors import ApiError
from services.lots import scan_registry

bp = Blueprint("algorithms", __name__)


@bp.get("/algorithms")
def list_algorithms():
    """Arborescence lots → algorithmes, prête pour le sélecteur."""
    registry = current_app.extensions["traitimg"].registry
    group_filter = request.args.get("group")
    search = (request.args.get("q") or "").strip().lower()

    groups = []
    for group in registry.groups:
        if group_filter and group.get("id", "").lower() != group_filter.lower():
            continue
        algorithms = []
        for algo in group.get("algorithms", []):
            if search and search not in (
                algo.get("id", "") + " " + algo.get("label", "") + " "
                + algo.get("summary", "")
            ).lower():
                continue
            item = dict(algo)
            item["group"] = group.get("id", "")
            item["group_label"] = group.get("label", "")
            algorithms.append(item)
        if not algorithms and (group_filter or search):
            continue
        groups.append({
            "id": group.get("id"),
            "label": group.get("label"),
            "owner": group.get("owner"),
            "language": group.get("language"),
            "available": bool(group.get("available")),
            "algorithm_count": len(algorithms),
            "algorithms": algorithms,
        })

    return jsonify({
        "summary": registry.summary(),
        "groups": groups,
    })


@bp.get("/algorithms/<algo_id>")
def get_algorithm(algo_id: str):
    registry = current_app.extensions["traitimg"].registry
    algo = registry.get_algorithm(algo_id)
    if not algo:
        raise ApiError(f"algorithme inconnu : {algo_id}", status=404, code="not_found")
    return jsonify({"algorithm": algo})


@bp.get("/registry")
def registry_info():
    """Résumé du registry (lots compilés, compteurs)."""
    registry = current_app.extensions["traitimg"].registry
    return jsonify(registry.summary())


@bp.post("/registry/refresh")
def refresh_registry():
    """Régénère registry.json (`tools/scan.py`) puis le recharge."""
    registry = current_app.extensions["traitimg"].registry
    complete, log = scan_registry()
    data = registry.reload(force=True)
    return jsonify({"status": "ok" if complete else "partial", "log": log, "summary": registry.summary(),
                    "groups": len(data.get("groups", []))})
