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
from typing import Any, Callable

ImageResolver = Callable[[str], "Path | None"]


def image_references(value: Any) -> list[str]:
    """Identifiants d'images d'un paramètre (liste JSON ou texte `a,b,c`)."""
    items = value if isinstance(value, list) else str(value).split(",")
    return [str(item).strip() for item in items if str(item).strip()]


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


def _check_bounds(label: str, value: float, param: dict, errors: list[str]) -> None:
    low, high = param.get("min"), param.get("max")
    if low is not None and value < low:
        errors.append(f"« {label} » = {value}, minimum {low}")
    if high is not None and value > high:
        errors.append(f"« {label} » = {value}, maximum {high}")


def validate_params(
    params: dict[str, Any] | None,
    schema: list[dict] | None,
    resolve_image: ImageResolver | None = None,
) -> list[str]:
    """Retourne la liste des erreurs (vide si tout est valide).

    `resolve_image` traduit un identifiant d'image en chemin (None si inconnue).
    """
    errors: list[str] = []
    params = params or {}
    schema = schema or []
    known = {p.get("name") for p in schema}

    for name in params:
        if name not in known:
            errors.append(f"paramètre inconnu : `{name}`")

    for param in schema:
        name = param.get("name", "")
        label = param.get("label") or name
        ptype = param.get("type", "string")
        has_default = "default" in param

        if params.get(name) in (None, "", []):
            if not has_default and ptype in ("image", "image_list"):
                wanted = "une image" if ptype == "image" else "au moins une image"
                errors.append(f"« {label} » : choisissez {wanted}")
            continue  # sinon : défaut du manifeste, ou rejet par le binaire

        value = params[name]

        if ptype == "int":
            if isinstance(value, bool):
                errors.append(f"« {label} » : booléen reçu, entier attendu")
                continue
            try:
                as_int = int(str(value).strip())
            except (TypeError, ValueError):
                errors.append(f"« {label} » : `{value}` n'est pas un entier")
                continue
            _check_bounds(label, as_int, param, errors)
        elif ptype == "float":
            if isinstance(value, bool):
                errors.append(f"« {label} » : booléen reçu, décimal attendu")
                continue
            try:
                as_float = float(str(value).strip().replace(",", "."))
            except (TypeError, ValueError):
                errors.append(f"« {label} » : `{value}` n'est pas un nombre décimal")
                continue
            _check_bounds(label, as_float, param, errors)
        elif ptype == "bool":
            if _coerce_bool(value) is None:
                errors.append(f"« {label} » : valeur booléenne attendue (true/false)")
        elif ptype == "enum":
            allowed = param.get("values") or []
            if str(value) not in {str(v) for v in allowed}:
                errors.append(f"« {label} » : `{value}` hors de {allowed}")
        elif ptype in ("image", "image_list"):
            references = image_references(value)
            if ptype == "image" and len(references) != 1:
                errors.append(f"« {label} » : une seule image attendue")
            elif resolve_image is not None:
                errors.extend(
                    f"« {label} » : image introuvable ({reference})"
                    for reference in references if resolve_image(reference) is None
                )
        elif ptype == "string":
            if not str(value).strip():
                errors.append(f"« {label} » : chaîne vide")
        else:
            errors.append(f"« {label} » : type `{ptype}` non supporté par l'interface")

    return errors


def normalize_params(
    params: dict[str, Any] | None,
    schema: list[dict] | None,
    resolve_image: ImageResolver | None = None,
) -> dict[str, Any]:
    """Applique les défauts et convertit les valeurs pour `--param k=v`.

    Les images deviennent des `Path` (ou une liste de `Path`), que l'exécuteur
    sérialise lui-même. Suppose que `validate_params` a déjà validé les valeurs.
    """
    result: dict[str, Any] = {}
    params = params or {}

    for param in schema or []:
        name = param.get("name", "")
        ptype = param.get("type", "string")
        if params.get(name) not in (None, "", []):
            value = params[name]
        elif "default" in param:
            value = param["default"]
        else:
            continue

        if ptype == "int":
            result[name] = str(int(str(value).strip()))
        elif ptype == "float":
            number = float(str(value).strip().replace(",", "."))
            result[name] = repr(number)  # `:g` tronquerait à 6 chiffres
        elif ptype == "bool":
            result[name] = "true" if _coerce_bool(value) else "false"
        elif ptype in ("image", "image_list") and resolve_image is not None:
            paths = [resolve_image(reference) for reference in image_references(value)]
            result[name] = paths[0] if ptype == "image" else paths
        else:
            result[name] = str(value).strip()

    return result
