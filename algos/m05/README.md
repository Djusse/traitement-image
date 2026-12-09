# M05 — Convolution et filtres linéaires

**Responsable :** Darelle Hapket · **Langage :** C (C11, aucune dépendance) · **Chapitre du cours :** 3

## Compilation et tests

```bash
cd algos/m05
./build.sh                 # produit bin/traitimg-m05
bin/traitimg-m05 --list    # manifeste JSON
bin/traitimg-m05 selftest  # auto-tests (résumé sur stderr)
tests/run_tests.sh         # cas de tests/cases.json + cas d'erreur du contrat
```

## Algorithmes

| id | Statut | Description | Paramètres |
|---|---|---|---|
| `convolve` | obligatoire | Corrélation 2D avec un noyau saisi (CSV ligne par ligne) ; normalisation optionnelle ; bords `zero`, `replicate`, `mirror`, `partial`. | `ksize` 3–15 impair (3), `kernel` (identité), `normalize` (false), `border` (replicate) |
| `mean` | obligatoire | Filtre moyenneur : coefficients `1/k²`, bord replicate. | `ksize` 3–15 impair (3) |
| `gaussian` | obligatoire | Filtre gaussien 2D, noyau `exp(−(u²+v²)/(2σ²))` normalisé à 1, bord replicate. | `ksize` 3–31 impair (5), `sigma` 0.1–10 (1.0) |
| `gaussian_separable` | obligatoire | Même gaussienne en deux passes 1D (horizontale puis verticale) ; testé égal à `gaussian` à ±1 près. | `ksize` 3–31 impair (5), `sigma` 0.1–10 (1.0) |
| `sharpen` | obligatoire | Masque flou : `out = in + amount·(in − gauss(in))`, calcul en double, clamp à l'écriture. | `amount` 0–5 (1.0), `ksize` 3–31 impair (5), `sigma` 0.1–10 (1.0) |
| `emboss` | bonus | Relief : noyau `[[-2,-1,0],[-1,1,1],[0,1,2]]` non normalisé + 128, bord replicate. | — |

## Exemples

```bash
# Sobel horizontal, bord miroir
bin/traitimg-m05 convolve --in tests/images/gray256.pgm --out /tmp/o \
    --param ksize=3 --param kernel=-1,0,1,-2,0,2,-1,0,1 --param border=mirror
```

## Conventions appliquées

- Calcul interne en `double`, conversion 8 bits uniquement à l'écriture (clamp 0–255, arrondi `(int)(v+0.5)`).
- Entrée `any` : une image RVB est convertie en gris (BT.601 `0.299R + 0.587G + 0.114B`) avant filtrage ; la sortie est toujours `result.pgm`.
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
tests/          images, cas de test, sorties attendues, run_tests.sh
```
