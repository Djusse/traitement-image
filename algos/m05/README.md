# Lot M05 — Convolution et filtres linéaires

**Responsable** : Joel Taba  
**Langage** : C (C11, libc + libm uniquement)  
**Statut** : En cours

## 📋 Algorithmes

| ID | Priorité | Description | Statut |
|---|---|---|---|
| `convolve` | O | Convolution générique, noyau `ksize×ksize` fourni, 4 modes de bord | ✅ |
| `mean` | O | Filtre moyenneur `k×k` | ✅ |
| `gaussian` | O | Filtre gaussien 2D calculé depuis `sigma` | ✅ |
| `gaussian_separable` | O | Filtre gaussien en deux passes 1D | ✅ |
| `sharpen` | O | Accentuation par masque flou | ✅ |
| `emboss` | B | Relief, décalage +128 | ✅ |

**Légende** : O = Obligatoire, B = Bonus, ✅ = Terminé et testé, 🚧 = En cours, ❌ = Pas commencé

## 🏗️ Build

```bash
./build.sh
# Génère bin/traitimg-m05
```

**Dépendances** : `gcc` uniquement. `build.sh` convertit `manifest.json` en
`build/manifest_gen.h` (ignoré par Git) pour que `--list` affiche toujours
exactement le manifeste.

## ✅ Tests

```bash
bin/traitimg-m05 --list
bin/traitimg-m05 selftest        # tests internes (résumé sur stderr)
tests/run_tests.sh               # selftest + cas de tests/cases.json
python3 ../../tools/validate.py m05   # validation complète du chef
```

Images de test : `tests/images/gray.pgm` (256×256) et `tests/images/color.ppm`
(128×128), générées par `python3 tests/gen_images.py` (déterministe).

## 🎯 Exemples d'utilisation

```bash
# Sobel horizontal
bin/traitimg-m05 convolve --in tests/images/gray.pgm --out /tmp/out \
    --param ksize=3 --param kernel=-1,0,1,-2,0,2,-1,0,1
# Moyenneur 3×3 (normalisé), bords en mode partial
bin/traitimg-m05 convolve --in tests/images/gray.pgm --out /tmp/out \
    --param kernel=1,1,1,1,1,1,1,1,1 --param normalize=true --param border=partial
# Filtre moyenneur 7×7
bin/traitimg-m05 mean --in tests/images/gray.pgm --out /tmp/out --param ksize=7
# Filtre gaussien 13×13, σ = 2
bin/traitimg-m05 gaussian --in tests/images/gray.pgm --out /tmp/out \
    --param ksize=13 --param sigma=2.0
# Même filtre en deux passes 1D (≈ 4× plus rapide en 15×15)
bin/traitimg-m05 gaussian_separable --in tests/images/gray.pgm --out /tmp/out \
    --param ksize=15 --param sigma=3.0
# Accentuation forte
bin/traitimg-m05 sharpen --in tests/images/gray.pgm --out /tmp/out --param amount=2.5
# Relief (bonus, sans paramètre)
bin/traitimg-m05 emboss --in tests/images/gray.pgm --out /tmp/out
```

## 📝 Notes d'implémentation

