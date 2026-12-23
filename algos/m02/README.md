# Lot M02 — Transformations ponctuelles et histogramme

**Responsable** : Joel Taba  
**Langage** : C (C11, libc + libm uniquement)  
**Statut** : Prêt pour intégration (8/8 obligatoires, 2/2 bonus)

## 📋 Algorithmes

| ID | Priorité | Description | Statut |
|---|---|---|---|
| `contrast_linear` | O | Étirement linéaire `[min,max]` → `[0,255]` (par canal en couleur) | ✅ |
| `contrast_saturate` | O | Étirement linéaire avec saturation `[smin,smax]`, smin < smax | ✅ |
| `contrast_piecewise` | O | Linéaire par morceaux : (0,0)-(p1x,p1y)-(p2x,p2y)-(255,255), p1x < p2x | ✅ |
| `gamma` | O | Correction gamma `255·(v/255)^γ`, γ ∈ [0.1, 5] | ✅ |
| `invert` | O | Négatif `255 − v` (gris ou couleur, par canal) | ✅ |
| `equalize_global` | O | Égalisation d'histogramme globale (4 étapes du cours), gris uniquement | ✅ |
| `equalize_local` | O | Égalisation d'histogramme dans une fenêtre `w×w` (impaire, 3–31), gris uniquement | ✅ |
| `hist_match` | O | Spécification d'histogramme sur une image de référence (+ `histogram.json`) | ✅ |
| `lut_demo` | B | Application d'une LUT de 256 valeurs fournie en CSV (défaut : identité) | ✅ |
| `stretch_auto` | B | Étirement entre deux percentiles (robuste aux pixels aberrants) | ✅ |

**Légende** : O = Obligatoire, B = Bonus, ✅ = Terminé et testé, 🚧 = En cours, ❌ = Pas commencé

## 🏗️ Build

```bash
./build.sh
# Génère bin/traitimg-m02
```

**Dépendances** : `gcc` uniquement. `build.sh` convertit `manifest.json` en
`build/manifest_gen.h` (ignoré par Git) pour que `--list` affiche toujours
exactement le manifeste.

## ✅ Tests

```bash
bin/traitimg-m02 --list
bin/traitimg-m02 selftest        # tests internes (résumé sur stderr)
tests/run_tests.sh               # selftest + cas de tests/cases.json
python3 ../../tools/validate.py m02   # validation complète du chef
```

Images de test : `tests/images/gray.pgm` (256×256), `tests/images/gray_outliers.pgm`
(la même avec quelques pixels à 0 et 255) et `tests/images/color.ppm` (128×128),
générées par `python3 tests/gen_images.py` (déterministe).

## 🎯 Exemples d'utilisation

```bash
bin/traitimg-m02 invert --in tests/images/gray.pgm  --out /tmp/out   # -> result.pgm
bin/traitimg-m02 invert --in tests/images/color.ppm --out /tmp/out   # -> result.ppm
bin/traitimg-m02 gamma  --in tests/images/gray.pgm  --out /tmp/out --param gamma=0.45
bin/traitimg-m02 contrast_linear --in tests/images/gray.pgm --out /tmp/out
bin/traitimg-m02 contrast_saturate --in tests/images/gray.pgm --out /tmp/out --param smin=90 --param smax=160
bin/traitimg-m02 contrast_piecewise --in tests/images/gray.pgm --out /tmp/out \
    --param p1x=100 --param p1y=20 --param p2x=150 --param p2y=235
bin/traitimg-m02 equalize_global --in tests/images/gray.pgm --out /tmp/out
bin/traitimg-m02 equalize_local --in tests/images/gray.pgm --out /tmp/out --param window=15
bin/traitimg-m02 hist_match --in tests/images/gray.pgm --out /tmp/out \
    --param ref="$PWD/tests/expected/equalize_global_gray.pgm"   # -> result.pgm + histogram.json
# lut_demo : table de 256 valeurs (ici un négatif, générée avec seq)
bin/traitimg-m02 lut_demo --in tests/images/gray.pgm --out /tmp/out \
    --param table="$(seq -s, 255 -1 0)"
bin/traitimg-m02 stretch_auto --in tests/images/gray_outliers.pgm --out /tmp/out --param low=1 --param high=99
```

