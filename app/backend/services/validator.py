"""Validation et normalisation des paramètres selon le manifeste.

Règles du contrat (cahier des charges §3.4) :
  - types autorisés : int, float, bool, enum, image, image_list, string ;
  - `int`/`float` sont bornés par `min`/`max` ;
  - `bool` accepte true/false (et 1/0, "true"/"false") ;
  - `enum` doit appartenir à `values` ;
  - les paramètres inconnus sont refusés (pas de correction silencieuse).
"""

from __future__ import annotations

from pathlib import Path
from typing import Any

from utils.filemanager import safe_join


def _coerce_bool(value: Any) -> bool | None:
    if isinstance(value, bool):
        return value
    if isinstance(value, (int, float)) and value in (0, 1):
        return bool(value)
    if isinstance(value, str):
        lowered = value.strip().lower()
        if lowered in ("true", "1", "yes", "on"):
            return True
        if lowered in ("false", "0", "no", "off"):
            return False
    return None


def _check_bounds(name: str, value: float, param: dict, errors: list[str]) -> None:
    low, high = param.get("min"), param.get("max")
    if low is not None and value < low:
        errors.append(f"`{name}` = {value} < min ({low})")
    if high is not None and value > high:
        errors.append(f"`{name}` = {value} > max ({high})")


def validate_params(
    params: dict[str, Any] | None,
    schema: list[dict] | None,
    upload_dir: Path | None = None,
) -> list[str]:
    """Retourne la liste des erreurs (vide si tout est valide)."""
    errors: list[str] = []
    params = params or {}
    schema = schema or []
    known = {p.get("name") for p in schema}

    for name in params:
        if name not in known:
            errors.append(f"paramètre inconnu : `{name}`")

    for param in schema:
        name = param.get("name", "")
        ptype = param.get("type", "string")
        has_default = "default" in param

        if name not in params or params[name] in (None, ""):
            if not has_default:
                continue  # optionnel, le binaire appliquera sa propre défense
            continue

        value = params[name]

        if ptype == "int":
            if isinstance(value, bool):
                errors.append(f"`{name}` : booléen reçu, entier attendu")
                continue
            try:
                as_int = int(str(value).strip())
            except (TypeError, ValueError):
                errors.append(f"`{name}` : `{value}` n'est pas un entier")
                continue
            _check_bounds(name, as_int, param, errors)
        elif ptype == "float":
            if isinstance(value, bool):
                errors.append(f"`{name}` : booléen reçu, décimal attendu")
                continue
            try:
                as_float = float(str(value).strip().replace(",", "."))
            except (TypeError, ValueError):
                errors.append(f"`{name}` : `{value}` n'est pas un nombre décimal")
                continue
            _check_bounds(name, as_float, param, errors)
        elif ptype == "bool":
            if _coerce_bool(value) is None:
                errors.append(f"`{name}` : valeur booléenne attendue (true/false)")
        elif ptype == "enum":
            allowed = param.get("values") or []
            if str(value) not in {str(v) for v in allowed}:
                errors.append(f"`{name}` : `{value}` hors de {allowed}")
        elif ptype == "image":
            if upload_dir is not None:
                try:
                    candidate = safe_join(upload_dir, Path(str(value)).name)
                except ValueError:
                    errors.append(f"`{name}` : chemin non autorisé")
                    continue
                if not candidate.is_file():
                    errors.append(f"`{name}` : image introuvable ({Path(str(value)).name})")
        elif ptype == "image_list":
            items = [x for x in str(value).split(",") if x.strip()]
            if not items:
                errors.append(f"`{name}` : liste d'images vide")
            elif upload_dir is not None:
                for item in items:
                    try:
                        candidate = safe_join(upload_dir, Path(item.strip()).name)
                    except ValueError:
                        errors.append(f"`{name}` : chemin non autorisé")
                        break
                    if not candidate.is_file():
                        errors.append(f"`{name}` : image introuvable ({Path(item).name})")
                        break
        elif ptype == "string":
            if not str(value).strip():
                errors.append(f"`{name}` : chaîne vide")
        else:
            errors.append(f"`{name}` : type `{ptype}` non supporté par l'interface")

    return errors


def normalize_params(
    params: dict[str, Any] | None,
    schema: list[dict] | None,
) -> dict[str, str]:
    """Applique les défauts et convertit en chaînes pour `--param k=v`.

    Suppose que `validate_params` a déjà validé les valeurs.
    """
    result: dict[str, str] = {}
    params = params or {}

    for param in schema or []:
        name = param.get("name", "")
        ptype = param.get("type", "string")
        if name in params and params[name] not in (None, ""):
            value = params[name]
        elif "default" in param:
            value = param["default"]
        else:
            continue

        if ptype == "int":
            result[name] = str(int(str(value).strip()))
        elif ptype == "float":
            number = float(str(value).strip().replace(",", "."))
            result[name] = f"{number:g}"
        elif ptype == "bool":
            result[name] = "true" if _coerce_bool(value) else "false"
        else:
            result[name] = str(value).strip()

    return result


def validate_pipeline_step(step: dict, registry) -> list[str]:
    """Vérifie une étape de pipeline contre le registry."""
    errors: list[str] = []
    algo = registry.get_algorithm(step.get("algorithm_id", ""))
    if not algo:
        errors.append(f"algorithme inconnu : `{step.get('algorithm_id')}`")
        return errors
    if not algo.get("available"):
        errors.append(f"lot `{algo.get('group')}` non compilé")
        return errors
    errors.extend(validate_params(step.get("params") or {}, algo.get("params") or []))
    return errors
