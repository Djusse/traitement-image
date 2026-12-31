# Lot M01 — Socle : I/O, statistiques, conversions

**Responsable** : Delta
**Langage** : C (version intégrée à l'application) et Rust (version équivalente)
**Statut** : 7/7 algorithmes obligatoires, dans les deux versions

## Algorithmes

| id | Paramètres | Sortie | Ce que fait l'algorithme |
|---|---|---|---|
| `info` | — | `info.json` | Dimensions, canaux, min/max, taille mémoire |
| `histogram` | `channel` = `gray`, `r`, `g`, `b` (défaut `gray`) | `histogram.json` | Histogramme 256 niveaux et histogramme cumulé |
| `stats` | `channel` = `gray`, `r`, `g`, `b` (défaut `gray`) | `stats.json` | Moyenne, min, max, écart-type, médiane, dynamique |
| `gray_from_rgb` | — | `result.pgm` | Conversion BT.601 ; identité sur une image grise |
| `channel_extract` | `channel` = `r`, `g`, `b` (défaut `r`) | `result.pgm` | Extrait un canal d'une image couleur |
| `quantize` | `bits` de 1 à 8 (défaut 4) | `result.pgm` | Réduit à `2^bits` niveaux, réétalés sur 0–255 |
| `downsample` | `factor` de 1 à 16 (défaut 2) | `result.pgm` | Garde 1 pixel sur `factor`, taille `ceil(w/f)` × `ceil(h/f)` |

## Compiler

```bash
./build.sh         # C, gcc seul      -> bin/traitimg-m01
./build_rust.sh    # Rust, cargo seul -> bin/traitimg-m01-rs
```

`--list` est produit à partir de `manifest.json` au moment de la compilation :
modifier le manifeste suffit, les deux ne peuvent pas diverger.

## Utiliser

```bash
bin/traitimg-m01 stats --in tests/images/scene_gray.pgm --out /tmp/o
cat /tmp/o/stats.json

bin/traitimg-m01 quantize --in tests/images/scene_gray.pgm --out /tmp/o --param bits=2
bin/traitimg-m01 channel_extract --in tests/images/scene_color.ppm --out /tmp/o --param channel=g
```

La version Rust s'utilise de la même façon et produit les mêmes fichiers, à
l'octet près.

## Tester

```bash
bin/traitimg-m01 selftest
tests/run_tests.sh         # version C
tests/run_tests_rust.sh    # version Rust, puis comparaison avec la version C
```

81 contrôles par version : les 29 cas de `tests/cases.json` (comptés comme un
seul contrôle), chaque valeur et chaque borne annoncées par le manifeste, les
codes d'erreur et le format de stdout. Les sorties attendues viennent de
`tests/gen_cases.py`, qui les calcule en Python sans appeler les binaires.

## Choix d'implémentation

- **Image couleur** : `quantize` et `downsample` travaillent sur la luminance,
  car le cahier des charges impose une sortie `result.pgm`. La luminance est
  arrondie à 8 bits avant la suite du calcul.
- **Canal `r`, `g` ou `b` demandé sur une image grise** : code 4.
- **Paramètre inconnu, fourni deux fois, hors bornes ou mal écrit** : code 2.
- **Statistiques** : déduites de l'histogramme, donc en temps linéaire.
- **Effectif pair** : la médiane est la moyenne des deux valeurs centrales.

## Code de référence `imgio`

M01 publie `imgio` dans `shared/imgio/` (C et Rust) et les images de test
communes dans `shared/images/`. Les copies de `src/` et `rust/src/` sont
identiques à ces fichiers.

**Correction à recopier par tous les lots en C.** L'ancien `imgio.c` sautait
tous les blancs après l'en-tête. Une image P5/P6 valide dont le premier octet
vaut 9, 10, 13, 32 ou 35 était donc refusée. Il n'en saute plus qu'un, comme le
demande la norme Netpbm et comme le faisait déjà `imgio.rs`. Pour en profiter :

```bash
cp shared/imgio/imgio.c algos/mXX/src/
```

## Limites

- PGM/PPM 8 bits uniquement (`maxval` ≤ 255), sans mise à l'échelle si `maxval` < 255.
- L'image est chargée entièrement en mémoire.