## 📝 Notes d'implémentation

- **Un fichier par algorithme** : `src/algo_<id>.c` contient une fonction de
  calcul pure (`m02_<id>`, utilisée aussi par le selftest) et un descripteur
  `ALGO_<ID>` (id, type d'entrée, paramètres, fonction d'exécution).
- **Ajouter un algorithme** : créer `src/algo_<id>.c`, déclarer ses deux
  symboles dans `src/m02.h`, ajouter `&ALGO_<ID>` dans le tableau `ALGOS` de
  `src/main.c`, et son entrée dans `manifest.json`.
- **Paramètres** : validés dans `src/common.c` (type, bornes, enum, nom
  inconnu) → code 2 sans jamais corriger une valeur en silence.
- **Couleur** : pour les algorithmes déclarés `"input": "any"`, une entrée PPM
  produit `result.ppm` (indiqué dans `notes` du manifeste et dans la ligne
  JSON de stdout).
- Transformations ponctuelles calculées via une LUT de 256 entrées (cours,
  chapitre 2).

## ⚠️ Limitations connues

- `src/imgio.c` (copie non modifiable de `shared/imgio/`) saute tous les
  blancs après l'en-tête P5/P6 : une image dont le premier pixel vaut 9, 10,
  13, 32 ou 35 est mal lue (code 3). Signalé à M01. Cas réel : `gamma` avec
  γ = 2.2 sur `tests/images/gray.pgm` produit une image dont le premier pixel
  vaut 9 ; elle ne peut plus servir d'entrée ni de référence.
- `contrast_linear` : une image uniforme (min = max) est recopiée telle quelle
  (pas de dynamique à étirer, division par zéro évitée).
- `contrast_saturate` : `smin >= smax` est refusé (code 2). Des bornes hors de
  `[min(I), max(I)]` sont acceptées (image simplement moins contrastée).
- `contrast_piecewise` : `p1x >= p2x` est refusé (code 2). Avec `p1x = 0`
  (ou `p2x = 255`), le segment vertical est ignoré : 0 devient `p1y` (ou 255
  devient `p2y`).
- `equalize_global` : gris uniquement (couleur refusée, code 4). Formule du
  cours `C(f)·255` : le niveau le plus sombre ne devient pas forcément 0, et
  une image uniforme devient blanche.
- `equalize_local` : gris uniquement, fenêtre impaire (paire refusée, code 2),
  bords en `replicate`. Histogramme glissant : 0,04 s sur 512×512 avec w = 31.
- `hist_match` : les deux images doivent avoir le même nombre de canaux (sinon
  code 3) ; leurs tailles peuvent différer. Référence illisible : code 3.
- `lut_demo` : exactement 256 entiers 0–255 séparés par des virgules (espaces
  tolérés). Toute autre table est refusée (code 2), jamais complétée.
- `stretch_auto` : `low >= high` refusé (code 2). Percentiles : `lo` = plus
  petit niveau v avec cum(v) > low % · N, `hi` = plus petit v avec
  cum(v) ≥ high % · N (0 % → min, 100 % → max). Si `hi <= lo`, image recopiée.

## 📅 Journal de développement

| Date | Action |
|---|---|
| 2026-12-23 | Initialisation du lot (C, imgio, build.sh) |
| 2026-12-23 | Ossature commune (CLI, paramètres, selftest) + `invert` |
| 2026-12-23 | `gamma` |
| 2026-12-23 | `contrast_linear` |
| 2026-12-23 | `contrast_saturate` |
| 2026-12-23 | `contrast_piecewise` |
| 2026-12-23 | `equalize_global` |
| 2026-12-23 | `equalize_local` |
| 2026-12-23 | `hist_match` — 8/8 algorithmes obligatoires terminés |
| 2026-12-23 | `lut_demo` (bonus) |
| 2026-12-23 | `stretch_auto` (bonus) — lot complet, 10/10 |
