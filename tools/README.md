# Outils d'intégration

Scripts Python pour l'intégration et la validation des lots. Aucune dépendance
externe : tout repose sur la bibliothèque standard (y compris le parseur Netpbm).

## 📜 Scripts

### `scan.py`
Construit `registry.json` en interrogeant tous les `bin/traitimg-mXX --list`,
puis compare la réponse au `manifest.json` de chaque lot.

```bash
python3 tools/scan.py                 # tous les lots
python3 tools/scan.py --only m01      # un seul lot
python3 tools/scan.py --check         # ne rien écrire, échouer si incohérence
```

Les dossiers de lots vides (pas encore démarrés) sont ignorés. Si un binaire
n'existe pas, le manifeste fichier est utilisé et le lot apparaît « non compilé ».

### `validate.py`
Valide la conformité d'un lot avant intégration (cahier des charges §10.3) :

| # | Vérification |
|---|---|
| 1 | `build.sh` compile le binaire |
| 2 | `--list` est un JSON valide et **identique** à `manifest.json` |
| 3 | les identifiants sont uniques dans tout le dépôt |
| 4 | chaque algorithme répond avec le code retour `0` |
| 5 | chaque sortie déclarée existe réellement dans `--out` |
| 6 | extension conforme au type (`.pgm` gray/binary, `.ppm` rgb) |
| 7 | les images `binary` ne contiennent que 0 et 255 |
| 8 | une deuxième exécution produit des fichiers identiques |
| 9 | stdout = une seule ligne JSON (aucun message parasite) |
| 10 | exécution < 5 s sur une image 512×512 générée |
| 11 | un paramètre invalide est rejeté avec le code `2` |

```bash
python3 tools/validate.py algos/m01
python3 tools/validate.py m01 --build --verbose
python3 tools/validate.py algos/m06 --json /tmp/rapport-m06.json --keep
```

Options : `--build`, `--no-build`, `--timeout`, `--build-timeout`, `--max-ms`,
`--json`, `--keep`, `--verbose`.

### `run_tests.py`
Exécute les `tests/cases.json` de tous les lots et compare chaque sortie à sa
référence (`tests/expected/`). Les `.pgm`/`.ppm` sont comparés pixel à pixel avec
la tolérance du cas, les `.json` structurellement, les autres octet à octet.

```bash
python3 tools/run_tests.py
python3 tools/run_tests.py --only m01 --verbose
python3 tools/run_tests.py --json /tmp/rapport-tests.json
```

Un cas se déclare ainsi (cahier des charges §10.2) :

```json
{
  "name": "quantize — bits=2",
  "algo": "quantize",
  "input": "tests/images/test_gray.pgm",
  "params": { "bits": 2 },
  "expected": { "result.pgm": "tests/expected/quantize_bits2_result.pgm" },
  "tolerance": 0
}
```

`name` est optionnel ; `input` et `expected` sont relatifs au dossier du lot.

### `img_compare.py`
Compare deux images PGM/PPM avec tolérance pixel à pixel (importable comme module).

```bash
python3 tools/img_compare.py a.pgm b.pgm --tolerance 2
python3 tools/img_compare.py a.ppm b.ppm --json
```

Codes retour : `0` identiques dans la tolérance, `1` différentes, `2` erreur.

## 🎯 Checklist des 10 validations

Reprise complète dans `validate.py` (voir tableau ci-dessus), plus le contrôle du
rejet de paramètre invalide. Voir section 10.3 du cahier des charges.

## 📊 État actuel

```
python3 tools/scan.py --check          → 1 lot, 7 algorithmes, 0 avertissement
python3 tools/validate.py algos/m01    → 11/11 vérifications
python3 tools/run_tests.py             → 13/13 cas
```

## 📝 Responsable

**Chef d'équipe** : développe ces scripts avant le jalon S3.
