# Outils d'intégration

Scripts Python pour l'intégration et la validation des lots.

## 📜 Scripts à développer (chef d'équipe)

### `scan.py`
Construit `registry.json` en interrogeant tous les `bin/traitimg-mXX --list`.

```bash
python tools/scan.py
# Génère registry.json à la racine
```

### `validate.py`
Valide la conformité d'un lot avant intégration.

```bash
python tools/validate.py algos/m06
# Vérifie : build, manifest, déterminisme, codes retour, etc.
```

### `run_tests.py`
Exécute tous les `tests/cases.json` de tous les lots.

```bash
python tools/run_tests.py
# Rapport global : X/Y tests passés
```

### `img_compare.py`
Compare deux images PGM/PPM avec tolérance pixel à pixel.

```bash
python tools/img_compare.py image1.pgm image2.pgm --tolerance 2
# Exit code 0 si différence max ≤ tolérance
```

## 🎯 Checklist des 10 validations

Voir section 10.3 du cahier des charges pour la liste complète.

## 📝 Responsable

**Chef d'équipe** : développe ces scripts avant le jalon S3.
