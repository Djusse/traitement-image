# Lot M03 — Arithmétique et logique entre images

**Responsable** : Delta  
**Langage** : C (C11, libc et libm uniquement)  
**Statut** : Prêt pour intégration (9/9 obligatoires)

Opérations ponctuelles du chapitre 2 (§2.3 de la synthèse du cours) entre
l'image d'entrée `a` (`--in`) et une ou plusieurs autres images.

## 📋 Algorithmes

| ID | Priorité | Description | Paramètres (défaut) | Statut |
|---|---|---|---|---|
| `logic_and` | O | Intersection de masques : blanc si `a ≥ T` et `b ≥ T` | `ref`, `threshold` (128) | ✅ |
| `logic_or` | O | Union de masques : blanc si `a ≥ T` ou `b ≥ T` | `ref`, `threshold` (128) | ✅ |
| `logic_xor` | O | Blanc si un seul des deux masques est blanc | `ref`, `threshold` (128) | ✅ |
| `logic_not` | O | Complément : blanc si `a < T` | `threshold` (128) | ✅ |
| `add` | O | Addition saturée `min(a + b, 255)` | `ref` | ✅ |
| `sub` | O | `max(a − b, 0)`, ou `\|a − b\|` si `absolute=true` | `ref`, `absolute` (false) | ✅ |
| `mul` | O | `min(a · ratio, 255)` | `ratio` (1.5, de 0 à 8) | ✅ |
| `blend` | O | `α·a + (1 − α)·b` | `ref`, `alpha` (0.5, de 0 à 1) | ✅ |
| `average` | O | `(1/N)·Σ Iₖ`, réduit le bruit | `refs` (liste d'images) | ✅ |

**Légende** : O = Obligatoire, ✅ = Terminé et testé, ❌ = Pas commencé

## 🏗️ Build

```bash
./build.sh
# Génère bin/traitimg-m03
```

**Dépendances** : `gcc` et `sed`. `build.sh` convertit `manifest.json` en
`build/manifest_gen.h` (non versionné) : `--list` affiche donc toujours
exactement le manifeste.

## ✅ Tests

```bash
bin/traitimg-m03 selftest     # vérifications internes (résumé sur stderr)
tests/run_tests.sh            # selftest, manifeste, cas de référence, codes d'erreur
python3 tests/gen_images.py   # régénère tests/images/ (déterministe)
```

`run_tests.sh` lit le manifeste pour vérifier, sur chaque paramètre, que les
bornes annoncées sont acceptées et que les valeurs hors bornes, d'un mauvais
type ou manquantes sont refusées avec le bon code. Les sorties de
`tests/expected/` ont été comparées à un calcul indépendant fait avec numpy.

## 🎯 Exemples d'utilisation

```bash
BIN=bin/traitimg-m03; IMG=tests/images

# Intersection de deux masques
$BIN logic_and --in $IMG/mask_a.pgm --out /tmp/o --param ref=$IMG/mask_b.pgm
# Mouvement entre deux prises de la même scène
$BIN sub --in $IMG/scene_a.pgm --out /tmp/o --param ref=$IMG/scene_b.pgm --param absolute=true
# Augmenter la luminance : une image additionnée à elle-même
$BIN add --in $IMG/scene_a.pgm --out /tmp/o --param ref=$IMG/scene_a.pgm
# Assombrir
$BIN mul --in $IMG/scene_a.pgm --out /tmp/o --param ratio=0.4
# Fondu : 30 % de la première image, 70 % de la seconde
$BIN blend --in $IMG/color_a.ppm --out /tmp/o --param ref=$IMG/color_b.ppm --param alpha=0.3
# Débruiter en moyennant 4 prises
$BIN average --in $IMG/noisy_1.pgm --out /tmp/o \
    --param refs=$IMG/noisy_1.pgm,$IMG/noisy_2.pgm,$IMG/noisy_3.pgm,$IMG/noisy_4.pgm
```

## 📝 Choix d'implémentation

- **Couleur** : chaque canal est traité séparément, y compris par les
  opérations logiques. Une entrée PPM produit `result.ppm` et non `result.pgm`,
  car l'extension doit suivre le contenu (§3.3). Le manifeste le signale dans
  `notes`, et la ligne JSON de stdout donne toujours le vrai nom du fichier.
- **Binarisation** : `v ≥ threshold` vaut objet (255), comme pour les autres
  seuillages du projet.
- **`average`** : l'image `--in` est toujours comptée. Si `refs` cite déjà ce
  fichier, il n'est pas recompté ; sinon il est ajouté. Avec `--in a`, les
  listes `a,b,c` et `b,c` donnent donc le même résultat.
- **Calcul** : en `double`. L'arrondi et la saturation se font une seule fois,
  à l'écriture du pixel. `average` ne divise qu'à la fin.
- **Organisation** : un fichier `src/algo_<id>.c` par algorithme (calcul,
  vérifications internes, schéma des paramètres), référencé dans la table
  `ALGOS` de `src/main.c`.

## ⚠️ Limitations connues

- Les images doivent avoir les mêmes dimensions **et** le même nombre de
  canaux, sinon le code retour est 3. Rien n'est redimensionné ni converti.
- `src/imgio.c` est la copie, non modifiable, du code de référence. Il saute
  tous les blancs après l'en-tête P5/P6 : une image binaire dont le premier
  octet vaut 9, 10, 13, 32 ou 35 est refusée (code 3). La même image
  enregistrée en ASCII (P2/P3) est lue correctement.
- Dans `refs`, la virgule sépare les chemins : un nom de fichier ne peut pas
  en contenir.

## 📅 Journal de développement

| Date | Action |
|---|---|
| 2026-12-31 | Ossature du lot (build, ligne de commande, images et scripts de test) |
| 2026-12-31 | Implémentation des algorithmes, un commit par algorithme |
