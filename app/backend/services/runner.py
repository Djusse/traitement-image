"""Étapes communes à l'exécution simple, à la comparaison et aux pipelines.

Une image passée en paramètre (`image`, `image_list`) est toujours désignée par
son identifiant (`img_…`) : le chemin transmis au binaire vient de la base,
jamais du client.
"""

from __future__ import annotations

import re
from pathlib import Path
from typing import Any

from config import Config
from services.errors import ApiError, NotFoundError, ValidationError
from services.executor import ExecutionResult
from services.validator import normalize_params, validate_params
from utils.filemanager import read_json_file

# Dans un pipeline, désigne l'image de départ comme seconde image d'une étape.
PIPELINE_INPUT = "@input"

IMAGE_ID = re.compile(r"\bimg_[0-9a-f]{12}\b")
PNM_SUFFIXES = {".pgm", ".ppm", ".pnm"}


def get_algorithm(services, algo_id: str | None) -> dict:
    """Algorithme du registre, prêt à être exécuté."""
    if not algo_id:
        raise ApiError("`algorithm_id` manquant", status=400, code="missing_algorithm_id")
    algo = services.registry.get_algorithm(algo_id)
    if not algo:
        raise NotFoundError(f"algorithme inconnu : {algo_id}")
    if not algo.get("available"):
        raise ApiError(
            f"le lot {algo.get('group')} n'est pas compilé "
            f"(lancez `bash algos/{str(algo.get('group', '')).lower()}/build.sh`)",
            status=409, code="binary_unavailable",
        )
    return algo


def input_problem(algo: dict, channels: int) -> str | None:
    """Incompatibilité entre l'image et le type d'entrée déclaré, ou None."""
    label = algo.get("label", algo.get("id"))
    if algo.get("input") == "rgb" and channels != 3:
        return f"« {label} » exige une image couleur (RGB)"
    if algo.get("input") == "gray" and channels != 1:
        return f"« {label} » exige une image en niveaux de gris"
    return None


def image_resolver(services, pipeline_input: Path | None = None):
    """Fonction `identifiant → chemin PGM/PPM` (None si l'image n'existe pas)."""

    def resolve(reference: str) -> Path | None:
        if pipeline_input is not None and reference == PIPELINE_INPUT:
            return pipeline_input
        image = services.db.get_image(reference)
        if not image:
            return None
        path = Path(image["pgm_path"])
        return path if path.is_file() else None

    return resolve


def prepare_params(params: dict[str, Any], algo: dict, resolve) -> dict[str, Any]:
    """Valide les paramètres et remplace les images par leurs chemins."""
    schema = algo.get("params") or []
    errors = validate_params(params, schema, resolve)
    if errors:
        raise ValidationError(errors)
    return normalize_params(params, schema, resolve)


def readable_params(services, params: dict[str, Any]) -> dict[str, str]:
    """Paramètres pour l'affichage : noms de fichiers au lieu des identifiants."""

    def name(match: re.Match) -> str:
        image = services.db.get_image(match.group(0))
        return image["filename"] if image else "image supprimée"

    readable = {}
    for key, value in (params or {}).items():
        if isinstance(value, bool):
            text = "true" if value else "false"
        elif isinstance(value, list):
            text = ",".join(str(item) for item in value)
        else:
            text = str(value)
        readable[key] = IMAGE_ID.sub(name, text).replace(PIPELINE_INPUT, "image de départ")
    return readable


def describe_outputs(algo: dict, result: ExecutionResult) -> list[dict]:
    """Complète les sorties avec les libellés et types du manifeste."""
    declared = algo.get("outputs") or []
    by_file = {out.get("file"): out for out in declared}
    # Un algorithme déclaré `result.pgm` écrit `result.ppm` sur une entrée couleur.
    by_stem = {
        Path(out.get("file", "")).stem: out for out in declared
        if Path(out.get("file", "")).suffix in PNM_SUFFIXES
    }
    outputs = []
    for output in result.outputs:
        path = Path(output["path"])
        match = by_file.get(path.name)
        if match is None and path.suffix in PNM_SUFFIXES:
            match = by_stem.get(path.stem)
        match = match or {}
        item = dict(output)
        item["label"] = match.get("label", path.name)
        item["output_type"] = match.get("type", output["type"])
        if path.suffix == ".ppm" and item["output_type"] == "gray":
            item["output_type"] = "rgb"
        item["geometry"] = match.get("geometry", algo.get("geometry", "same"))
        item["download_url"] = f"/api/results/{result.run_id}/{path.name}"
        if output["type"] == "json":
            item["json"], item["json_error"] = read_json_file(
                path, Config.MAX_JSON_PREVIEW_BYTES
            )
        outputs.append(item)
    return outputs
