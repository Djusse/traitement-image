"""Exécution d'un algorithme sur une image."""

from __future__ import annotations

from pathlib import Path

from flask import Blueprint, current_app, jsonify, request

from config import Config
from services.errors import ApiError, ExecutionError, NotFoundError, ValidationError
from services.executor import ExecutorError
from services.validator import normalize_params, validate_params
from utils.filemanager import read_json_file, truncate

bp = Blueprint("execute", __name__)


@bp.post("/execute")
def execute_algorithm():
    """Exécute un algorithme et retourne les sorties prêtes pour l'affichage.

    Corps JSON attendu :
        {"image_id": "img_…", "algorithm_id": "quantize", "params": {"bits": 4}}
    `params` est optionnel (les défauts du manifeste s'appliquent).
    """
    services = current_app.extensions["traitimg"]
    payload = request.get_json(silent=True) or {}

    image_id = payload.get("image_id")
    algo_id = payload.get("algorithm_id")
    params = payload.get("params") or {}

    if not image_id:
        raise ApiError("`image_id` manquant", status=400, code="missing_image_id")
    if not algo_id:
        raise ApiError("`algorithm_id` manquant", status=400, code="missing_algorithm_id")

    image = services.db.get_image(image_id)
    if not image:
        raise NotFoundError(f"image inconnue : {image_id}")

    algo = services.registry.get_algorithm(algo_id)
    if not algo:
        raise NotFoundError(f"algorithme inconnu : {algo_id}")
    if not algo.get("available"):
        raise ApiError(
            f"le lot {algo.get('group')} n'est pas compilé "
            f"(lancez `bash algos/{str(algo.get('group', '')).lower()}/build.sh`)",
            status=409, code="binary_unavailable",
        )

    # Contrainte d'entrée déclarée par le manifeste
    required_input = algo.get("input", "any")
    image_channels = int(image.get("channels") or 1)
    if required_input == "rgb" and image_channels != 3:
        raise ApiError(
            f"`{algo.get('label', algo_id)}` exige une image couleur (RGB)",
            status=400, code="wrong_input_type",
        )
    if required_input == "gray" and image_channels != 1:
        raise ApiError(
            f"`{algo.get('label', algo_id)}` exige une image en niveaux de gris",
            status=400, code="wrong_input_type",
        )

    errors = validate_params(params, algo.get("params") or [], upload_dir=Config.UPLOAD_DIR)
    if errors:
        raise ValidationError(errors)

    normalized = normalize_params(params, algo.get("params") or [])
    binary_path = services.registry.binary_path(algo["group"])
    input_path = Path(image["pgm_path"])

    try:
        result = services.executor.execute(
            binary_path=binary_path,
            algo_id=algo_id,
            input_path=input_path,
            params=normalized,
        )
    except ExecutorError as exc:
        services.db.add_execution(
            execution_id=exc.run_id or "failed",
            image_id=image_id,
            input_path=str(input_path),
            algorithm_id=algo_id,
            algorithm_label=algo.get("label", algo_id),
            algorithm_group=algo.get("group", ""),
            params=normalized,
            execution_time_ms=None,
            status="error",
            error_code=exc.code,
            error_message=exc.message,
            outputs=[],
        )
        raise ExecutionError(
            exc.message,
            code=exc.code,
            stderr=truncate(exc.stderr, Config.MAX_STDERR_CHARS),
            run_id=exc.run_id,
        ) from exc

    # Enrichit les sorties avec les déclarations du manifeste
    declared = {out.get("file"): out for out in algo.get("outputs") or []}
    outputs = []
    for output in result.outputs:
        declared_out = declared.get(output["filename"], {})
        item = dict(output)
        item["label"] = declared_out.get("label", output["filename"])
        item["output_type"] = declared_out.get("type", output["type"])
        item["geometry"] = declared_out.get("geometry", "same")
        item["download_url"] = f"/api/results/{result.run_id}/{output['filename']}"
        if output["type"] == "json":
            data, error = read_json_file(
                Path(output["path"]), Config.MAX_JSON_PREVIEW_BYTES
            )
            item["json"] = data
            item["json_error"] = error
        outputs.append(item)

    services.db.add_execution(
        execution_id=result.run_id,
        image_id=image_id,
        input_path=str(input_path),
        algorithm_id=algo_id,
        algorithm_label=algo.get("label", algo_id),
        algorithm_group=algo.get("group", ""),
        params=normalized,
        execution_time_ms=result.execution_time_ms,
        status="ok",
        work_dir=str(result.work_dir),
        outputs=outputs,
    )

    return jsonify({
        "status": "ok",
        "execution_id": result.run_id,
        "execution_time_ms": round(result.execution_time_ms, 2),
        "algorithm": {
            "id": algo_id,
            "label": algo.get("label", algo_id),
            "group": algo.get("group", ""),
            "group_label": algo.get("group_label", ""),
            "params": normalized,
        },
        "input": {
            "image_id": image_id,
            "filename": image["filename"],
            "width": image.get("width"),
            "height": image.get("height"),
            "channels": image_channels,
            "preview_url": f"/api/images/{image_id}/preview",
        },
        "outputs": outputs,
        "stderr": truncate(result.stderr, 1500),
    })


@bp.post("/execute/batch")
def execute_batch():
    """Exécute le même algorithme sur plusieurs images (comparaison)."""
    services = current_app.extensions["traitimg"]
    payload = request.get_json(silent=True) or {}
    image_ids = payload.get("image_ids") or []
    algo_id = payload.get("algorithm_id")
    params = payload.get("params") or {}

    if not isinstance(image_ids, list) or not image_ids:
        raise ApiError("`image_ids` doit être une liste non vide", status=400)
    if len(image_ids) > 8:
        raise ApiError("8 images maximum par comparaison", status=400)
    if not algo_id:
        raise ApiError("`algorithm_id` manquant", status=400)

    algo = services.registry.get_algorithm(algo_id)
    if not algo or not algo.get("available"):
        raise NotFoundError(f"algorithme indisponible : {algo_id}")

    errors = validate_params(params, algo.get("params") or [])
    if errors:
        raise ValidationError(errors)
    normalized = normalize_params(params, algo.get("params") or [])
    binary_path = services.registry.binary_path(algo["group"])

    runs = []
    for image_id in image_ids:
        image = services.db.get_image(image_id)
        if not image:
            runs.append({"image_id": image_id, "status": "error",
                         "error": "image inconnue"})
            continue
        try:
            result = services.executor.execute(
                binary_path=binary_path,
                algo_id=algo_id,
                input_path=Path(image["pgm_path"]),
                params=normalized,
            )
        except ExecutorError as exc:
            runs.append({
                "image_id": image_id, "status": "error",
                "error": exc.message, "code": exc.code, "run_id": exc.run_id,
            })
            continue
        runs.append({
            "image_id": image_id,
            "filename": image["filename"],
            "status": "ok",
            "run_id": result.run_id,
            "execution_time_ms": round(result.execution_time_ms, 2),
            "input_preview_url": f"/api/images/{image_id}/preview",
            "outputs": [
                {
                    **output,
                    "download_url": f"/api/results/{result.run_id}/{output['filename']}",
                }
                for output in result.outputs
            ],
        })

    return jsonify({
        "status": "ok",
        "algorithm": {"id": algo_id, "label": algo.get("label"), "params": normalized},
        "runs": runs,
    })
