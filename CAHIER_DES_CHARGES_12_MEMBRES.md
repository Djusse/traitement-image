# Cahier des charges — Projet de Traitement d'Image

**Répartition des algorithmes en 12 lots individuels + contrat d'intégration**

Version 1.1 — document de référence de l'équipe. À lire en entier avant d'écrire la moindre ligne de code.

---

## Sommaire

1. [Le projet en 30 secondes](#1-le-projet-en-30-secondes)
2. [Architecture cible](#2-architecture-cible)
3. [Le contrat d'intégration (partie la plus importante)](#3-le-contrat-dintégration)
4. [Conventions numériques obligatoires](#4-conventions-numériques-obligatoires)
5. [Organisation du dépôt et de ton dossier](#5-organisation-du-dépôt-et-de-ton-dossier)
6. [Répartition des 12 lots](#6-répartition-des-12-lots)
7. [Fiches détaillées par lot](#7-fiches-détaillées-par-lot)
8. [Code de référence `imgio` (à copier tel quel)](#8-code-de-référence-imgio)
9. [Squelettes de programme et scripts de build](#9-squelettes-de-programme-et-scripts-de-build)
10. [Tests et auto-validation](#10-tests-et-auto-validation)
11. [Workflow Git et jalons](#11-workflow-git-et-jalons)
12. [Ce que fait l'interface web (pour information)](#12-ce-que-fait-linterface-web)
13. [Checklist de livraison](#13-checklist-de-livraison)
14. [Pièges classiques et FAQ](#14-pièges-classiques-et-faq)
15. [Journal des modifications](#15-journal-des-modifications-de-ce-document)

---

## 1. Le projet en 30 secondes

Nous sommes **12**. Chacun implémente **un lot d'algorithmes** issu du cours, dans le langage de son choix (**Rust ou C uniquement**). Le responsable du projet (chef d'équipe) développe **une interface web unique** qui permet au professeur de charger une image, de choisir un algorithme, de régler ses paramètres, de lancer le calcul et de comparer avant/après.

**Règle d'or :**

> Personne ne touche au code de l'interface web.
> Personne ne touche au dossier d'un autre membre.
> Tout le monde produit **un exécutable en ligne de commande** qui respecte **exactement** le contrat de la section 3.

Le cours source (formules, masques, étapes) est dans [`ALGORITHMES_TRAITEMENT_IMAGE.md`](ALGORITHMES_TRAITEMENT_IMAGE.md) et dans les PDF du dossier [`cours/`](cours).

---

## 2. Architecture cible

```
                        ┌─────────────────────────────┐
                        │   Navigateur (professeur)   │
                        │  upload image · formulaire  │
                        │  · avant/après · export     │
                        └──────────────┬──────────────┘
                                       │ HTTP / JSON
                        ┌──────────────▼──────────────┐
                        │   Interface web (chef)      │
                        │   lit registry.json         │
                        │   génère les formulaires    │
                        │   appelle les binaires      │
                        └──────────────┬──────────────┘
                                       │ processus + fichiers
        ┌──────────┬──────────┬────────┼────────┬──────────┬──────────┐
        ▼          ▼          ▼        ▼        ▼          ▼          ▼
    traitimg-  traitimg-  traitimg-  ...   traitimg-  traitimg-  traitimg-
       m01        m02        m03              m10        m11        m12
     (C/Rust)   (C/Rust)   (C/Rust)         (C/Rust)   (C/Rust)   (C/Rust)
```

**Conséquence directe :** le langage de chaque lot est **invisible** pour l'interface web. C'est pour cela que le contrat est un **protocole de fichiers + ligne de commande**, et non pas une bibliothèque partagée.

---

## 3. Le contrat d'intégration

> Cette section est **normative**. Un lot qui ne la respecte pas ne peut pas être intégré, même si ses algorithmes sont corrects.

### 3.1 Arborescence imposée pour chaque lot

```
algos/mXX/
├── manifest.json          # descripteur des algorithmes (voir 3.6)
├── README.md              # doc courte : algos, paramètres, exemples, limites
├── build.sh               # produit bin/traitimg-mXX (exécutable)
├── bin/traitimg-mXX       # binaire final, exécutable, sans dépendance externe
├── src/                   # ton code source, organisation libre
└── tests/
    ├── images/            # images d'entrée (≤ 512×512, PGM/PPM)
    ├── expected/          # sorties attendues
    ├── cases.json         # description des cas de test
    └── run_tests.sh       # exécute les cas de test
```

`mXX` est le numéro de ton lot sur deux chiffres : `m01`, `m02`, … `m12`.

### 3.2 Invocation

```bash
bin/traitimg-mXX <algo_id> --in <fichier.pgm|.ppm> --out <dossier> [--param nom=valeur]...
```

Commandes spéciales :

| Commande | Effet | Code retour |
|---|---|---|
| `bin/traitimg-mXX --list` | affiche sur **stdout** le contenu exact de `manifest.json` | 0 |
| `bin/traitimg-mXX selftest` | exécute les tests internes, écrit un résumé sur **stderr** | 0 si tout passe, 1 sinon |
| `bin/traitimg-mXX --help` | aide sur stdout | 0 |

Règles :

- `--out` est un **dossier** (l'interface le crée avant l'appel, mais ton programme doit le créer avec `mkdir -p` s'il n'existe pas).
- Tu écris **uniquement** dans `--out`. Jamais ailleurs. Jamais de fichier temporaire dans le dossier courant.
- `--in` peut être absent pour un algorithme qui n'a pas besoin d'image d'entrée (aucun dans notre répartition, mais prévois le cas).
- L'ordre des `--param` est libre, les valeurs peuvent contenir des espaces → l'interface les passe **entre guillemets**.
- Les images supplémentaires (opérations entre deux images) passent par un `--param` de type `image` ou `image_list`.

Exemples :

```bash
bin/traitimg-m06 median --in /tmp/in.pgm --out /tmp/o --param ksize=5
bin/traitimg-m07 spectral_lowpass --in /tmp/in.pgm --out /tmp/o \
    --param cutoff=0.2 --param type=butterworth --param order=2
bin/traitimg-m03 add --in /tmp/a.pgm --out /tmp/o --param ref=/tmp/b.pgm
bin/traitimg-m03 average --in /tmp/a.pgm --out /tmp/o \
    --param refs=/tmp/a.pgm,/tmp/b.pgm,/tmp/c.pgm
```

### 3.3 Format des images

**Entrée :** PGM binaire (`P5`) pour le gris, PPM binaire (`P6`) pour la couleur. Les variantes ASCII `P2`/`P3` doivent aussi être acceptées (le code de référence le fait).

**Sortie :** PGM `P5` si l'image est en gris (1 canal), PPM `P6` si elle est en couleur (3 canaux). Toujours `maxval = 255`, toujours 8 bits.

- Le nom de fichier de sortie est **imposé** par le manifeste (ex. `result.pgm`). L'extension doit correspondre au type (`gray`/`binary` → `.pgm`, `rgb` → `.ppm`).
- Une sortie `binary` est un PGM dont les valeurs sont **exactement 0 ou 255** (pas 0/1 : le professeur doit voir l'image à l'écran).
- Les tailles de sortie sont **identiques** à l'entrée, sauf mention explicite dans le manifeste (`"geometry": "free"`), cas des recadrages/rotations/redimensionnements.
- Ne produis jamais de PNG/JPEG en sortie : c'est l'interface qui convertit pour l'affichage.

### 3.4 Paramètres

Syntaxe : `--param nom=valeur`, répétable, sans espace autour du `=`.

Types autorisés dans le manifeste :

| `type` | Valeur transmise | Exemple |
|---|---|---|
| `int` | entier décimal, éventuellement négatif | `--param ksize=5` |
| `float` | décimal avec point (jamais de virgule) | `--param sigma=1.8` |
| `bool` | `true` ou `false` | `--param absolute=true` |
| `enum` | une des valeurs listées | `--param border=mirror` |
| `image` | chemin absolu vers un PGM/PPM | `--param ref=/tmp/b.pgm` |
| `image_list` | chemins absolus séparés par des virgules, **sans espace** | `--param refs=/a.pgm,/b.pgm` |
| `string` | texte libre (liste de points, seuils…) | `--param points=10,20;30,40` |

**Validation obligatoire :** tout paramètre hors bornes (`min`/`max`) ou de type invalide doit être rejeté avec le code retour `2` et un message clair sur **stderr**. Ne « corrige » jamais silencieusement une valeur : le professeur doit voir l'erreur.

Si un paramètre a un `default` dans le manifeste et qu'il n'est pas fourni, tu **dois** utiliser cette valeur par défaut.

### 3.5 Sorties multiples et sorties JSON

Un algorithme peut produire **plusieurs fichiers**. Types :

| `type` | Extension | Contenu |
|---|---|---|
| `gray` | `.pgm` | image 8 bits |
| `binary` | `.pgm` | image 0/255 |
| `rgb` | `.ppm` | image couleur 24 bits |
| `json` | `.json` | métadonnées / mesures / listes |

Le JSON de sortie doit être **UTF-8, valide, sans commentaire**, avec des clés en `snake_case`. Exemples de contenus attendus :

```json
{ "threshold": 127, "sigma_within": 812.4 }
```
```json
{ "count": 7, "regions": [ {"label":1,"area":1523,"bbox":[12,40,88,96]}, ... ] }
```
```json
{ "lines": [ {"rho": 42.0, "theta": 0.79, "votes": 118}, ... ] }
```

### 3.6 Le descripteur `manifest.json`

C'est **la source de vérité** pour l'interface web : elle génère automatiquement les formulaires à partir de ce fichier. Un champ mal écrit = un formulaire cassé.

Schéma :

```json
{
  "schema": 1,
  "group": "M06",
  "owner": "Nom Prénom",
  "binary": "traitimg-m06",
  "language": "c",
  "algorithms": [
    {
      "id": "median",
      "label": "Filtre médian",
      "chapter": 3,
      "summary": "Remplace chaque pixel par la médiane de son voisinage N×N. Robuste au bruit poivre et sel.",
      "status": "obligatoire",
      "input": "gray",
      "outputs": [
        { "file": "result.pgm", "type": "gray", "label": "Image filtrée" }
      ],
      "params": [
        { "name": "ksize", "label": "Taille du noyau", "type": "int",
          "default": 3, "min": 3, "max": 15, "step": 2 }
      ]
    }
  ]
}
```

Champs obligatoires :

| Champ | Rôle |
|---|---|
| `schema` | toujours `1` |
| `group` | `"M01"` … `"M12"` |
| `owner` | ton nom, pour que le chef sache qui contacter |
| `binary` | nom exact du binaire, `traitimg-mXX` |
| `language` | `"c"` ou `"rust"` |
| `algorithms[].id` | identifiant **unique dans tout le projet**, `snake_case` |
| `algorithms[].label` | titre affiché, en français |
| `algorithms[].chapter` | numéro du chapitre du cours (1 à 7) |
| `algorithms[].summary` | 1 à 2 phrases : ce que fait l'algo, pour le professeur |
| `algorithms[].status` | `"obligatoire"` ou `"bonus"` |
| `algorithms[].input` | `"gray"`, `"rgb"` ou `"any"` |
| `algorithms[].outputs` | au moins un fichier ; `label` affiché dans l'interface |
| `algorithms[].params` | tableau ; peut être vide `[]` |

Champs optionnels utiles : `"geometry": "free"` (les dimensions de sortie diffèrent de l'entrée), `"notes": "..."` (limitation connue).

`--list` doit afficher **exactement** ce JSON (le chef vérifie avec `diff <(jq -S . manifest.json) <(bin/traitimg-mXX --list | jq -S .)`).

### 3.7 Codes retour et protocole stdout

| Code | Signification |
|---|---|
| `0` | succès |
| `2` | argument invalide, algorithme inconnu, paramètre manquant/hors bornes |
| `3` | image d'entrée illisible, format non supporté, dimensions incohérentes |
| `4` | opération impossible (ex. couleur demandée sur une image grise) |
| `5` | erreur interne (allocation, I/O en écriture) |

**stdout ne contient qu'une seule ligne JSON**, et rien d'autre :

```json
{"status":"ok","outputs":["result.pgm"],"ms":12.4}
```
```json
{"status":"error","code":3,"message":"cannot read /tmp/x.pgm"}
```

Tous les messages de debug, traces, avertissements vont sur **stderr**. Un `printf` de debug oublié sur stdout casse l'intégration : c'est l'erreur la plus fréquente, fais-y attention.

---

## 4. Conventions numériques obligatoires

Sans ces conventions, deux membres obtiendront des résultats différents pour le même algorithme, et les tests croisés seront impossibles.

| Sujet | Convention imposée |
|---|---|
| **Coordonnées** | origine en **haut à gauche**, `x` = colonne, `y` = ligne. `I(x,y)` = ligne `y`, colonne `x`. |
| **Calcul interne** | en `double` (ou `f64`). Conversion en 8 bits **uniquement à l'écriture**. |
| **Arrondi** | `(int)(v + 0.5)` après clamp, donc arrondi au plus proche, demi vers le haut. |
| **Clamp** | `0 … 255` systématiquement à l'écriture. |
| **Convolution** | **corrélation** (masque non retourné) : `R(x,y) = Σ_u Σ_v I(x+u−c, y+v−c) · K(u,v)` avec `c = (k−1)/2`. C'est la convention d'OpenCV ; identique à la formule du cours pour les noyaux symétriques. |
| **Bordure par défaut** | `replicate` (on répète le pixel du bord). Valeurs possibles : `zero`, `replicate`, `mirror`, `partial`. |
| **Noyaux** | taille **impaire** obligatoire (`3`, `5`, `7`…). Rejeter une taille paire avec le code `2`. |
| **Normalisation d'un noyau** | si `normalize=true`, on divise par la somme des coefficients **avant** application ; si la somme est nulle, on n'applique pas de normalisation. |
| **Conversion RVB → gris** | `0.299·R + 0.587·G + 0.114·B` (ITU-R BT.601). Utilisée partout, sans exception. |
| **Phase et direction** | Phase (sortie FFT) : `atan2(imag,real)`, remappe `[−π,π]` vers 0–255 avec `(phase/(2π)+0.5)·255`. Direction de gradient : `atan2(Gy,Gx)`, remappe `[−π,π]` vers 0–255 de la même manière. |
| **Luminance** | moyenne arithmétique de tous les pixels du canal. |
| **Écart-type** | écart-type de population : `sqrt( Σ(x−μ)² / N )`. |
| **Histogramme normalisé** | `h_n(i) = h(i) / N` avec `N = w·h`. |
| **Binarisation** | 0 ou **255** en sortie. |
| **Connectivité** | **8-connexité** pour les objets/régions, **4-connexité** pour les contours. Toujours exposée comme paramètre quand c'est pertinent. |
| **Étiquetage** | fond = 0, objets numérotés `1, 2, 3, …` dans l'**ordre du parcours raster** (haut→bas, gauche→droite) du premier pixel rencontré. Cet ordre est **déterministe** et sera testé. |
| **Élément structurant** | par défaut `cross` 3×3 (4-connexité). Paramètre `se` : `cross`, `square`, `disk`. Paramètre `size` : entier impair. |
| **Aléatoire** | **xorshift32**, graine par défaut `1234`, cf. code ci-dessous. Aucun usage de `rand()` de la libc, qui diffère d'une plateforme à l'autre. **Ordre strict des tirages** : parcours raster `(y=0..h-1, x=0..w-1)` pour les bruits, sinon documenté dans la fiche de l'algo. |
| **FFT** | zero-padding à la **puissance de 2 supérieure** en largeur et hauteur, puis recadrage au format d'origine. `cutoff` exprimé en fraction de la fréquence de Nyquist, dans `]0, 1]`. |
| **Déterminisme** | deux exécutions avec les mêmes entrées produisent des fichiers **identiques à l'octet près**. |

Générateur aléatoire imposé (même séquence en C et en Rust) :

```c
static uint32_t rng_state = 1234u;
static uint32_t rng_next(void) {
    uint32_t x = rng_state;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return rng_state = x;
}
static double rng_double(void) { return (double)rng_next() / 4294967296.0; }  /* [0,1) */
```

```rust
pub struct Rng(u32);
impl Rng {
    pub fn new(seed: u32) -> Self { Rng(if seed == 0 { 1234 } else { seed }) }
    pub fn next_u32(&mut self) -> u32 {
        let mut x = self.0;
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        self.0 = x; x
    }
    pub fn next_f64(&mut self) -> f64 { self.next_u32() as f64 / 4294967296.0 }
}
```

Bruit gaussien : Box–Muller, deux tirages uniformes `u1, u2`, `z = sqrt(-2·ln(u1))·cos(2π·u2)`.

---

## 5. Organisation du dépôt et de ton dossier

### 5.1 Dépôt unique (monorepo)

```
traitement-image/
├── README.md
├── ALGORITHMES_TRAITEMENT_IMAGE.md     # synthèse du cours (référence)
├── CAHIER_DES_CHARGES_12_MEMBRES.md    # ce document
├── cours/                              # les 7 PDF
├── shared/
│   ├── imgio/                          # code de référence, lecture seule
│   └── images/                         # images de test communes (lena.pgm, etc.)
├── algos/
│   ├── m01/  … m12/                    # un dossier par membre
├── app/                                # interface web (chef uniquement)
├── tools/
│   ├── scan.py                         # construit registry.json
│   ├── validate.py                     # valide manifests + binaires
│   ├── run_tests.py                    # exécute tous les cases.json
│   └── img_compare.py                  # compare deux images avec tolérance
└── registry.json                       # généré, ne pas éditer à la main
```

**Images de test communes :** Le dossier `shared/images/` contient au moins une image grise (`lena.pgm` 256×256) et une couleur (`peppers.ppm` 128×128), utilisées par tous les membres pour les tests croisés. M01 les fournit lors de la livraison de `imgio`.

### 5.2 Règles de propriété

| Dossier | Qui peut écrire |
|---|---|
| `algos/mXX/**` | **uniquement** le membre du lot `XX` |
| `app/**`, `tools/**`, `registry.json` | chef d'équipe uniquement |
| `shared/imgio/**` | M01 lors de la livraison initiale, puis personne (lecture seule, copie locale) |
| `shared/images/**` | M01 lors de la livraison initiale, puis personne |
| `cours/**`, les deux `.md` de référence | personne (lecture seule) |

> **Tu ne modifies jamais un fichier en dehors de `algos/mXX/`.** Un PR qui touche autre chose est refusé automatiquement. C'est ce qui garantit qu'il n'y aura **aucun conflit Git** au moment du rassemblement.

### 5.3 Pourquoi copier `imgio` dans ton dossier ?

La lecture/écriture PGM est le seul code réellement commun. Plutôt qu'une bibliothèque partagée (qui créerait des dépendances entre lots et des conflits), **chacun intègre sa copie** du fichier de référence de la section 8, sans la modifier. Trois avantages : aucun couplage, aucun conflit, et si un bug de format apparaît, on corrige un seul fichier de référence puis tout le monde recopie.

### 5.4 Build

Ton `build.sh` doit fonctionner **sur une machine neuve** disposant seulement de `gcc` + `make`, ou de `cargo`. Zéro dépendance externe : pas de `libpng`, pas de `OpenCV`, pas de crate Rust tierce.

```bash
#!/usr/bin/env bash
# algos/m06/build.sh
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p bin
# --- version C ---
gcc -O2 -std=c11 -Wall -Wextra -o bin/traitimg-m06 src/*.c -lm
# --- version Rust (remplace la ligne ci-dessus) ---
# cargo build --release
# cp target/release/traitimg-m06 bin/traitimg-m06
chmod +x bin/traitimg-m06
echo "OK -> bin/traitimg-m06"
```

**Interdit :** un binaire qui dépend d'une bibliothèque installée à la main sur ta machine. Le chef exécutera `build.sh` depuis un clone neuf ; si ça ne compile pas, le lot est refusé.

---

## 6. Répartition des 12 lots

| Lot | Thème | Chapitre(s) | Nb d'algos | Charge | Dépendances |
|---|---|---|---|---|---|
| **M01** | Socle : I/O, statistiques, conversions | 1–2 | 7 | Moyenne–forte | aucune (fournit `imgio`) |
| **M02** | Transformations ponctuelles et histogramme | 2 | 10 | Moyenne | M01 (théorique) |
| **M03** | Arithmétique et logique entre images | 2 | 9 | Faible | M01 |
| **M04** | Géométrie et interpolation | 2 | 7 | Moyenne | M01 |
| **M05** | Convolution et filtres linéaires | 3 | 6 | Moyenne | M01 |
| **M06** | Filtres non linéaires et bruit | 3 | 6 | Faible–moyenne | M01 |
| **M07** | Transformée de Fourier et filtrage spectral | 4 | 8 | **Forte** | M01 |
| **M08** | Contours : dérivées premières | 5 | 8 | Moyenne | M01 |
| **M09** | Contours : dérivées secondes et Hough | 5 | 7 | **Forte** | M01, M08 (concept) |
| **M10** | Segmentation par seuillage et k-moyennes | 6 | 7 | Moyenne–forte | M01 |
| **M11** | Segmentation en régions et images binaires | 6–7 | 8 | **Forte** | M01 |
| **M12** | Morphologie mathématique | 7 | 8 | Moyenne | M01, M11 (concept) |

**Total : 91 entrées**, dont 76 obligatoires et 15 bonus.

**Note importante :** Les lots M07, M09 et M11 sont les plus exigeants (algorithmes complexes, mathématiques lourdes). Si un membre se sent moins à l'aise avec les mathématiques avancées, préférer M03, M04 ou M06.

« Dépendances » est **indicatif et conceptuel** : grâce au contrat, **aucun lot n'a besoin du code d'un autre lot pour compiler ou pour être testé**. Chacun peut travailler en parallèle dès le premier jour.

> ⚠️ Les lots M07, M09, M11 sont les plus lourds. Si tu te sens à l'aise, prends-les ; sinon, signale-le au chef qui rééquilibrera (voir §11.4).

---

## 7. Fiches détaillées par lot

Légende : **P** = priorité — `O` obligatoire, `B` bonus (à faire seulement si le reste est terminé et testé).

Les formules complètes de chaque algorithme sont dans [`ALGORITHMES_TRAITEMENT_IMAGE.md`](ALGORITHMES_TRAITEMENT_IMAGE.md), chapitre indiqué.

### M01 — Socle : I/O, statistiques, conversions

*Responsable : ____________________*

| id | P | Ce que fait l'algorithme | Paramètres | Sorties |
|---|---|---|---|---|
| `info` | O | Lit l'image et renvoie ses métadonnées (dimensions, canaux, min/max, taille mémoire). Ne modifie rien. | — | `info.json` |
| `histogram` | O | Calcule l'histogramme 256 bins et l'histogramme cumulé du canal demandé. | `channel` enum `gray,r,g,b` = `gray` | `histogram.json` |
| `stats` | O | Statistiques globales : moyenne (luminance), min, max, écart-type (contraste), médiane, dynamique. | `channel` enum = `gray` | `stats.json` |
| `gray_from_rgb` | O | Convertit une image couleur en niveaux de gris (BT.601), ou l'identité si déjà grise. | — | `result.pgm` |
| `channel_extract` | O | Extrait un canal R, G ou B d'une image couleur. | `channel` enum `r,g,b` = `r` | `result.pgm` |
| `quantize` | O | Réduit le nombre de niveaux de gris à `2^bits` puis réétale sur 0–255 : `q = round(v/255·(L−1))·255/(L−1)`, `L = 2^bits`. Illustre la quantification du cours. | `bits` int = 4, min 1, max 8 | `result.pgm` |
| `downsample` | O | Sous-échantillonne en gardant 1 pixel sur `factor` (échantillonnage spatial). Dimensions de sortie `ceil(w/f)` × `ceil(h/f)` → `geometry: free`. | `factor` int = 2, 1–16 | `result.pgm` |

> **M01 est aussi le dépositaire du code de référence `imgio`.** Tu écris la version C **et** la version Rust de la section 8, tu les testes sur 3 images (gris, couleur, ASCII), et tu les publies dans `shared/imgio/`. Les autres membres les recopient.

### M02 — Transformations ponctuelles et histogramme

*Responsable : ____________________*

| id | P | Ce que fait l'algorithme | Paramètres | Sorties |
|---|---|---|---|---|
| `contrast_linear` | O | Étire la dynamique `[min,max]` de l'image vers `[0,255]`. Sur RGB : traite chaque canal séparément. | — | `result.pgm` ou `.ppm` |
| `contrast_saturate` | O | Étirement linéaire avec saturation : valeurs `< Smin` → 0, `> Smax` → 255, linéaire entre les deux. | `smin` int = 50, `smax` int = 200 | `result.pgm` |
| `contrast_piecewise` | O | Transformation linéaire par morceaux définie par 4 points `(0,0)`, `(p1x,p1y)`, `(p2x,p2y)`, `(255,255)`. Rejeter si `p1x >= p2x` (code 2). | `p1x`=64, `p1y`=32, `p2x`=192, `p2y`=224 | `result.pgm` |
| `gamma` | O | Correction gamma : `out = 255·(in/255)^γ`. Sur RGB : par canal. | `gamma` float = 1.0, 0.1–5.0 | `result.pgm` ou `.ppm` |
| `invert` | O | Négatif : `out = 255 − in`. | — | `result.pgm` |
| `equalize_global` | O | Égalisation d'histogramme globale (4 étapes du cours : histo, normalisation, CDF, transformation). Sur RGB : convertir en gris d'abord (entrée RGB refusée). | — | `result.pgm` |
| `equalize_local` | O | Égalisation dans une fenêtre glissante `w×w` autour de chaque pixel (bords en `replicate`). Entrée grise uniquement. | `window` int = 7, impair 3–31 | `result.pgm` |
| `hist_match` | O | Spécification d'histogramme : transforme l'image pour que son histogramme se rapproche de celui de l'image de référence. Les deux images doivent avoir le même nombre de canaux. | `ref` image | `result.pgm`, `histogram.json` |
| `lut_demo` | B | Démonstration LUT : applique une transformation arbitraire via une table de 256 entrées (fournie en CSV). Utile pour tester des courbes personnalisées. | `table` string = `0,1,2,...,255` (256 valeurs séparées par des virgules) | `result.pgm` |
| `stretch_auto` | B | Étirement robuste : remappe les percentiles `low` et `high` vers 0 et 255 (ignore les pixels extrêmes). | `low` float = 1.0, `high` float = 99.0 | `result.pgm` |

### M03 — Arithmétique et logique entre images

*Responsable : ____________________*

Toutes ces opérations prennent l'image `--in` et une (ou plusieurs) image(s) de référence. Si les dimensions diffèrent, **erreur code 3** (pas de redimensionnement implicite). Les images couleur sont traitées canal par canal.

| id | P | Ce que fait l'algorithme | Paramètres | Sorties |
|---|---|---|---|---|
| `logic_and` | O | ET logique pixel à pixel, après binarisation au seuil `threshold`. Intersection de masques. | `ref` image, `threshold` int = 128 | `result.pgm` (binaire) |
| `logic_or` | O | OU logique pixel à pixel après binarisation. Union de masques. | `ref` image, `threshold` int = 128 | `result.pgm` (binaire) |
| `logic_xor` | O | OU exclusif : pixels appartenant à un seul des deux masques. | `ref` image, `threshold` int = 128 | `result.pgm` (binaire) |
| `logic_not` | O | Complément : inversion d'un masque binaire. | `threshold` int = 128 | `result.pgm` (binaire) |
| `add` | O | Addition saturée : `min(a+b, 255)`. Additionner une image à elle-même augmente la luminance. | `ref` image | `result.pgm` |
| `sub` | O | Soustraction saturée : `max(a−b, 0)`, ou valeur absolue `|a−b|` si `absolute=true` (détection de mouvement/défauts). | `ref` image, `absolute` bool = false | `result.pgm` |
| `mul` | O | Multiplication par un ratio avec saturation : `min(a·ratio, 255)`. Ajuste contraste/luminosité. | `ratio` float = 1.5, 0–8 | `result.pgm` |
| `blend` | O | Mélange pondéré : `α·a + (1−α)·b`. | `ref` image, `alpha` float = 0.5, 0–1 | `result.pgm` |
| `average` | O | Moyenne de `N` images (réduction du bruit par accumulation) : `(1/N)·Σ Iₖ`. La liste inclut l'image `--in`. | `refs` image_list | `result.pgm` |

### M04 — Géométrie et interpolation

*Responsable : François-Charles ATANGA 22P509*

**Note :** Les opérations de ce lot ne sont pas issues des PDF du cours, ce sont des **utilitaires** pour l'interface (recadrage, zoom) et la démonstration des méthodes d'interpolation (chapitre 2).

| id | P | Ce que fait l'algorithme | Paramètres | Sorties |
|---|---|---|---|---|
| `resize_nearest` | O | Redimensionnement par duplication/plus proche voisin (effet d'escalier). | `scale` float = 2.0, 0.1–8.0 | `result.pgm` (`geometry: free`) |
| `resize_bilinear` | O | Interpolation bilinéaire (4 voisins) pour le zoom. | `scale` float = 2.0 | `result.pgm` (`geometry: free`) |
| `resize_bicubic` | O | Interpolation bicubique (16 voisins, noyau cubique du cours, extrapolation aux bords). | `scale` float = 2.0 | `result.pgm` (`geometry: free`) |
| `flip` | O | Miroir horizontal, vertical ou les deux. | `axis` enum `h,v,both` = `h` | `result.pgm` |
| `rotate90` | O | Rotation d'un multiple de 90° dans le sens horaire. | `quarter` int = 1, 0–3 | `result.pgm` (`geometry: free`) |
| `rotate` | B | Rotation d'un angle quelconque autour du centre, interpolation bilinéaire, fond `fill`. | `angle` float = 30, −360–360 ; `fill` int = 0 | `result.pgm` |
| `crop` | O | Recadrage rectangulaire (utile pour les zones d'intérêt de l'interface). Si `x+width > w` ou `y+height > h`, rejeter avec le code 2 (pas de clamp implicite). | `x`,`y`,`width`,`height` int | `result.pgm` (`geometry: free`) |

Les dimensions de sortie doivent être **calculées de façon déterministe** : `new_w = max(1, round(w·scale))`, idem en hauteur.

### M05 — Convolution et filtres linéaires

*Responsable : ____________________*

| id | P | Ce que fait l'algorithme | Paramètres | Sorties |
|---|---|---|---|---|
| `convolve` | O | Convolution générique avec un noyau arbitraire fourni par l'utilisateur (format CSV ligne par ligne). Cœur pédagogique du chapitre 3. | `ksize` int = 3 ; `kernel` string = `0,0,0,0,1,0,0,0,0` ; `normalize` bool = false ; `border` enum `zero,replicate,mirror,partial` = `replicate` | `result.pgm` |
| `mean` | O | Filtre moyenneur : tous les coefficients `1/k²`. Lisse, réduit le bruit, floute les contours. | `ksize` int = 3, impair 3–15 | `result.pgm` |
| `gaussian` | O | Filtre gaussien 2D : noyau calculé depuis `sigma`, `G(u,v) = exp(−(u²+v²)/(2σ²))`, normalisé à 1. Meilleur lissage que le moyenneur. | `ksize` int = 5 ; `sigma` float = 1.0 | `result.pgm` |
| `gaussian_separable` | O | Même filtre gaussien mais en deux passes 1D (séparabilité). Doit donner le même résultat que `gaussian` à ±1 niveau près. | `ksize`, `sigma` | `result.pgm` |
| `sharpen` | O | Accentuation par masque flou (unsharp mask) : `out = in + amount·(in − gauss(in))`. Filtre passe-haut spatial. | `amount` float = 1.0, 0–5 ; `ksize` int = 5 ; `sigma` float = 1.0 | `result.pgm` |
| `emboss` | B | Noyau de relief `[[-2,-1,0],[-1,1,1],[0,1,2]]` avec décalage +128 pour visualiser. Démonstration de noyau non normalisé. | — | `result.pgm` |

`kernel` est une liste de `ksize×ksize` flottants séparés par des virgules, ligne par ligne. Exemple pour Sobel horizontal `3×3` : `--param ksize=3 --param kernel=-1,0,1,-2,0,2,-1,0,1`. Rejeter si le nombre de valeurs ≠ `ksize²`.

### M06 — Filtres non linéaires et bruit

*Responsable : ____________________*

| id | P | Ce que fait l'algorithme | Paramètres | Sorties |
|---|---|---|---|---|
| `median` | O | Remplace chaque pixel par la **médiane** de son voisinage `k×k`. Non linéaire, non convolutif. Élimine le bruit poivre et sel. | `ksize` int = 3, impair 3–15 ; `border` enum = `replicate` | `result.pgm` |
| `min` | O | Minimum du voisinage. Supprime les pics blancs. | `ksize` = 3 | `result.pgm` |
| `max` | O | Maximum du voisinage. Supprime les taches noires. | `ksize` = 3 | `result.pgm` |
| `rank` | B | Filtre de rang : `rank=0` → min, `rank=0.5` → médian, `rank=1` → max. Généralise les trois précédents. | `ksize` = 3 ; `rank` float = 0.5, 0–1 | `result.pgm` |
| `noise_salt_pepper` | O | Ajoute un bruit poivre et sel (sert à démontrer l'efficacité du médian). `density` = proportion de pixels affectés, `pepper` = proportion de noirs parmi eux. | `density` float = 0.05 ; `pepper` float = 0.5 ; `seed` int = 1234 | `result.pgm` |
| `noise_gaussian` | O | Ajoute un bruit gaussien `N(mean, sigma²)` (Box–Muller, RNG imposé). | `sigma` float = 20 ; `mean` float = 0 ; `seed` int = 1234 | `result.pgm` |

L'ordre des tirages doit être **strictement** le parcours raster des pixels, sinon deux implémentations divergent.

### M07 — Transformée de Fourier et filtrage spectral

*Responsable : ____________________*

C'est le lot le plus exigeant. Commence par `fft`/`ifft` avec un test de round-trip (erreur maximale < 1 niveau), puis les filtres.

| id | P | Ce que fait l'algorithme | Paramètres | Sorties |
|---|---|---|---|---|
| `fft` | O | FFT 2D radix-2 après zero-padding en puissances de 2. Produit le module `log(1+|F|)` normalisé sur 0–255 et la phase remappée (voir §4). **Important** : écrit aussi deux fichiers PGM contenant la partie réelle et la partie imaginaire paddées, avec décalage +128 et clamp, dans les fichiers `fft_real.pgm` et `fft_imag.pgm`. | — | `spectrum.pgm`, `phase.pgm`, `fft_real.pgm`, `fft_imag.pgm` |
| `ifft` | O | FFT inverse à partir de la partie réelle (`--in`) et de la partie imaginaire (`imag`), recadre au format d'origine. Vérifie le round-trip. Les deux images doivent avoir les mêmes dimensions (celles paddées par `fft`). | `imag` image | `result.pgm` |
| `fft_shift` | O | Inversion des quadrants : amène la fréquence nulle (composante continue) au centre. Peut s'appliquer à `fft_real.pgm` ou au spectre. | — | `result.pgm` |
| `spectral_lowpass` | O | Filtre passe-bas fréquentiel : met à zéro les hautes fréquences au-delà de `cutoff` (fraction de Nyquist). Types : `ideal` (disque net, ringing), `gaussian`, `butterworth` (ordre `order`). | `cutoff` float = 0.2, 0.01–1.0 ; `type` enum `ideal,gaussian,butterworth` = `gaussian` ; `order` int = 2 | `result.pgm`, `mask.pgm` |
| `spectral_highpass` | O | Filtre passe-haut fréquentiel : supprime les basses fréquences proches du centre. Fait ressortir les contours. | `cutoff`, `type`, `order` | `result.pgm`, `mask.pgm` |
| `spectral_notch` | O | Filtre coupe-bande : annule des points/bandes précis du spectre (bruit périodique). `points` = liste `x1,y1;x2,y2` en coordonnées du spectre centré, `radius` = rayon du trou. | `points` string ; `radius` int = 3, 1–20 | `result.pgm`, `mask.pgm` |
| `spectral_boost` | B | Rehaussement : `out = original + gain·highpass(original)`, avec clamp. | `cutoff` = 0.1 ; `gain` float = 1.0, 0–5 | `result.pgm` |
| `fft_roundtrip` | B | Test de validation : FFT puis IFFT, compare pixel à pixel avec l'entrée, renvoie l'erreur max et l'erreur moyenne. Sortie JSON uniquement. | — | `metrics.json` |

**Contraintes :** taille maximale d'entrée 1024×1024 pour ce lot ; documenter le temps d'exécution dans le README. Attention : le padding doit être **symétrique** (centré) ou **en bas à droite** selon la convention choisie — documenter dans le README et respecter cette convention partout.

### M08 — Contours : dérivées premières

*Responsable : ____________________*

| id | P | Ce que fait l'algorithme | Paramètres | Sorties |
|---|---|---|---|---|
| `derivative` | O | Dérivée discrète 1D le long d'un axe : masque `[-1,1]` (simple) ou `[-1,0,1]` (centré). Sortie en valeur absolue. | `axis` enum `x,y` = `x` ; `kernel` enum `simple,central` = `central` | `result.pgm` |
| `roberts` | O | Opérateur de Roberts (2 masques 2×2), magnitude du gradient. Très sensible au bruit. | — | `result.pgm` |
| `prewitt` | O | Prewitt = moyenneur + dérivée. Magnitude. | — | `result.pgm` |
| `sobel` | O | Sobel = gaussienne + dérivée. Magnitude. L'opérateur de référence du cours. | — | `result.pgm` |
| `scharr` | O | Opérateur isotrope de Scharr (meilleure rotation-invariance que Sobel). | — | `result.pgm` |
| `gradient` | O | Calcule `Gx`, `Gy`, la norme `√(Gx²+Gy²)` et la direction `arctan(Gy/Gx)` dans un seul appel. Sorties multiples pour l'interface. `Gx`, `Gy` et `direction` sont écrites avec décalage +128 (convention signée, voir §4). | `operator` enum `sobel,prewitt,roberts,scharr` = `sobel` | `gx.pgm`, `gy.pgm`, `magnitude.pgm`, `direction.pgm` |
| `gradient_threshold` | O | Seuillage du gradient : contour si `|G| > threshold`, sortie binaire 0/255. | `operator` ; `threshold` int = 60, 0–255 | `result.pgm` (binaire) |
| `canny` | B | Opérateur de Canny complet : lissage gaussien, gradient de Sobel, suppression des non-maxima, seuillage par hystérésis. Produit un contour fin (1 pixel d'épaisseur). | `sigma` float = 1.4 ; `low` int = 30 ; `high` int = 80 | `result.pgm` (binaire) |

**Note :** `gx.pgm`, `gy.pgm` et `direction.pgm` sont des images **signées** : les écrire avec un décalage de `+128` pour que les valeurs restent dans 0–255.

### M09 — Contours : dérivées secondes et Hough

*Responsable : ____________________*

| id | P | Ce que fait l'algorithme | Paramètres | Sorties |
|---|---|---|---|---|
| `laplacian4` | O | Laplacien, masque `[[0,1,0],[1,-4,1],[0,1,0]]`. Sortie décalée de +128. | `mode` enum `offset,abs` = `offset` | `result.pgm` |
| `laplacian8` | O | Laplacien, masque `[[1,1,1],[1,-8,1],[1,1,1]]`. | `mode` | `result.pgm` |
| `zero_crossing` | O | Détection des passages par zéro du Laplacien (contours = frontière entre valeurs + et −), avec seuil d'amplitude. Sortie binaire. | `operator` enum `lap4,lap8` = `lap4` ; `threshold` int = 0, 0–128 | `result.pgm` (binaire) |
| `log` | B | Laplacien de Gaussienne : lissage gaussien puis Laplacien puis passage par zéro. Version « robuste » du Laplacien. | `ksize` = 5 ; `sigma` float = 1.0 ; `threshold` int = 0 | `result.pgm` (binaire) |
| `hough_lines` | O | Transformée de Hough pour droites en représentation **polaire** `ρ = x·cosθ + y·sinθ` (évite `b=∞`). Remplit un accumulateur, renvoie l'image de l'accumulateur et la liste des pics. | `threshold` int = 50 (votes min) ; `theta_step` int = 1, 1–5 (degrés) ; `rho_step` int = 1 | `accumulator.pgm`, `lines.json` |
| `hough_overlay` | O | Détecte les droites puis les **dessine** en blanc sur une copie de l'image d'origine (démonstration visuelle pour le professeur). | `threshold` = 50 ; `max_lines` int = 20 | `result.pgm` |
| `hough_circles` | B | Transformée de Hough pour cercles (rayon variable entre `rmin` et `rmax`). Accumulateur 3D → projection 2D. | `rmin` int = 10 ; `rmax` int = 60 ; `threshold` int = 40 | `accumulator.pgm`, `circles.json` |

L'accumulateur doit être **normalisé sur 0–255** pour être affichable. `lines.json` : `{"lines":[{"rho":42.0,"theta":0.79,"votes":118}]}` avec `theta` en radians.

### M10 — Segmentation par seuillage et k-moyennes

*Responsable : ____________________*

| id | P | Ce que fait l'algorithme | Paramètres | Sorties |
|---|---|---|---|---|
| `threshold` | O | Seuillage global simple : `≥ T` → 255, sinon 0. | `threshold` int = 128, 0–255 | `result.pgm` (binaire) |
| `threshold_multi` | O | Multi-seuils : `n` seuils séparent l'image en `n+1` classes (valeurs étalées sur 0–255). Les seuils doivent être fournis dans l'ordre croissant ; rejeter sinon (code 2). | `thresholds` string = `85,170` | `result.pgm` |
| `otsu` | O | Seuillage automatique d'Otsu : balaie tous les `T`, minimise la variance intra-classes `σ_w² = P₁σ₁² + P₂σ₂²`. En cas d'égalité, prendre le plus petit `T`. | — | `result.pgm` (binaire), `threshold.json` |
| `isodata` | O | Seuil automatique itératif (type Kittler/isodata) : `T₀ = moyenne`, puis `T_{k+1} = (μ₁+μ₂)/2` jusqu'à convergence (`|ΔT| < 1`). | `max_iter` int = 100 | `result.pgm`, `threshold.json` |
| `threshold_optimal` | B | Seuillage optimal par minimisation de l'erreur : suppose deux gaussiennes (objet/fond), calcule leurs paramètres depuis l'histogramme, choisit le seuil qui minimise la probabilité d'erreur `P(err) = P₁·E₁ + P₂·E₂`. Distinct d'Otsu et de Kittler. | — | `result.pgm` (binaire), `threshold.json` |
| `threshold_adaptive` | O | Seuillage local adaptatif : seuil calculé dans une fenêtre `w×w` autour de chaque pixel. Méthodes : `mean` (moyenne + offset), `bradley` (moyenne × (1−t)), `niblack` (moyenne + k·écart-type). Résout l'éclairage non uniforme. | `method` enum `mean,bradley,niblack` = `mean` ; `window` int = 15, impair 3–101 ; `offset` float = 10 ; `k` float = −0.2 | `result.pgm` (binaire) |
| `kmeans` | O | k-moyennes : partitionne les pixels en `k` groupes sur l'intensité ou la couleur (4 étapes du cours), initialisation **k-means++** avec le RNG imposé, arrêt quand les étiquettes ne bougent plus ou `max_iter`. | `k` int = 3, 2–16 ; `space` enum `gray,rgb` = `gray` ; `max_iter` int = 100 ; `seed` int = 1234 | `result.pgm`, `centers.json` |

`threshold.json` : `{"threshold":127,"sigma_within":812.4,"iterations":5}` (les champs non pertinents peuvent être omis).
`centers.json` : `{"centers":[[12,34,56],[200,180,160], ...],"counts":[1200,3400,...]}`.
`kmeans` sur `rgb` renvoie une image couleur PPM (chaque pixel prend la couleur de son centre).

### M11 — Segmentation en régions et images binaires

*Responsable : ____________________*

| id | P | Ce que fait l'algorithme | Paramètres | Sorties |
|---|---|---|---|---|
| `split_merge` | O | Division–fusion (quadtree) : diviser récursivement tout bloc dont la variance dépasse `threshold` (et dont la taille > `min_size`), puis fusionner les blocs adjacents homogènes. | `threshold` float = 100 ; `min_size` int = 4 ; `connectivity` enum `4,8` = `8` | `result.pgm`, `regions.json` |
| `region_growing` | O | Croissance de régions depuis des germes : on ajoute les voisins dont l'écart au niveau moyen de la région est `≤ tolerance`. Germes fournis (`seeds="x,y;x,y"`) ou automatiques (pixels les plus proches de la moyenne globale). | `tolerance` int = 10 ; `seeds` string = `` (vide → auto) ; `connectivity` enum `4,8` = `8` | `result.pgm`, `regions.json` |
| `label_components` | O | Étiquetage des composantes connexes en **deux parcours** (voisins haut/gauche puis bas/droite), étiquettes attribuées dans l'ordre raster. Le fond vaut 0. | `connectivity` enum `4,8` = `8` ; `threshold` int = 128 (si l'entrée n'est pas binaire) | `result.pgm` (couleurs distinctes, `rgb`), `labels.json` |
| `label_onepass` | B | Étiquetage des composantes connexes en **un seul parcours** avec table d'équivalence (union-find). Algorithme plus efficace que la version 2 parcours ; doit produire les mêmes numéros d'étiquettes (ordre raster du premier pixel). | `connectivity` enum `4,8` = `8` ; `threshold` int = 128 | `result.pgm` (rgb), `labels.json` |
| `label_contours` | B | Étiquetage des contours (pixels de transition objet/fond) avec 8-connexité, puis suppression des pixels redondants pour obtenir un contour d'épaisseur 1 pixel. | `threshold` int = 128 | `result.pgm` (binaire) |
| `freeman` | O | Codage de Freeman : parcourt le contour extérieur du premier objet et renvoie la chaîne de directions. `direction` en 8-connexité : 0=Est, 1=NE, 2=N, 3=NO, 4=O, 5=SO, 6=S, 7=SE (sens horaire). | `connectivity` enum `4,8` = `8` ; `start_x`,`start_y` int (−1 = auto : premier pixel objet en raster) | `result.pgm`, `chain.json` |
| `hysteresis` | O | Seuillage par hystérésis : on garde les pixels `> high`, puis on ajoute ceux `> low` qui sont connectés aux premiers (8-connexité). C'est le mécanisme de Canny. | `low` int = 30 ; `high` int = 80 | `result.pgm` (binaire) |
| `distance_transform` | B | Transformée de distance (D₄ Manhattan ou D₈ échiquier) : chaque pixel objet reçoit la distance au pixel de fond le plus proche. Sortie normalisée sur 0–255. Utile pour la morphologie et la squelettisation. | `metric` enum `d4,d8` = `d8` | `result.pgm` |

`labels.json` : `{"count":7,"components":[{"label":1,"area":1523,"bbox":[x,y,w,h],"centroid":[x,y]}]}`.
`chain.json` : `{"start":[12,40],"codes":[0,0,1,2,...],"length":312}`.

Pour `label_components` et `label_onepass`, la couleur de chaque étiquette doit être **déterministe** : `R = (37·label) % 256`, `G = (97·label) % 256`, `B = (151·label) % 256`.

### M12 — Morphologie mathématique

*Responsable : ____________________*

Toutes les opérations partagent le même paramétrage d'élément structurant.

| id | P | Ce que fait l'algorithme | Paramètres | Sorties |
|---|---|---|---|---|
| `erode` | O | Érosion : si **un seul** pixel de l'élément structurant tombe sur du fond, le pixel central devient fond. Rétrécit les objets, supprime les détails fins. | `se` enum `cross,square,disk` = `cross` ; `size` int = 3, impair | `result.pgm` (binaire) |
| `dilate` | O | Dilatation : si **au moins un** pixel du masque appartient à l'objet, le pixel central devient objet. Grossit, bouche les trous, reconnecte. | `se`, `size` | `result.pgm` (binaire) |
| `opening` | O | Ouverture = érosion puis dilatation. Supprime les petits objets et les pointes. | `se`, `size` | `result.pgm` (binaire) |
| `closing` | O | Fermeture = dilatation puis érosion. Bouche les trous et les fissures. | `se`, `size` | `result.pgm` (binaire) |
| `gradient_internal` | O | Contour intérieur : `image − érodée`. | `se`, `size` | `result.pgm` (binaire) |
| `gradient_external` | O | Contour extérieur : `dilatée − image`. | `se`, `size` | `result.pgm` (binaire) |
| `gradient_morpho` | O | Gradient morphologique : `dilatée − érodée` (contour épais des deux côtés). | `se`, `size` | `result.pgm` (binaire) |
| `tophat` | B | Chapeau haut-de-forme : `image − ouverture` (met en évidence les petits objets clairs). | `se`, `size` | `result.pgm` |

L'entrée doit être binarisée à 128 si elle ne l'est pas déjà (documente-le). Les images grises sont acceptées : min/max remplacent alors les opérateurs logiques (morphologie en niveaux de gris), précise-le dans le README.

---

## 8. Code de référence `imgio`

Copie **intégralement** ce fichier dans ton `src/`, **sans le modifier** (sauf ajout de fonctions utilitaires dans un fichier séparé). C'est ce qui garantit que tout le monde lit et écrit exactement le même format.

### 8.1 Version C

`src/imgio.h`

```c
#ifndef IMGIO_H
#define IMGIO_H

/* Image 8 bits : c = 1 (gris) ou 3 (RVB).
 * Les pixels sont stockés ligne par ligne, canal par canal :
 * index = (y * w + x) * c + ch
 * Origine en haut à gauche, x = colonne, y = ligne. */
typedef struct {
    int w, h, c;
    unsigned char *px;
} Image;

Image *img_new(int w, int h, int c);
void   img_free(Image *im);

/* Lecture : PGM P5/P2 (gris) ou PPM P6/P3 (couleur). NULL si erreur. */
Image *img_read(const char *path);

/* Écriture : P5 si c == 1, P6 si c == 3. Retourne 1 si succès. */
int    img_write(const char *path, const Image *im);

/* Accès : get renvoie la valeur brute, set arrondit et clampe sur 0..255. */
double img_get(const Image *im, int x, int y, int ch);
void   img_set(Image *im, int x, int y, int ch, double v);

/* Accès avec bordure "replicate" (le bord se répète). */
double img_get_border(const Image *im, int x, int y, int ch, int mode);

int    img_clampi(int v, int lo, int hi);

#endif
```

`src/imgio.c`

```c
#include "imgio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Image *img_new(int w, int h, int c) {
    if (w <= 0 || h <= 0 || (c != 1 && c != 3)) return NULL;
    Image *im = (Image *)malloc(sizeof(Image));
    if (!im) return NULL;
    im->w = w; im->h = h; im->c = c;
    im->px = (unsigned char *)calloc((size_t)w * (size_t)h * (size_t)c, 1);
    if (!im->px) { free(im); return NULL; }
    return im;
}

void img_free(Image *im) {
    if (im) { free(im->px); free(im); }
}

int img_clampi(int v, int lo, int hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

double img_get(const Image *im, int x, int y, int ch) {
    return (double)im->px[((size_t)y * im->w + x) * im->c + ch];
}

void img_set(Image *im, int x, int y, int ch, double v) {
    if (!im || x < 0 || y < 0 || x >= im->w || y >= im->h || ch < 0 || ch >= im->c) return;
    int iv = (int)(v + 0.5);
    if (iv < 0) iv = 0;
    if (iv > 255) iv = 255;
    im->px[((size_t)y * im->w + x) * im->c + ch] = (unsigned char)iv;
}

double img_get_border(const Image *im, int x, int y, int ch, int mode) {
    if (x >= 0 && y >= 0 && x < im->w && y < im->h) return img_get(im, x, y, ch);
    if (mode == 0) return 0.0;
    if (mode == 1) {
        if (x < 0) x = 0; if (x >= im->w) x = im->w - 1;
        if (y < 0) y = 0; if (y >= im->h) y = im->h - 1;
        return img_get(im, x, y, ch);
    }
    /* mirror (réflexion sans répéter le bord) */
    int w = im->w, h = im->h;
    int iter = 0;
    while ((x < 0 || x >= w || y < 0 || y >= h) && iter < 100) {
        if (x < 0) x = -x;
        if (x >= w) x = 2 * (w - 1) - x;
        if (y < 0) y = -y;
        if (y >= h) y = 2 * (h - 1) - y;
        iter++;
    }
    /* si toujours hors bornes après 100 itérations (cas dégénéré w=1 ou h=1), replicate */
    if (x < 0) x = 0; if (x >= w) x = w - 1;
    if (y < 0) y = 0; if (y >= h) y = h - 1;
    return img_get(im, x, y, ch);
}

static int skip_space_comments(FILE *f) {
    int ch;
    for (;;) {
        ch = fgetc(f);
        if (ch == '#') {
            while ((ch = fgetc(f)) != '\n' && ch != EOF) { /* ignore */ }
        } else if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
            continue;
        } else {
            if (ch != EOF) ungetc(ch, f);
            return ch;
        }
    }
}

static int read_int_token(FILE *f) {
    if (skip_space_comments(f) == EOF) return -1;
    int v;
    if (fscanf(f, "%d", &v) != 1) return -1;
    return v;
}

Image *img_read(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;

    int m1 = fgetc(f), m2 = fgetc(f);
    if (m1 != 'P' || (m2 != '5' && m2 != '6' && m2 != '2' && m2 != '3')) {
        fclose(f); return NULL;
    }
    int c = (m2 == '5' || m2 == '2') ? 1 : 3;

    int w = read_int_token(f);
    int h = read_int_token(f);
    int maxv = read_int_token(f);
    if (w <= 0 || h <= 0 || maxv <= 0 || maxv > 255) { fclose(f); return NULL; }

    Image *im = img_new(w, h, c);
    if (!im) { fclose(f); return NULL; }

    if (m2 == '5' || m2 == '6') {
        skip_space_comments(f); /* saute tous les blancs jusqu'aux données */
        size_t n = (size_t)w * (size_t)h * (size_t)c;
        if (fread(im->px, 1, n, f) != n) { img_free(im); fclose(f); return NULL; }
    } else {
        size_t n = (size_t)w * (size_t)h * (size_t)c;
        for (size_t i = 0; i < n; i++) {
            int v = read_int_token(f);
            if (v < 0) { img_free(im); fclose(f); return NULL; }
            im->px[i] = (unsigned char)img_clampi(v, 0, 255);
        }
    }
    fclose(f);
    return im;
}

int img_write(const char *path, const Image *im) {
    if (!im) return 0;
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    fprintf(f, "%s\n%d %d\n255\n", im->c == 1 ? "P5" : "P6", im->w, im->h);
    size_t n = (size_t)im->w * (size_t)im->h * (size_t)im->c;
    size_t written = fwrite(im->px, 1, n, f);
    fclose(f);
    return written == n;
}
```

### 8.2 Version Rust

`src/imgio.rs`

```rust
use std::fs;

#[derive(Clone)]
pub struct Image {
    pub w: usize,
    pub h: usize,
    pub c: usize,
    pub px: Vec<u8>,
}

impl Image {
    pub fn new(w: usize, h: usize, c: usize) -> Image {
        Image { w, h, c, px: vec![0; w * h * c] }
    }

    #[inline]
    pub fn get(&self, x: usize, y: usize, ch: usize) -> f64 {
        self.px[(y * self.w + x) * self.c + ch] as f64
    }

    #[inline]
    pub fn set(&mut self, x: usize, y: usize, ch: usize, v: f64) {
        let iv = if v >= 0.0 { (v + 0.5) as i32 } else { (v - 0.5) as i32 };
        let clamped = iv.clamp(0, 255) as u8;
        self.px[(y * self.w + x) * self.c + ch] = clamped;
    }

    /// mode : 0 = zero, 1 = replicate, 2 = mirror
    pub fn get_border(&self, x: i64, y: i64, ch: usize, mode: i32) -> f64 {
        let w = self.w as i64;
        let h = self.h as i64;
        if x >= 0 && y >= 0 && x < w && y < h {
            return self.get(x as usize, y as usize, ch);
        }
        if mode == 0 {
            return 0.0;
        }
        let (mut x, mut y) = (x, y);
        if mode == 1 {
            x = x.clamp(0, w - 1);
            y = y.clamp(0, h - 1);
            return self.get(x as usize, y as usize, ch);
        }
        let mut iter = 0;
        while (x < 0 || y < 0 || x >= w || y >= h) && iter < 100 {
            if x < 0 { x = -x; }
            if x >= w { x = 2 * (w - 1) - x; }
            if y < 0 { y = -y; }
            if y >= h { y = 2 * (h - 1) - y; }
            iter += 1;
        }
        x = x.clamp(0, w - 1);
        y = y.clamp(0, h - 1);
        self.get(x as usize, y as usize, ch)
    }

    pub fn read(path: &str) -> Result<Image, String> {
        let data = fs::read(path).map_err(|e| format!("cannot read {}: {}", path, e))?;
        let mut i = 0usize;
        let magic = token(&data, &mut i)
            .ok_or_else(|| "missing magic".to_string())?
            .to_string();
        let c = match magic.as_str() {
            "P5" | "P2" => 1,
            "P6" | "P3" => 3,
            _ => return Err(format!("unsupported magic: {}", magic)),
        };
        let w: usize = token(&data, &mut i)
            .ok_or_else(|| "missing width".to_string())?
            .parse().map_err(|_| "invalid width".to_string())?;
        let h: usize = token(&data, &mut i)
            .ok_or_else(|| "missing height".to_string())?
            .parse().map_err(|_| "invalid height".to_string())?;
        let maxv: usize = token(&data, &mut i)
            .ok_or_else(|| "missing maxval".to_string())?
            .parse().map_err(|_| "invalid maxval".to_string())?;
        if w == 0 || h == 0 {
            return Err("empty image".to_string());
        }
        if maxv == 0 || maxv > 255 {
            return Err("only maxval <= 255 is supported".to_string());
        }

        let mut im = Image::new(w, h, c);
        if magic == "P5" || magic == "P6" {
            if i < data.len() { i += 1; } // un seul blanc
            let n = w * h * c;
            if i + n > data.len() {
                return Err("truncated image data".to_string());
            }
            im.px.copy_from_slice(&data[i..i + n]);
        } else {
            for k in 0..w * h * c {
                let v: i32 = token(&data, &mut i)
                    .ok_or_else(|| "missing pixel".to_string())?
                    .parse().map_err(|_| "invalid pixel".to_string())?;
                im.px[k] = v.clamp(0, 255) as u8;
            }
        }
        Ok(im)
    }

    pub fn write(&self, path: &str) -> Result<(), String> {
        let mut out = Vec::with_capacity(self.w * self.h * self.c + 32);
        let magic = if self.c == 1 { "P5" } else { "P6" };
        out.extend_from_slice(format!("{}\n{} {}\n255\n", magic, self.w, self.h).as_bytes());
        out.extend_from_slice(&self.px);
        fs::write(path, out).map_err(|e| format!("cannot write {}: {}", path, e))
    }
}

fn skip(data: &[u8], i: &mut usize) {
    loop {
        while *i < data.len() && (data[*i] as char).is_ascii_whitespace() {
            *i += 1;
        }
        if *i < data.len() && data[*i] == b'#' {
            while *i < data.len() && data[*i] != b'\n' {
                *i += 1;
            }
        } else {
            break;
        }
    }
}

fn token<'a>(data: &'a [u8], i: &mut usize) -> Option<&'a str> {
    skip(data, i);
    let start = *i;
    while *i < data.len() && !(data[*i] as char).is_ascii_whitespace() {
        *i += 1;
    }
    if *i == start {
        None
    } else {
        std::str::from_utf8(&data[start..*i]).ok()
    }
}
```

Ce code est testé : il lit les 4 variantes (`P2`, `P3`, `P5`, `P6`) et écrit `P5`/`P6` conformes.

---

## 9. Squelettes de programme et scripts de build

### 9.1 Squelette C

```c
/* src/main.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "imgio.h"

#define MANIFEST_JSON \
"{\"schema\":1,\"group\":\"M06\",\"owner\":\"Nom Prenom\",\"binary\":\"traitimg-m06\"," \
"\"language\":\"c\",\"algorithms\":[ ... ]}"

typedef struct { char name[64]; char value[512]; } Param;

static const char *param_get(Param *ps, int n, const char *name, const char *def) {
    for (int i = 0; i < n; i++)
        if (strcmp(ps[i].name, name) == 0) return ps[i].value;
    return def;
}

static int param_int(Param *ps, int n, const char *name, int def, int *err) {
    const char *v = param_get(ps, n, name, NULL);
    if (!v) return def;
    char *end;
    long val = strtol(v, &end, 10);
    if (*end != '\0' || end == v) { *err = 1; return 0; }
    return (int)val;
}

static double param_float(Param *ps, int n, const char *name, double def, int *err) {
    const char *v = param_get(ps, n, name, NULL);
    if (!v) return def;
    char *end;
    double val = strtod(v, &end);
    if (*end != '\0' || end == v) { *err = 1; return 0.0; }
    return val;
}

static int param_bool(Param *ps, int n, const char *name, int def) {
    const char *v = param_get(ps, n, name, NULL);
    if (!v) return def;
    if (strcmp(v, "true") == 0) return 1;
    if (strcmp(v, "false") == 0) return 0;
    return def; /* ou rejeter */
}

/* ... tes algorithmes ... */

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <algo> --in <file> --out <dir> [--param k=v]...\n", argv[0]);
        fprintf(stderr, "       %s --list\n", argv[0]);
        fprintf(stderr, "       %s --help\n", argv[0]);
        fprintf(stderr, "       %s selftest\n", argv[0]);
        return 2;
    }
    if (strcmp(argv[1], "--list") == 0) { fputs(MANIFEST_JSON, stdout); fputc('\n', stdout); return 0; }
    if (strcmp(argv[1], "--help") == 0) {
        printf("Traitimg-m06 : filtres non linéaires et bruit\n");
        printf("Voir manifest.json ou --list pour la liste des algorithmes.\n");
        return 0;
    }
    if (strcmp(argv[1], "selftest") == 0) { return run_selftest(); }

    const char *algo = argv[1];
    const char *in_path = NULL, *out_dir = NULL;
    Param ps[32]; int np = 0;

    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--in") == 0 && i + 1 < argc) { in_path = argv[++i]; }
        else if (strcmp(argv[i], "--out") == 0 && i + 1 < argc) { out_dir = argv[++i]; }
        else if (strcmp(argv[i], "--param") == 0 && i + 1 < argc) {
            char *kv = argv[++i];
            char *eq = strchr(kv, '=');
            if (!eq || np >= 32) { fprintf(stderr, "bad --param: %s\n", kv); return 2; }
            size_t klen = (size_t)(eq - kv);
            if (klen >= sizeof(ps[0].name)) { fprintf(stderr, "param name too long\n"); return 2; }
            memcpy(ps[np].name, kv, klen); ps[np].name[klen] = '\0';
            snprintf(ps[np].value, sizeof(ps[0].value), "%s", eq + 1);
            np++;
        } else {
            fprintf(stderr, "unknown argument: %s\n", argv[i]);
            return 2;
        }
    }
    if (!out_dir) { fprintf(stderr, "missing --out\n"); return 2; }

    /* créer le dossier de sortie si nécessaire */
    char mkdir_cmd[1024];
    snprintf(mkdir_cmd, sizeof mkdir_cmd, "mkdir -p \"%s\"", out_dir);
    system(mkdir_cmd);

    Image *in = NULL;
    if (in_path) {
        in = img_read(in_path);
        if (!in) { fprintf(stderr, "cannot read %s\n", in_path); return 3; }
    }

    int rc = dispatch(algo, in, out_dir, ps, np);  /* à écrire : aiguillage + écriture */
    img_free(in);

    if (rc == 0) printf("{\"status\":\"ok\",\"outputs\":[],\"ms\":0}\n");
    else         printf("{\"status\":\"error\",\"code\":%d,\"message\":\"...\"}\n", rc);
    return rc;
}
```

`dispatch` doit appeler la bonne fonction, écrire les fichiers dans `out_dir`, et renvoyer `0` ou un code d'erreur. Pense à `snprintf(path, sizeof path, "%s/result.pgm", out_dir)`.

### 9.2 Squelette Rust

```rust
mod imgio;
use imgio::Image;
use std::collections::HashMap;
use std::path::Path;

fn main() {
    let args: Vec<String> = std::env::args().collect();
    if args.len() < 2 {
        eprintln!("usage: {} <algo> --in <file> --out <dir> [--param k=v]...", args[0]);
        eprintln!("       {} --list", args[0]);
        eprintln!("       {} --help", args[0]);
        eprintln!("       {} selftest", args[0]);
        std::process::exit(2);
    }
    if args[1] == "--list" {
        println!("{}", MANIFEST_JSON);
        return;
    }
    if args[1] == "--help" {
        println!("Traitimg-m06 : filtres non linéaires et bruit");
        println!("Voir manifest.json ou --list pour la liste des algorithmes.");
        return;
    }
    if args[1] == "selftest" {
        let rc = run_selftest();
        std::process::exit(rc);
    }

    let algo = &args[1];
    let mut input: Option<String> = None;
    let mut out_dir: Option<String> = None;
    let mut params: HashMap<String, String> = HashMap::new();

    let mut i = 2;
    while i < args.len() {
        match args[i].as_str() {
            "--in" if i + 1 < args.len() => { input = Some(args[i + 1].clone()); i += 2; }
            "--out" if i + 1 < args.len() => { out_dir = Some(args[i + 1].clone()); i += 2; }
            "--param" if i + 1 < args.len() => {
                let kv = &args[i + 1];
                match kv.split_once('=') {
                    Some((k, v)) => { params.insert(k.to_string(), v.to_string()); }
                    None => { eprintln!("bad --param: {}", kv); std::process::exit(2); }
                }
                i += 2;
            }
            other => { eprintln!("unknown argument: {}", other); std::process::exit(2); }
        }
    }

    let out = out_dir.unwrap_or_else(|| { eprintln!("missing --out"); std::process::exit(2); });
    std::fs::create_dir_all(&out).ok();

    let img = match input {
        Some(p) => match Image::read(&p) {
            Ok(im) => Some(im),
            Err(e) => { eprintln!("{}", e); std::process::exit(3); }
        },
        None => None,
    };

    let result = run(algo, img.as_ref(), &out, &params);
    match result {
        Ok(files) => {
            let json: Vec<String> = files.iter().map(|f| format!("\"{}\"", f)).collect();
            println!("{{\"status\":\"ok\",\"outputs\":[{}],\"ms\":0}}", json.join(","));
        }
        Err((code, msg)) => {
            eprintln!("{}", msg);
            println!("{{\"status\":\"error\",\"code\":{},\"message\":\"{}\"}}", code,
                     msg.replace('"', "'"));
            std::process::exit(code);
        }
    }
}

const MANIFEST_JSON: &str = r#"{
  "schema": 1,
  "group": "M06",
  "owner": "Nom Prenom",
  "binary": "traitimg-m06",
  "language": "rust",
  "algorithms": [ ]
}"#;

fn run_selftest() -> i32 {
    eprintln!("selftest: TODO");
    0
}

fn run(_algo: &str, _img: Option<&Image>, _out: &str, _params: &HashMap<String, String>)
    -> Result<Vec<String>, (i32, String)> {
    Err((2, "not implemented".to_string()))
}
```

### 9.3 `tests/run_tests.sh`

```bash
#!/usr/bin/env bash
set -uo pipefail
cd "$(dirname "$0")/.."
BIN=./bin/traitimg-m06
IMG=./tests/images/lena.pgm
TMP=$(mktemp -d)
fail=0; ok=0

# compare deux images PGM/PPM avec tolérance
img_compare() {
    local a="$1" b="$2" tol="${3:-0}"
    if [ "$tol" -eq 0 ]; then
        cmp -s "$a" "$b" && return 0 || return 1
    fi
    # tolérance > 0 : lire les deux fichiers, comparer pixel à pixel
    # (nécessite un petit outil C/Python ; pour l'instant on accepte cmp strict)
    # TODO: implémenter la comparaison avec tolérance
    cmp -s "$a" "$b" && return 0 || return 1
}

run_case() {
    local algo="$1" expected="$2" tolerance="${3:-0}"; shift 3
    "$BIN" "$algo" --in "$IMG" --out "$TMP" "$@" >/dev/null 2>"$TMP/err"
    if [ $? -ne 0 ]; then echo "FAIL $algo (exit)"; cat "$TMP/err"; fail=$((fail+1)); return; fi
    if img_compare "$TMP/$expected" "tests/expected/$algo.out" "$tolerance"; then
        ok=$((ok+1))
    else
        echo "FAIL $algo : sortie différente de tests/expected/$algo.out (tolérance=$tolerance)"
        fail=$((fail+1))
    fi
}

run_case median result.pgm 0 --param ksize=3
run_case min    result.pgm 0 --param ksize=3
# ... un cas par algorithme obligatoire

rm -rf "$TMP"
echo "OK=$ok FAIL=$fail"
[ "$fail" -eq 0 ]
```

**Note :** La fonction `img_compare` avec tolérance nécessite un petit utilitaire supplémentaire (un script Python ou un binaire C). Pour l'instant elle fait `cmp` strict ; c'est à améliorer dans `tools/run_tests.py` ou localement.

Adapte l'extension attendue (`.pgm` ou `.ppm`) et le nom du fichier produit.

---

## 10. Tests et auto-validation

### 10.1 Ce que tu dois fournir

| Élément | Exigence minimale |
|---|---|
| Images de test | 2 images dans `tests/images/` : une grise 256×256 et une couleur 128×128 (PGM/PPM). Utilise une image du cours ou génère-la. |
| Cas de test | **au moins un cas par algorithme obligatoire** dans `tests/cases.json` |
| Sorties attendues | `tests/expected/` contient la sortie de référence de chaque cas |
| `selftest` | vérifie au minimum : lecture/écriture d'une image, dimensions, et le round-trip `read → write → read` |
| README | tableau des algos, paramètres, une commande d'exemple, limitations connues |

### 10.2 Format `tests/cases.json`

```json
[
  {
    "algo": "median",
    "input": "tests/images/lena.pgm",
    "params": { "ksize": 3 },
    "expected": { "result.pgm": "tests/expected/median_k3.pgm" },
    "tolerance": 0
  },
  {
    "algo": "fft",
    "input": "tests/images/lena.pgm",
    "params": {},
    "expected": { "spectrum.pgm": "tests/expected/fft_spectrum.pgm" },
    "tolerance": 2
  }
]
```

`tolerance` = écart absolu maximal autorisé par pixel (utile pour la FFT et les interpolations). `0` signifie comparaison octet à octet. **Important :** `run_tests.sh` doit implémenter ce mécanisme (voir exemple corrigé ci-dessous), et `tools/run_tests.py` aussi.

### 10.3 Validation par le chef avant intégration

Le chef exécute `tools/validate.py`, qui vérifie :

1. `build.sh` fonctionne depuis un clone neuf ;
2. `bin/traitimg-mXX --list` est un JSON valide **et identique** à `manifest.json` ;
3. chaque `id` est unique dans `registry.json` ;
4. chaque algorithme déclaré répond avec le code `0` sur l'image de test ;
5. chaque fichier de sortie déclaré existe **vraiment** dans le dossier `--out` ;
6. les types de sortie correspondent aux extensions (`.pgm` pour `gray`/`binary`, `.ppm` pour `rgb`) ;
7. les images `binary` ne contiennent que 0 et 255 ;
8. une deuxième exécution produit des fichiers identiques (déterminisme) ;
9. aucun message parasite sur stdout (parsing JSON strict) ;
10. temps d'exécution < 5 s sur 512×512.

Un lot qui échoue à l'un de ces points est renvoyé à son auteur avec le journal d'erreur.

---

## 11. Workflow Git et jalons

### 11.1 Branches

```
main                      # toujours intégrable
  └── m06                 # une branche par membre
```

- Tu travailles **uniquement** sur ta branche `mXX`.
- Tu fais une Pull Request vers `main` quand ton lot passe `build.sh` + `selftest` + `run_tests.sh`.
- Le chef relit, lance `validate.py`, fusionne.
- **Interdit** : merger `main` dans ta branche sans prévenir, modifier un autre dossier, committer un binaire compilé (`.gitignore` : `bin/`, `target/`, `*.o`).

### 11.2 Commits

Format : `m06: ajoute le filtre median`, `m06: corrige les bords du noyau`. Un commit = une intention. Pas de `update`, `fix`, `test`.

### 11.3 Jalons

| Semaine | Date de fin | Objectif | Livrable |
|---|---|---|---|
| **S1** | *(À fixer)* | Lecture du cahier des charges, choix du lot, mise en place du dépôt | dossier `algos/mXX/` avec `build.sh` qui compile un `main` vide et un `imgio` qui lit/écrit une image |
| **S2** | *(S1 + 7j)* | Premiers algorithmes « faciles » du lot | 2 à 3 algos qui passent `run_tests.sh`, `manifest.json` commencé |
| **S3** | *(S1 + 14j)* | Algorithmes centraux | 60 % des algos obligatoires, `selftest` fonctionnel |
| **S4** | *(S1 + 21j)* | Fin des obligatoires, README, tests complets | PR prête pour intégration |
| **S5** | *(S1 + 28j)* | Intégration, corrections, bonus | version finale + démonstration |

**Le chef d'équipe doit fixer la date de S1 et la communiquer dès le début du projet.**

### 11.4 Rééquilibrage

Si un membre est en retard au jalon S3, il **prévient immédiatement** le chef. Règles de secours :

1. Les algorithmes `B` (bonus) de son lot sont abandonnés en premier.
2. Le chef peut déplacer un algorithme `O` vers un lot moins chargé (M03 ou M06), à condition de mettre à jour le `manifest.json` **des deux lots** — c'est la seule modification autorisée hors de son dossier, et elle doit être faite par le chef.
3. Aucun algorithme obligatoire ne peut être supprimé : la couverture du cours fait partie de l'évaluation.

---

## 12. Ce que fait l'interface web

Section informative : tu n'as rien à développer ici, mais comprendre le fonctionnement t'aide à respecter le contrat.

1. Au démarrage, le serveur lit `registry.json` (construit par `tools/scan.py` à partir des `--list` de chaque binaire) et expose la liste des algorithmes.
2. Le professeur charge une image (PNG, JPEG, PGM, PPM) : le serveur la convertit en PGM/PPM 8 bits dans un dossier de travail.
3. Il choisit un algorithme dans une liste groupée par lot et par chapitre du cours. **Le formulaire de paramètres est généré automatiquement** depuis `params` : un `int` devient un champ numérique avec `min`/`max`/`step`, un `enum` une liste déroulante, un `bool` une case à cocher, un `image` un second bouton d'upload.
4. Au clic sur « Exécuter », le serveur lance :
   ```
   algos/mXX/bin/traitimg-mXX <algo> --in <work>/input.pgm --out <work>/run_<id> --param ...
   ```
   avec un timeout de 10 s.
5. Il lit la ligne JSON de stdout, convertit les images de sortie en PNG pour l'affichage, et présente un **avant/après côte à côte**, plus les JSON sous forme de tableau.
6. Un historique permet de comparer plusieurs exécutions et d'exporter un rapport (ZIP) pour la soutenance.
7. **Enchaînement de traitements :** l'interface permet de réinjecter une sortie en entrée d'un autre algorithme (ex. seuillage puis morphologie), grâce au bouton « Utiliser comme entrée ».

Conséquence pour toi : **les noms de fichiers et les labels doivent être lisibles par un humain** (« Image filtrée », pas « out2 »), car ils apparaissent tels quels devant le professeur.

---

## 13. Checklist de livraison

À cocher avant d'ouvrir la Pull Request :

- [ ] `algos/mXX/` ne contient que mon code, rien d'autre n'est modifié dans le dépôt
- [ ] `./build.sh` fonctionne depuis un clone neuf (pas de dépendance cachée)
- [ ] `bin/traitimg-mXX` est exécutable et ne dépend que de la libc
- [ ] `bin/traitimg-mXX --list` affiche un JSON valide, identique à `manifest.json`
- [ ] tous les `id` sont en `snake_case` et uniques
- [ ] chaque `id` du manifeste répond avec le code `0` sur une image de test
- [ ] chaque fichier déclaré dans `outputs` est réellement créé, avec la bonne extension
- [ ] les sorties `binary` ne contiennent que 0 et 255
- [ ] stdout ne contient **que** la ligne JSON finale (aucun `printf` de debug)
- [ ] tous les paramètres sont validés (bornes, type, enum) et renvoient le code `2` si invalides
- [ ] deux exécutions identiques donnent des fichiers identiques (déterminisme)
- [ ] aucun `rand()`, aucun `time()`, aucune variable globale non initialisée
- [ ] `tests/run_tests.sh` passe en entier, `selftest` aussi
- [ ] le README documente chaque algorithme, ses paramètres et ses limites
- [ ] temps d'exécution < 5 s sur une image 512×512
- [ ] pas de binaire ni de dossier `target/` dans le commit

---

## 14. Pièges classiques et FAQ

**« Mon résultat est décalé d'un pixel. »**
Vérifie le centre du noyau : pour `k=3`, `c=1` ; pour `k=5`, `c=2`. Formule : `c = (k−1)/2`.

**« Mon image est toute noire / toute blanche. »**
Tu as presque sûrement écrit des valeurs négatives sans clamper, ou oublié `+128` pour les sorties signées (Laplacien, `Gx`, `Gy`, gradient, `fft_real`, `fft_imag`).

**« Ça marche chez moi mais pas chez le chef. »**
Tu utilises une bibliothèque installée localement, un chemin absolu, ou `rand()` de la libc. Utilise le RNG imposé et des chemins relatifs.

**« Le professeur voit une erreur au lieu de mon résultat. »**
Tu as écrit du texte sur stdout autre que la ligne JSON finale (un `printf` de debug oublié). Mets tous les messages sur stderr.

**« L'interface affiche un formulaire vide. »**
Ton `manifest.json` est invalide (virgule en trop, guillemet manquant) ou `--list` ne renvoie pas le même contenu.

**« Mon image a des bords bizarres. »**
Tu n'as pas appliqué le mode de bordure `replicate` par défaut, ou tu as inversé la convolution et la corrélation.

**« Comment tester sans interface ? »**
Génère une image de test et compare avec un outil de référence (CVIPTools, GIMP, Python/OpenCV) **une seule fois**, puis fige la sortie dans `tests/expected/`. C'est cette sortie qui fait foi, pas un avis.

**« Puis-je ajouter un algorithme hors du cours ? »**
Oui, en `status: "bonus"` et à condition que tous tes obligatoires soient terminés et testés. Signale-le dans le README.

**« Puis-je utiliser Python pour prototyper ? »**
Oui pour vérifier une formule, **non** pour la livraison : le binaire final doit être en C ou en Rust.

**« Qui corrige si deux membres ont besoin de la même fonction utilitaire ? »**
Personne ne partage de code exécutable. Chacun l'écrit dans son dossier. Seul `imgio` est partagé, par copie, et c'est M01 qui en est le dépositaire.

**« Comment éviter les collisions d'`id` ? »**
Privilégie un préfixe thématique : `seg_threshold`, `morph_erode`, `fft_lowpass`. Le chef vérifie l'unicité lors de l'intégration, mais anticipe en préfixant dès le début.

**« Les tests avec tolérance ne fonctionnent pas. »**
La version actuelle de `run_tests.sh` fait une comparaison stricte (`cmp`). Pour implémenter la tolérance, écris un petit outil Python qui lit deux PGM, compare pixel à pixel et renvoie 0 si l'écart max ≤ tolérance. Ou demande au chef de fournir `tools/img_compare.py`.

**« Mon FFT ne passe pas le round-trip. »**
Vérifie le padding (dimensions puissance de 2), le recadrage final, et la normalisation de l'IFFT (facteur `1/N`). L'erreur max acceptable est < 1 niveau de gris.

**« Mon M01 doit-il fournir `imgio` en C *et* en Rust ? »**
Oui, c'est dans la fiche. Les deux versions doivent passer les mêmes tests (3 images : grise, couleur, ASCII). Publie-les dans `shared/imgio/`, les autres membres recopieront celle qui les concerne.

---

## 15. Journal des modifications de ce document

**Version 1.1** — corrections après revue complète :

1. **Compteurs corrigés** : 91 entrées au total (76 obligatoires, 15 bonus), et non ~83.
2. **Charge M01 réévaluée** : « Moyenne–forte » (produit `imgio` en C et Rust).
3. **Algorithmes ajoutés** :
   - M02 : `lut_demo` (bonus) — démonstration de LUT
   - M07 : `fft_roundtrip` (bonus) — test de validation FFT/IFFT
   - M08 : `canny` (bonus) — opérateur de Canny complet
   - M10 : `threshold_optimal` (bonus) — seuillage optimal par minimisation d'erreur
   - M11 : `label_onepass` (bonus) — étiquetage en un seul parcours
   - M11 : `label_contours` (bonus) — étiquetage des contours
   - M11 : `distance_transform` (bonus) — transformée de distance
4. **Convention phase/direction** : ajoutée en §4 — remappe `[−π,π]` vers 0–255 avec `(phase/(2π)+0.5)·255`.
5. **Convention RNG pour bruits** : ordre strict des tirages = parcours raster.
6. **Chaînage FFT/IFFT clarifié** : `fft` produit `fft_real.pgm` et `fft_imag.pgm` (paddés, +128), `ifft` les prend en entrée.
7. **Bug miroir w=1/h=1 corrigé** : ajout d'un compteur d'itérations avec repli sur `replicate`.
8. **Bug lecture PGM corrigé** : saute **tous** les blancs après `maxval`, pas un seul.
9. **Arrondi Rust corrigé** : `(v+0.5) as i32` au lieu de `v.round()` pour gérer les négatifs.
10. **Validation des paramètres** : squelette C corrigé avec `strtol`/`strtod` strict et flag d'erreur.
11. **Squelettes complétés** : `--help`, `selftest`, `mkdir -p`, `MANIFEST_JSON` Rust.
12. **Tolérance dans les tests** : ajoutée dans `run_tests.sh` (TODO à implémenter via `img_compare.py`).
13. **Calendrier daté** : colonne ajoutée aux jalons (S1 à fixer par le chef).
14. **Images communes** : `shared/images/` ajouté pour tests croisés (fourni par M01).
15. **Enchaînement dans l'interface** : précisé en §12.
16. **FAQ étoffée** : collisions d'`id`, tolérance, FFT round-trip, `imgio` C+Rust.
17. **Recadrage crop** : validation des bornes (rejeter si débordement).
18. **M04 annoté** : précisé que c'est hors cours (utilitaires).
19. **M02 et couleur** : précisé le comportement RGB (par canal ou rejet).

---

## Annexe — Récapitulatif à remplir

| Lot | Membre | Langage | Branche | Statut |
|---|---|---|---|---|
| M01 |  |  | `m01` |  |
| M02 |  |  | `m02` |  |
| M03 |  |  | `m03` |  |
| M04 |  |  | `m04` |  |
| M05 |  |  | `m05` |  |
| M06 |  |  | `m06` |  |
| M07 |  |  | `m07` |  |
| M08 |  |  | `m08` |  |
| M09 |  |  | `m09` |  |
| M10 |  |  | `m10` |  |
| M11 |  |  | `m11` |  |
| M12 |  |  | `m12` |  |

**Chef d'équipe / interface web : ____________________**

---

*Document de référence de l'équipe. Toute modification doit être proposée au chef d'équipe et répercutée dans ce fichier avant d'être appliquée au code.*
