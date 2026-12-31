"""Exécution d'un algorithme sur une ou plusieurs images."""

from __future__ import annotations

from pathlib import Path

from flask import Blueprint, current_app, jsonify, request

from config import Config
from services import runner
from services.errors import ApiError, ExecutionError, NotFoundError
from services.executor import ExecutorError
from utils.filemanager import new_id, truncate

bp = Blueprint("execute", __name__)


def _input_summary(image: dict) -> dict:
    return {
        "image_id": image["id"],
        "filename": image["filename"],
        "width": image.get("width"),
        "height": image.get("height"),
        "channels": int(image.get("channels") or 1),
        "preview_url": f"/api/images/{image['id']}/preview",
    }


@bp.post("/execute")
def execute_algorithm():
    """Exécute un algorithme et retourne les sorties prêtes pour l'affichage.

    Corps JSON attendu :
        {"image_id": "img_…", "algorithm_id": "add", "params": {"ref": "img_…"}}
    `params` est optionnel (les défauts du manifeste s'appliquent). Les
    paramètres `image` et `image_list` contiennent des identifiants d'images.
    """
    services = current_app.extensions["traitimg"]
    payload = request.get_json(silent=True) or {}
    image_id = payload.get("image_id")
    params = payload.get("params") or {}

    if not image_id:
        raise ApiError("`image_id` manquant", status=400, code="missing_image_id")
    image = services.db.get_image(image_id)
    if not image:
        raise NotFoundError(f"image inconnue : {image_id}")

    algo = runner.get_algorithm(services, payload.get("algorithm_id"))
    problem = runner.input_problem(algo, int(image.get("channels") or 1))
    if problem:
        raise ApiError(problem, status=400, code="wrong_input_type")

    prepared = runner.prepare_params(params, algo, runner.image_resolver(services))
    readable = runner.readable_params(services, {**_defaults(algo), **params})
    record = {
        "image_id": image_id,
        "input_path": image["pgm_path"],
        "algorithm_id": algo["id"],
        "algorithm_label": algo.get("label", algo["id"]),
        "algorithm_group": algo.get("group", ""),
        "params": params,
    }

    try:
        result = services.executor.execute(
            binary_path=services.registry.binary_path(algo["group"]),
            algo_id=algo["id"],
            input_path=Path(image["pgm_path"]),
            params=prepared,
        )
    except ExecutorError as exc:
        services.db.add_execution(
            execution_id=exc.run_id or new_id("run_"),
            execution_time_ms=None,
            status="error",
            error_code=exc.code,
            error_message=exc.message,
            **record,
        )
        raise ExecutionError(
            exc.message,
            code=exc.code,
            stderr=truncate(exc.stderr, Config.MAX_STDERR_CHARS),
            run_id=exc.run_id,
        ) from exc

    outputs = runner.describe_outputs(algo, result)
    services.db.add_execution(
        execution_id=result.run_id,
        execution_time_ms=result.execution_time_ms,
        status="ok",
        work_dir=str(result.work_dir),
        outputs=outputs,
        **record,
    )

    return jsonify({
        "status": "ok",
        "execution_id": result.run_id,
        "execution_time_ms": round(result.execution_time_ms, 2),
        "algorithm": {
            "id": algo["id"],
            "label": algo.get("label", algo["id"]),
            "group": algo.get("group", ""),
            "group_label": algo.get("group_label", ""),
            "params": readable,
        },
        "input": _input_summary(image),
        "outputs": outputs,
        "stderr": truncate(result.stderr, 1500),
    })


def _defaults(algo: dict) -> dict:
    return {p["name"]: p["default"] for p in algo.get("params") or [] if "default" in p}


@bp.post("/execute/batch")
def execute_batch():
    """Exécute le même algorithme sur plusieurs images (comparaison)."""
    services = current_app.extensions["traitimg"]
    payload = request.get_json(silent=True) or {}
    image_ids = payload.get("image_ids") or []
    params = payload.get("params") or {}

    if not isinstance(image_ids, list) or not image_ids:
        raise ApiError("`image_ids` doit être une liste non vide", status=400)
    if len(image_ids) > 8:
        raise ApiError("8 images maximum par comparaison", status=400)

    algo = runner.get_algorithm(services, payload.get("algorithm_id"))
    prepared = runner.prepare_params(params, algo, runner.image_resolver(services))
    binary_path = services.registry.binary_path(algo["group"])

    runs = []
    for image_id in image_ids:
        image = services.db.get_image(image_id)
        if not image:
            runs.append({"image_id": image_id, "status": "error", "error": "image inconnue"})
            continue
        run = {"image_id": image_id, "filename": image["filename"],
               "input_preview_url": f"/api/images/{image_id}/preview"}
        problem = runner.input_problem(algo, int(image.get("channels") or 1))
        if problem:
            runs.append({**run, "status": "error", "error": problem})
            continue
        try:
            result = services.executor.execute(
                binary_path=binary_path,
                algo_id=algo["id"],
                input_path=Path(image["pgm_path"]),
                params=prepared,
            )
        except ExecutorError as exc:
            runs.append({**run, "status": "error", "error": exc.message,
                         "code": exc.code, "run_id": exc.run_id})
            continue
        runs.append({
            **run,
            "status": "ok",
            "run_id": result.run_id,
            "execution_time_ms": round(result.execution_time_ms, 2),
            "outputs": runner.describe_outputs(algo, result),
        })

    return jsonify({
        "status": "ok",
        "algorithm": {
            "id": algo["id"], "label": algo.get("label"),
            "params": runner.readable_params(services, {**_defaults(algo), **params}),
        },
        "runs": runs,
    })