- **Un fichier par algorithme** : `src/algo_<id>.c` contient la fonction de
  calcul et le descripteur `ALGO_<ID>` (id, type d'entrée, paramètres,
  fonction d'exécution). Ajouter un algorithme : créer le fichier, le
  déclarer dans `src/m05.h`, l'ajouter au tableau `ALGOS` de `src/main.c` et
  au `manifest.json`.
- **Moteur commun** `src/conv.c` : `conv2d` calcule une corrélation en
  `double` sur un plan (un canal), noyau `kw×kh` impair (rectangulaire
  possible, pour la séparabilité). `conv_image` l'applique à chaque canal.
- **Convention (§4)** : corrélation, masque non retourné,
  `R(x,y) = Σ_v Σ_u I(x+u−c, y+v−c)·K(u,v)`. Arrondi `(int)(v+0.5)` et clamp
  0..255 uniquement à l'écriture.
- **Bords** : `zero` (0 hors image), `replicate` (défaut, pixel du bord
  répété), `mirror` (réflexion sans répéter le bord, `I(−1) = I(1)`, comme
  `img_get_border`), `partial` (seuls les coefficients dans l'image, résultat
  remis à l'échelle `× Σ_tout K / Σ_dans K` ; pas de remise à l'échelle si
  l'une des deux sommes est nulle).
- **Paramètres** : validés dans `src/common.c` (type, bornes, enum, nom
  inconnu) → code 2 sans jamais corriger une valeur en silence.
- **Couleur** : une entrée PPM est filtrée canal par canal et produit
  `result.ppm` (indiqué dans `notes` du manifeste et dans la ligne JSON).

## ⚠️ Limitations connues

- `src/imgio.c` (copie non modifiable de `shared/imgio/`) saute tous les
  blancs après l'en-tête P5/P6 : une image dont le premier pixel vaut 9, 10,
  13, 32 ou 35 est mal lue (code 3). Signalé à M01.
- `convolve` : `ksize` impair entre 1 et 15 ; le noyau doit contenir
  exactement `ksize²` nombres (point décimal). Pas de décalage +128 : les
  résultats négatifs (noyaux dérivateurs) deviennent 0.
- Valeurs exactement à ,5 : leur arrondi dépend des derniers bits du calcul
  en virgule flottante (ordre des additions). Le binaire est déterministe,
  mais une autre implémentation peut différer de ±1 sur ces pixels.
- `mean` : `ksize` impair entre 3 et 15, bords toujours répliqués (seul
  paramètre prévu par le cahier). Pour un autre bord, utiliser `convolve`
  avec un noyau de 1 et `normalize=true`.
- `gaussian` : `ksize` impair entre 3 et 15, `sigma` entre 0.1 et 10, bords
  répliqués. Le noyau est tronqué à `ksize×ksize` puis renormalisé : si
  `ksize` est petit devant `6σ+1`, la cloche est coupée et le résultat se
  rapproche du moyenneur.
- `gaussian_separable` : mêmes bornes que `gaussian`. Les cas de test le
  comparent aux images attendues de `gaussian` avec `tolerance: 1` (exigence
  du cahier) ; sur les images de test, l'écart mesuré est en fait de 0.
- `sharpen` : `amount` entre 0 et 5, mêmes bornes que `gaussian` pour
  `ksize` et `sigma`. Le flou utilisé est le gaussien séparable, gardé en
  double (`gaussian_separable_plane`). Les dépassements au-delà de 0..255
  (halos des contours) sont écrêtés.
- `emboss` : appliqué tel que le cahier le définit (noyau de somme 1, puis
  +128). Une zone uniforme de valeur v devient v + 128 : tout ce qui est
  plus clair que 127 sature à 255 (environ la moitié de `gray.pgm`). Le
  relief n'est visible que dans les zones sombres. Pour un relief sur fond
  gris, mettre le centre du noyau à 0 (somme 0) : `convolve` avec
  `kernel=-2,-1,0,-1,0,1,0,1,2`, mais `convolve` n'ajoute pas de décalage.

## 📅 Journal de développement

| Date | Action |
|---|---|
| 2026-12-30 | Initialisation du lot (C, imgio, build.sh, moteur de convolution) + `convolve` |
| 2026-12-30 | `mean` : filtre moyenneur k×k (noyau 1/k², bords répliqués) |
| 2026-12-30 | `gaussian` : filtre gaussien 2D (noyau calculé depuis σ, normalisé à 1) |
| 2026-12-30 | `gaussian_separable` : gaussien en deux passes 1D (1×k puis k×1, intermédiaire en double) |
| 2026-12-30 | `sharpen` : accentuation par masque flou, tout en double (+ `gaussian_separable_plane`) |
| 2026-12-30 | `emboss` (bonus) : noyau de relief du cahier + décalage 128 |
