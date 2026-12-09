# M05 — Convolution et filtres linéaires

**Responsable :** Darelle Hapket · **Langages :** C (C11, binaire officiel du manifeste) et Rust (version équivalente) · **Chapitre du cours :** 3

## Compilation et tests

```bash
cd algos/m05
./build.sh                 # produit bin/traitimg-m05
bin/traitimg-m05 --list    # manifeste JSON
bin/traitimg-m05 selftest  # auto-tests (résumé sur stderr)
tests/run_tests.sh         # cas de tests/cases.json + cas d'erreur du contrat
```

### Version Rust

```bash
./build_rust.sh                                   # produit bin/traitimg-m05-rs (cargo, aucune crate externe)
bin/traitimg-m05-rs selftest
BIN=./bin/traitimg-m05-rs tests/run_tests.sh      # mêmes tests que la version C
```

La version Rust implémente les mêmes 7 algorithmes avec les mêmes opérations dans le même ordre : ses sorties sont **identiques à l'octet près** à celles de la version C (vérifié sur tous les cas de test, plus des cas limites : bords, noyaux 15×15 et 31×31, σ de 0.1 à 10, erreurs). Le binaire déclaré dans `manifest.json` (`"language": "c"`) reste la version C.

## Algorithmes

| id | Statut | Description | Paramètres |
|---|---|---|---|
| `convolve` | obligatoire | Corrélation 2D avec un noyau saisi (CSV ligne par ligne) ; normalisation optionnelle ; bords `zero`, `replicate`, `mirror`, `partial`. | `preset` (custom), `ksize` 3–15 impair (3), `kernel` (identité), `normalize` (false), `border` (replicate) |
| `mean` | obligatoire | Filtre moyenneur : coefficients `1/k²`, bord replicate. | `ksize` 3–15 impair (3) |
| `gaussian` | obligatoire | Filtre gaussien 2D, noyau `exp(−(u²+v²)/(2σ²))` normalisé à 1, bord replicate. | `ksize` 3–31 impair (5), `sigma` 0.1–10 (1.0) |
| `gaussian_separable` | obligatoire | Même gaussienne en deux passes 1D (horizontale puis verticale) ; testé égal à `gaussian` à ±1 près. | `ksize` 3–31 impair (5), `sigma` 0.1–10 (1.0) |
| `sharpen` | obligatoire | Masque flou : `out = in + amount·(in − gauss(in))`, calcul en double, clamp à l'écriture. | `amount` 0–5 (1.0), `ksize` 3–31 impair (5), `sigma` 0.1–10 (1.0) |
| `emboss` | bonus | Relief : noyau `[[-2,-1,0],[-1,1,1],[0,1,2]]` non normalisé + 128, bord replicate. | — |
| `filter_rgb` | bonus | Filtre couleur : le filtre choisi est appliqué sur R, G et B séparément ; sortie `result.ppm`. Entrée RVB obligatoire (code 4 sinon). | `filter` (gaussian) + paramètres du filtre choisi |

## Exemples

```bash
# Sobel horizontal, bord miroir
bin/traitimg-m05 convolve --in tests/images/gray256.pgm --out /tmp/o \
    --param ksize=3 --param kernel=-1,0,1,-2,0,2,-1,0,1 --param border=mirror
```

Noyaux prédéfinis de `convolve` (`--param preset=...`, `ksize`/`kernel` alors ignorés) : `identity`, `box3`, `gauss3` (1/16·[1 2 1; 2 4 2; 1 2 1]), `gauss5` (masque 5×5 du cours, 1/98), `sobel_x`, `sobel_y`, `prewitt_x`, `prewitt_y`, `laplacian4`, `laplacian8`, `sharpen3`.

## Conventions appliquées

- Calcul interne en `double`, conversion 8 bits uniquement à l'écriture (clamp 0–255, arrondi `(int)(v+0.5)`).
- Entrée `any` : une image RVB est convertie en gris (BT.601 `0.299R + 0.587G + 0.114B`) avant filtrage ; la sortie est `result.pgm`. Exception : `filter_rgb` garde la couleur (filtrage par canal, sortie `result.ppm`).
- Convolution = **corrélation** (masque non retourné), `R(x,y) = Σ I(x+u−c, y+v−c)·K(u,v)`.
- Bord `mirror` : réflexion sans répéter le bord (`f(−1) = f(1)`), comme `img_get_border`.
- Bord `partial` : seuls les coefficients dont le pixel est dans l'image sont utilisés ; si la somme du noyau `S ≠ 0`, le résultat est multiplié par `S / S_utilisée` (luminance préservée au bord). Si `S = 0` (noyau dérivateur), les termes hors image sont ignorés.
- `normalize=true` : division par la somme des coefficients avant application, ignorée si la somme est nulle.
- Tout paramètre invalide, hors bornes ou inconnu est rejeté avec le code `2` (jamais corrigé silencieusement).

## Organisation

```
src/main.c      contrat CLI (--list, --help, selftest, codes retour, stdout JSON)
src/params.c    lecture/validation des --param
src/conv.c      moteur de corrélation 2D (4 modes de bord)
src/algo_*.c    un fichier par algorithme (+ son auto-test)
src/plane.c     plan de calcul en double, conversions image <-> plan
src/imgio.c     copie du code de référence shared/imgio (non modifiée)
rust/src/       version Rust : même découpage (main, params, plane, conv, gauss, algos/*.rs) ;
                imgio.rs copié du cahier des charges §8.2 (non modifié)
tests/          images, cas de test, sorties attendues, run_tests.sh
```

## Tests

- `bin/traitimg-m05 selftest` : round-trip imgio, puis pour chaque algorithme des valeurs calculées à la main (corrélation, 4 modes de bord, normalisation, symétrie du noyau gaussien, séparabilité, unsharp mask, relief) et le rejet des paramètres invalides.
- `tests/run_tests.sh` : `--list` identique à `manifest.json`, 16 cas de `tests/cases.json` (sorties comparées à `tests/expected/` avec la tolérance du cas), et les codes d'erreur du contrat (2 et 3).
- Les sorties de référence ont été vérifiées contre une implémentation Python indépendante (écart 0). `gaussian_separable` est comparé directement à la sortie de `gaussian` (tolérance ±1 du cahier ; en pratique identique à l'octet près).
- Validé avec `tools/validate.py algos/m05` (11/11) et `tools/run_tests.py --only m05` (16/16).
- Les images de test se régénèrent avec `python3 tests/gen_images.py`.

## Limitations connues

- Les 6 algorithmes de base convertissent la couleur en gris (sortie `result.pgm` imposée) ; pour garder la couleur, utiliser `filter_rgb`.
- `mean`, `gaussian`, `gaussian_separable`, `sharpen` et `emboss` utilisent le bord `replicate` (le cahier ne prévoit pas de paramètre `border` pour eux) ; seul `convolve` expose les 4 modes.
- Taille de noyau maximale : 15 pour `convolve` et `mean`, 31 pour les filtres gaussiens. Pire cas mesuré sur 512×512 : ~0,3 s (gaussien 31×31).
- `sharpen` avec une forte intensité amplifie aussi le bruit (comportement normal d'un passe-haut).
