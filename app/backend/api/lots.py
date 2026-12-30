"""Suivi des lots : état, compilation, tests et conformité."""

from __future__ import annotations

from flask import Blueprint, current_app, jsonify

from services.lots import scan_registry

bp = Blueprint("lots", __name__)


@bp.get("/lots")
def list_lots():
    services = current_app.extensions["traitimg"]
    lots = services.lots.list()
    return jsonify({
        "lots": lots,
        "algorithms": sum(lot["algorithms"] for lot in lots),
        "expected_algorithms": sum(lot["expected_algorithms"] for lot in lots),
    })


@bp.post("/lots/<lot>/<action>")
def run_lot_action(lot: str, action: str):
    """`action` : build, tests ou validate."""
    services = current_app.extensions["traitimg"]
    described = services.lots.run(lot, action)
    if action == "build":
        scan_registry()
        services.registry.reload(force=True)
    return jsonify({"lot": described})
