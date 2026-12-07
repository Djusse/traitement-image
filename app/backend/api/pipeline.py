"""Pipelines : enchaînement d'algorithmes sur une même image.

Un pipeline est une liste d'étapes `{"algorithm_id": ..., "params": {...}}`.
Le backend exécute les étapes dans l'ordre ; chaque sortie image devient
l'entrée de l'étape suivante. Les pipelines sont persistés en SQLite.
"""

from __future__ import annotations

from pathlib import Path

from flask import Blueprint, current_app, jsonify, request

from config import Config
from services.errors import ApiError, ExecutionError, NotFoundError, ValidationError
from services.executor import ExecutorError
from services.validator import normalize_params, validate_params
from utils.filemanager import read_json_file, remove_tree

bp = Blueprint("pipeline", __name__)


def _services():
    return current_app.extensions["traitimg"]


def _validate_pipeline(steps, registry) -> list[str]:
    errors: list[str] = []
    if not isinstance(steps, list) or not steps:
        return ["un pipeline doit contenir au moins une étape"]
    if len(steps) > 12:
        return ["12 étapes maximum par pipeline"]
    for index, step in enumerate(steps, start=1):
        algo_id = step.get("algorithm_id")
        algo = registry.get_algorithm(algo_id) if algo_id else None
        if not algo:
            errors.append(f"étape {index} : algorithme inconnu `{algo_id}`")
            continue
        if not algo.get("available"):
            errors.append(f"étape {index} : lot `{algo.get('group')}` non compilé")
            continue
        errors.extend(
            f"étape {index} : {error}"
            for error in validate_params(step.get("params") or {}, algo.get("params") or [])
        )
        # Seules les étapes produisant une image peuvent être chaînées
        if index < len(steps) and not any(
            out.get("type") in ("gray", "binary", "rgb")
            for out in algo.get("outputs") or []
        ):
            errors.append(
                f"étape {index} : `{algo.get('label', algo_id)}` ne produit pas d'image "
                "et ne peut pas être enchaîné"
            )
    return errors


@bp.get("/pipelines")
def list_pipelines():
    services = _services()
    items = services.db.list_pipelines()
    for item in items:
        item["steps_count"] = len(item.get("steps", []))
    return jsonify({"pipelines": items, "count": len(items)})


@bp.get("/pipelines/<pipeline_id>")
def get_pipeline(pipeline_id: str):
    services = _services()
    pipeline = services.db.get_pipeline(pipeline_id)
    if not pipeline:
        raise NotFoundError(f"pipeline inconnu : {pipeline_id}")
    return jsonify({"pipeline": pipeline})


@bp.post("/pipelines")
def create_pipeline():
    services = _services()
    payload = request.get_json(silent=True) or {}
    name = (payload.get("name") or "").strip()
    if not name:
        raise ApiError("`name` est requis", status=400, code="missing_name")
    steps = payload.get("steps") or []

    errors = _validate_pipeline(steps, services.registry)
    if errors:
        raise ValidationError(errors)

    pipeline_id = services.db.add_pipeline(
        name=name,
        description=(payload.get("description") or "").strip(),
        steps=steps,
    )
    return jsonify({"status": "ok", "id": pipeline_id}), 201


@bp.delete("/pipelines/<pipeline_id>")
def delete_pipeline(pipeline_id: str):
    services = _services()
    if not services.db.delete_pipeline(pipeline_id):
        raise NotFoundError(f"pipeline inconnu : {pipeline_id}")
    return jsonify({"status": "ok", "deleted": pipeline_id})


@bp.post("/pipelines/run")
def run_pipeline():
    """Exécute un pipeline (défini en ligne) sur une image."""
    services = _services()
    payload = request.get_json(silent=True) or {}
    image_id = payload.get("image_id")
    steps = payload.get("steps") or []
    pipeline_id = payload.get("pipeline_id")

    if not image_id:
        raise ApiError("`image_id` manquant", status=400)
    image = services.db.get_image(image_id)
    if not image:
        raise NotFoundError(f"image inconnue : {image_id}")

    if pipeline_id and not steps:
        pipeline = services.db.get_pipeline(pipeline_id)
        if not pipeline:
            raise NotFoundError(f"pipeline inconnu : {pipeline_id}")
        steps = pipeline["steps"]

    errors = _validate_pipeline(steps, services.registry)
    if errors:
        raise ValidationError(errors)

    current_input = Path(image["pgm_path"])
    runs: list[dict] = []

    for index, step in enumerate(steps, start=1):
        algo = services.registry.get_algorithm(step["algorithm_id"])
        normalized = normalize_params(step.get("params") or {}, algo.get("params") or [])
        try:
            result = services.executor.execute(
                binary_path=services.registry.binary_path(algo["group"]),
                algo_id=algo["id"],
                input_path=current_input,
                params=normalized,
            )
        except ExecutorError as exc:
            if exc.run_id:
                remove_tree(Config.WORKDIR / exc.run_id)
            raise ExecutionError(
                f"étape {index} (`{algo.get('label', algo['id'])}`) : {exc.message}",
                code=exc.code,
                stderr=exc.stderr,
                run_id=exc.run_id,
            ) from exc

        images = [o for o in result.outputs if o.get("type") == "image"]
        runs.append({
            "step": index,
            "algorithm_id": algo["id"],
            "label": algo.get("label", algo["id"]),
            "group": algo.get("group", ""),
            "params": normalized,
            "run_id": result.run_id,
            "execution_time_ms": round(result.execution_time_ms, 2),
            "outputs": [
                {
                    **output,
                    "download_url": f"/api/results/{result.run_id}/{output['filename']}",
                }
                for output in result.outputs
            ],
            "json": [
                read_json_file(Path(o["path"]))[0]
                for o in result.outputs if o.get("type") == "json"
            ],
        })

        if index < len(steps):
            if not images:
                raise ApiError(
                    f"étape {index} : aucune image produite, chaînage impossible",
                    status=422,
                    code="pipeline_no_image",
                )
            # La première sortie image alimente l'étape suivante
            pnm = Path(images[0]["path"])
            if pnm.suffix.lower() == ".png":
                next_input = Config.WORKDIR / f"{result.run_id}_chain.pgm"
                services.converter.to_pgm_ppm(pnm, next_input)
                pnm = next_input
            current_input = pnm

    return jsonify({
        "status": "ok",
        "image_id": image_id,
        "steps": runs,
        "total_time_ms": round(sum(r["execution_time_ms"] for r in runs), 2),
    })
