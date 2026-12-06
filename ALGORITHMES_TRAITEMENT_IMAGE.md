# Liste des algorithmes de traitement d'image du cours

> Synthèse extraite des 7 supports du dossier [`cours/`](cours) : introduction, traitement de base, convolution, transformée de Fourier, contours, segmentation et images binaires.
> Le cours ne présente pas de code mais des **algorithmes mathématiques** (formules, masques de convolution, étapes de calcul). Chaque entrée ci-dessous indique ce que fait l'algorithme et, quand elle existe, la commande CVIPtools associée dans les diapositives.

---

## Table des matières

1. [Chapitre 1 — Introduction](#chapitre-1--introduction)
2. [Chapitre 2 — Traitement de base](#chapitre-2--traitement-de-base)
3. [Chapitre 3 — Convolution et filtrage spatial](#chapitre-3--convolution-et-filtrage-spatial)
4. [Chapitre 4 — Transformée de Fourier et filtrage fréquentiel](#chapitre-4--transformée-de-fourier-et-filtrage-fréquentiel)
5. [Chapitre 5 — Détection de contours](#chapitre-5--détection-de-contours)
6. [Chapitre 6 — Segmentation](#chapitre-6--segmentation)
7. [Chapitre 7 — Images binaires et morphologie](#chapitre-7--images-binaires-et-morphologie)
8. [Récapitulatif par catégorie](#récapitulatif-par-catégorie)

---

## Chapitre 1 — Introduction

Source : [`01-Introduction.pdf`](cours/01-Introduction.pdf)

Ce chapitre est essentiellement théorique (définition de l'image, capteurs, échantillonnage, formats). Il ne contient **aucun algorithme de traitement** à proprement parler, mais deux **opérations d'acquisition** qui conditionnent tout traitement ultérieur.

| Opération | Ce qu'elle fait |
|---|---|
| **Échantillonnage (spatial)** | Découpe le plan image en une grille de pixels : détermine la **résolution spatiale** `M × N`. Plus la grille est fine, plus les petits détails sont discernables. |
| **Quantification (tonale)** | Convertit la tension analogique continue du capteur en un nombre entier de niveaux : détermine la **résolution tonale** `K` bits, avec `L = 2^K` niveaux (ex. 8 bits → 256 niveaux). |
| **Numérisation (A/N)** | Résultat de l'échantillonnage + quantification : passage du signal continu `f(x,y)` à une matrice de nombres. |

> Formule du volume de données : `b = M × N × K` bits.
> Ces deux opérations sont les seules « transformations » du chapitre, elles ne modifient pas le contenu sémantique de l'image.

---

## Chapitre 2 — Traitement de base

Source : [`02-Traitement de base.pdf`](cours/02-Traitement%20de%20base.pdf)

Traitements **ponctuels** : chaque pixel de sortie ne dépend que du pixel d'entrée de même position.

### 2.1 Statistiques globales de l'image

| Algorithme / mesure | Ce qu'il fait |
|---|---|
| **Histogramme `H(k)`** | Compte le nombre de pixels ayant le niveau de gris `k` (ou une couleur donnée). Décrit la distribution des intensités et permet de visualiser la dynamique `[min, max]` de l'image. |
| **Luminance (brillance)** | Moyenne de tous les pixels de l'image. Deux images peuvent différer uniquement par ce paramètre. |
| **Contraste** | Mesuré soit par l'**écart-type** des niveaux de gris, soit par l'**écart max – min**. Quantifie l'étalement des intensités. |

### 2.2 Amélioration du contraste (transformations ponctuelles)

| Algorithme | Ce qu'il fait |
|---|---|
| **Transformation linéaire (étirement d'histogramme)** | Étire la dynamique `[min, max]` de l'image vers la plage complète `[0, 255]` : `I'(i,j) = 255 × (I(i,j) − min) / (max − min)`. Rend l'image plus contrastée en utilisant toute la plage disponible. |
| **Transformation linéaire avec saturation** | Variante où l'on ne conserve qu'une fenêtre utile `[Smin, Smax]` : les valeurs sous `Smin` sont forcées à 0, celles au-dessus de `Smax` à 255, et l'étirement linéaire s'applique entre les deux. Évite qu'une poignée de pixels extrêmes écrase tout le contraste. |
| **Transformation linéaire par morceaux** | Applique une fonction affine différente sur plusieurs intervalles de niveaux (courbe ad-hoc). Permet d'étirer sélectivement certaines plages (ex. les tons sombres) sans toucher aux autres. |
| **Transformation non-linéaire — correction gamma** | Applique une loi de puissance `I' = k · I^γ` (ou `n' = n^(1/γ)`). Corrige la non-linéarité des écrans (`γ_écran ∈ [1,3 ; 3,0]`) ou de l'œil (`γ_œil ≈ 1/2 à 1/3`). Éclaircit ou assombrit les tons moyens sans saturer les extrêmes. |
| **Égalisation d'histogramme** | Aplatit l'histogramme pour maximiser le contraste global. Étapes : (1) calcul de l'histogramme `h(i)` ; (2) normalisation `h_n(i) = h(i)/Nbp` ; (3) densité de probabilité cumulée `C(i) = Σ_{j=0..i} h_n(j)` ; (4) transformation `f'(x,y) = C(f(x,y)) × 255`. Donne le même résultat pour la même scène quel que soit son contraste initial. |
| **Égalisation locale d'histogramme** | Même principe mais appliqué dans une **fenêtre glissante** (ex. `7×7`) autour de chaque pixel. Fait ressortir des détails locaux que l'égalisation globale noie. |
| **Correction de dynamique (histogram stretch)** | Cas particulier d'étirement où l'on remappe `[min, max]` vers `[0, 255]`. Inefficace si l'histogramme occupe déjà toute la plage. |
| **LUT (Look-Up Table)** | Optimisation d'implémentation, pas un algorithme de traitement : on précalcule la transformation pour les 256 niveaux dans une table, puis on remplace `I'(i,j) = T(I(i,j))` par une simple lecture `LUT[I(i,j)]`. Évite de recalculer la formule pour chaque pixel. |

### 2.3 Opérations arithmétiques et logiques

| Algorithme | Ce qu'il fait |
|---|---|
| **ET logique (AND)** | Combine deux images binaires/masques pixel à pixel : un pixel reste à 1 seulement s'il vaut 1 dans les deux images. Sert à intersecter des masques. |
| **OU logique (OR)** | Combine deux images : un pixel vaut 1 s'il vaut 1 dans au moins une des deux. Sert à unir des masques. |
| **Addition d'images** | `R(x,y) = min(f(x,y) + g(x,y), 255)`. Moyenner `N` vues d'une même scène (somme puis division) **réduit le bruit** ; additionner une image à elle-même **augmente la luminance**. |
| **Soustraction d'images** | `S(x,y) = max(f(x,y) − g(x,y), 0)`. Met en évidence ce qui a changé entre deux prises : **détection de défauts** ou **détection de mouvement**. |
| **Multiplication par un ratio** | `S(x,y) = max(f(x,y) × ratio, 255)` (avec saturation). Ajuste **contraste** ou **luminosité** de façon multiplicative. |
| **Mélange pondéré** | `0,5·F(x,y) + 0,5·G(x,y)`. Superposition/fondu de deux images. |

### 2.4 Interpolation / changement d'échelle

| Algorithme | Ce qu'il fait |
|---|---|
| **Plus proche voisin** | Pour chaque pixel de l'image redimensionnée, recopie la valeur du pixel source le plus proche (duplication de lignes/colonnes en zoom). Le plus rapide, mais crée un effet de blocs (escaliers). |
| **Interpolation bilinéaire** | Calcule la valeur d'un point intermédiaire comme combinaison linéaire de ses **4 voisins** (en 2D), à partir de la moyenne des deux points encadrants sur chaque axe. Résultat plus lisse que le plus proche voisin, mais légèrement flou. |
| **Interpolation bicubique** | Utilise **16 voisins** et un polynôme cubique (ex. `y_{i+1/2} = (−x_{i−1} + 9x_i + 9x_{i+1} − x_{i+2})/16`). Meilleure qualité visuelle (moins de flou, moins d'escaliers) au prix d'un coût de calcul plus élevé. Nécessite des extrapolations aux bords. |

---

## Chapitre 3 — Convolution et filtrage spatial

Source : [`03-Convolution.pdf`](cours/03-Convolution.pdf)

Le chapitre distingue trois portées de transformation :

- **Ponctuelle** : `g(x₀,y₀) = T[f(x₀,y₀)]` — un pixel en entrée, un pixel en sortie.
- **Locale** : `g(x₀,y₀) = T[f(V)]` où `V` est le voisinage de `(x₀,y₀)` — c'est le cadre de la convolution.
- **Globale** : `g(x₀,y₀) = T[f(x,y)]` sur toute l'image — c'est le cadre de la transformée de Fourier.

### 3.1 Convolution discrète 2D

| Algorithme | Ce qu'il fait |
|---|---|
| **Convolution discrète `I' = I * K`** | Fait glisser un masque `K` (noyau, filtre, kernel, de taille impaire `3×3`, `5×5`, `7×7`…) sur l'image et remplace chaque pixel par la **somme des produits** entre les coefficients du masque et les pixels voisins : `I'(i,j) = Σ_u Σ_v I(i−u, j−v) · K(u,v)`. C'est le moteur générique de tout filtrage linéaire spatial. |
| **Normalisation du masque** | On divise le résultat de la convolution par la **somme des coefficients** du masque. Si cette somme vaut 1, la **luminance globale de l'image est préservée** (pas de sur-exposition ni de sous-exposition). |
| **Gestion des bords** | Trois stratégies proposées quand le masque dépasse l'image : (1) compléter par des **zéros** ; (2) faire une **convolution partielle** (n'utiliser que la portion du noyau qui reste dans l'image) ; (3) utiliser le **miroir** de l'image (`f(−x,y) = f(x,y)`). Aucune solution n'est parfaite. |
| **Séparation d'un filtre (filtre séparable)** | Un noyau 2D peut être décomposé en **produit de deux noyaux 1D** (ex. Sobel `[[1,2,1]]^T · [[−1,0,1]]`). Réduit le coût de `O(k²)` à `O(2k)` multiplications par pixel. |

### 3.2 Filtres passe-bas (lissage, réduction du bruit)

| Algorithme | Ce qu'il fait |
|---|---|
| **Filtre moyenneur** | Remplace chaque pixel par la **moyenne de ses voisins** (masque avec tous les coefficients égaux à `1/9` en `3×3`, `1/25` en `5×5`…). **Lisse** l'image, **réduit le bruit**, supprime les détails non importants, mais **floute les contours**. Plus le masque est grand, plus le flou est marqué. |
| **Filtre gaussien** | Masque dont les coefficients suivent une **gaussienne 2D** (ex. `1/98 × [1,2,3,2,1 ; 2,6,8,6,2 ; 3,8,10,8,3 ; …]`). Donne un **meilleur lissage** et une **meilleure réduction de bruit** que le moyenneur, tout en préservant mieux les structures, car il pondère davantage le pixel central et ses proches voisins. |
| **Filtre médian (non linéaire)** | Remplace le pixel par la **valeur médiane** de son voisinage `N×N` (ex. sur `{10,10,10,20,20,25,30,30,250}` → médiane 20, alors que la moyenne vaut 45). N'est **pas** un produit de convolution. Excellente arme contre le bruit **« poivre et sel »** : un pixel aberrant isolé est ignoré, contrairement au moyenneur qui le propage. |
| **Filtre min / max** | Remplace le pixel par le **minimum** ou le **maximum** de son voisinage. Le min élimine les pics blancs, le max les taches noires ; utilisés comme variantes de nettoyage comparées au médian. |

> Le chapitre classe les filtres en deux familles : **passe-bas** (atténuent le bruit et les détails, basses fréquences → lissage) et **passe-haut** (accentuent les détails et contours, hautes fréquences → accentuation/sharpening).

---

## Chapitre 4 — Transformée de Fourier et filtrage fréquentiel

Source : [`04-Transdormee de fourier.pdf`](cours/04-Transdormee%20de%20fourier.pdf)

Bascule du **domaine spatial** `(x, y)` vers le **domaine fréquentiel** `(u, v)` : les basses fréquences (proches du centre) représentent les zones homogènes, les hautes fréquences (loin du centre) les contours, changements brusques et bruit. La composante continue (fréquence zéro) est au centre et vaut la moyenne de l'image.

### 4.1 Transformée

| Algorithme | Ce qu'il fait |
|---|---|
| **Transformée de Fourier 2D (TF)** | Décompose l'image en somme de sinusoïdes 2D et produit deux images : **partie réelle** et **partie imaginaire**. Le **spectre** `|F(u,v)| = √(Re² + Im²)` est souvent affiché en `log(1 + |F(u,v)|)` pour rehausser les composantes faibles. |
| **FFT (Fast Fourier Transform)** | Algorithme rapide (référence : *Numerical Recipes*, chapitre 12) qui calcule la TF en `O(N log N)` au lieu de `O(N²)`. **Pré-traitement obligatoire** : compléter l'image par des zéros pour que ses dimensions soient des **puissances de 2**. |
| **Inversion des quadrants** | Déplace l'origine `(0,0)` du spectre au **centre** de l'image (par permutation des quatre quadrants), pour que les basses fréquences soient au milieu et les hautes sur les bords. |
| **FFT inverse (TF⁻¹)** | Reconstruit l'image spatiale à partir des parties réelle et imaginaire : c'est l'étape de retour après filtrage spectral. |
| **Spectre rehaussé** | Affichage `log(1 + |F(u,v)|)` : compression logarithmique de la dynamique pour rendre visibles les harmoniques de faible amplitude. |

### 4.2 Filtrage dans le domaine spectral

Principe : dans le domaine spatial le filtrage est une **convolution** ; dans le domaine fréquentiel c'est une **multiplication** (masquage) du spectre. La chaîne complète est `Image → FFT → filtrage spectral (multiplication) → FFT⁻¹ → Image filtrée`.

| Algorithme | Ce qu'il fait |
|---|---|
| **Filtrage passe-bas par FFT** | Met à **zéro les pixels éloignés du centre** du spectre (hautes fréquences) puis applique la FFT inverse. Résultat : image **lissée/floutée**. Les cercles de rayon croissant autour du centre retiennent 90 %, 95 %, 98 %, 99 %, 99,5 %, 99,9 % de l'information. |
| **Filtrage passe-haut par FFT** | Met à **zéro les pixels proches du centre** (basses fréquences) puis applique la FFT inverse. Résultat : les **contours et détails** ressortent sur fond neutre. |
| **Filtre coupe-bande (Notch)** | Met à zéro des **points précis** du spectre correspondant à un bruit périodique (ex. moiré, interférences). Sert à **éliminer un bruit structuré** sans dégrader le reste de l'image. |
| **Rehaussement de contraste spectral** | Additionne l'image originale et son image filtrée passe-haut (accentuation des contours). Le même principe d'addition vaut aussi dans le domaine spatial. Peut être combiné à une égalisation d'histogramme. |

> Remarque du cours : pour les filtres fréquentiels **non multiplicatifs**, on ne peut pas obtenir le même résultat par convolution dans le domaine spatial.

---

## Chapitre 5 — Détection de contours

Source : [`05-Contours1.pdf`](cours/05-Contours1.pdf)

Un contour est une **variation brusque d'intensité**. Principe fondamental : un contour correspond aux **maxima de la première dérivée** et aux **passages par zéro de la seconde dérivée**.

### 5.1 Dérivée discrète

| Algorithme | Ce qu'il fait |
|---|---|
| **Dérivée discrète 1D** | `ΔI/Δx = (I(x+Δx) − I(x)) / Δx`, approchée par les masques `[−1, 1]` ou `[−1, 0, 1]`. Base de tous les opérateurs de gradient. |
| **Seuillage du gradient** | Un pixel est déclaré « contour » si `|f'(x)| > Seuil`. Le choix du seuil `S` contrôle la densité de contours (ex. Sobel sans seuil, puis `S = 25`, puis `S = 60`). |

### 5.2 Opérateurs de gradient (première dérivée)

Tous calculent deux dérivées directionnelles `Gx` et `Gy`, puis la **norme** `|G| = √(Gx² + Gy²) ≈ |Gx| + |Gy|` et la **direction** `θ = arctan(Gy/Gx)`.

| Algorithme | Ce qu'il fait |
|---|---|
| **Filtre de Roberts** | Plus ancienne approximation (1965) de la première dérivée, avec **2 masques `2×2`** : `[[1,0],[0,−1]]` et `[[0,−1],[1,0]]`. Très rapide et très localisé, mais **très sensible au bruit** (pas de lissage préalable). |
| **Filtre de Prewitt** | **Lissage moyenneur + dérivée** : `Gx = [[−1,0,1],[−1,0,1],[−1,0,1]]` = `[[1],[1],[1]] * [−1,0,1]`, et symétriquement pour `Gy`. Détecte les contours avec moins de sensibilité au bruit que Roberts. |
| **Filtre de Sobel** | **Lissage gaussien + dérivée** : `Gx = [[−1,0,1],[−2,0,2],[−1,0,1]]` = `[[1],[2],[1]] * [−1,0,1]`, et symétriquement pour `Gy`. Pondère davantage le voisin central : meilleure robustesse au bruit que Prewitt, c'est l'opérateur de référence du cours. |
| **Filtre isotrope** | Variante de gradient citée dans les exemples comparatifs (Sobel, Roberts, Prewitt, isotrope) : réponse identique quelle que soit l'orientation du contour. |

Gradient / contours : `∂f/∂x` isole les **contours verticaux**, `∂f/∂y` les **contours horizontaux**, et la **norme** combine les deux.

### 5.3 Opérateurs de seconde dérivée

| Algorithme | Ce qu'il fait |
|---|---|
| **Laplacien** | `∇²I = ∂²I/∂x² + ∂²I/∂y²`. Un seul masque de convolution, **symétrique en rotation** : `[[0,1,0],[1,−4,1],[0,1,0]]` (connexité 4) ou `[[1,1,1],[1,−8,1],[1,1,1]]` (connexité 8). Détecte les contours par **passage par zéro** de la réponse ; plus fin que le gradient mais **plus sensible au bruit**. |

### 5.4 Approche globale

| Algorithme | Ce qu'il fait |
|---|---|
| **Transformée de Hough** | Détecte des **droites complètes** (contours continus) et non des pixels isolés. Chaque point `(xᵢ, yᵢ)` de l'image vote dans un **espace paramétrique** `(a,b)` pour toutes les droites `b = −xᵢ·a + yᵢ` qui le contiennent ; les **pics d'accumulation** désignent les droites réelles. Problème : `b → ∞` pour une droite verticale, d'où la **représentation polaire** `ρ = x·cos θ + y·sin θ`. Le calcul commence par un gradient (Sobel, Prewitt, Canny…). |

---

## Chapitre 6 — Segmentation

Source : [`06-Segmentation.pdf`](cours/06-Segmentation.pdf)

La segmentation **découpe l'image en régions et/ou contours** correspondant aux objets. Deux familles : approches **régions** (zones homogènes) et approches **contours** (discontinuités) — duales, car un contour fermé équivaut à une région.

### 6.1 Seuillage

| Algorithme | Ce qu'il fait |
|---|---|
| **Seuillage simple (2 classes)** | `g(x,y) = 1 si f(x,y) ≥ T, sinon 0`. Produit une **image binaire**. C'est une approche **pixel**, pas région ni contour : elle ignore la composante spatiale. |
| **Multi-seuils** | `n` seuils séparent l'image en `n+1` classes : `valeur = 0` si `< T₁`, `1` si `T₁ ≤ valeur < T₂`, …, `n` si `≥ T_n`. Gère les histogrammes multi-modaux, mais il faut choisir le **nombre** de seuils et leurs **valeurs**. |
| **Seuillage global** | Un **seuil unique** pour toute l'image. Universel, temps réel, simple, efficace sur histogrammes multi-modaux — mais échoue en cas d'**éclairage non uniforme** et peut produire des faux éléments. |
| **Choix manuel du seuil** | Valeur obtenue par tests, ou moyenne des tons de gris, ou médiane entre ton max et ton min, ou valeur équilibrant les deux sections de l'histogramme. |
| **Seuillage optimal (minimisation de l'erreur)** | Suppose des **modèles de distribution** (gaussiennes) pour l'arrière-plan et l'objet ; on choisit le seuil `T` qui **minimise la probabilité d'erreur de classification** (surfaces `E₁` et `E₂` sous les deux courbes). |
| **Algorithme d'Otsu** | Seuillage **global automatique**. On balaie **tous les seuils `T` possibles** ; pour chacun on calcule moyennes `μ₁, μ₂` et variances `σ₁², σ₂²` des deux classes, puis la **variance intra-classes** `σ_w² = P₁·σ₁² + P₂·σ₂²`. Le seuil optimal est celui qui **minimise `σ_w²`** (classes bien regroupées et séparées). |
| **Méthode de Kittler** | Autre méthode globale automatique de détermination du seuil à partir de l'histogramme ; chaque méthode donnant un seuil différent, il faut tester selon l'application. |
| **Seuillage local / adaptatif** | Découpe l'image en **sous-images** et applique à chacune son **propre seuil**. Une sous-image n'est traitée que si sa **variance dépasse un seuil** (ex. `variance < 100` → inutile de segmenter). Résout le problème de l'éclairage non uniforme. |

### 6.2 Classification non supervisée

| Algorithme | Ce qu'il fait |
|---|---|
| **k-moyennes (k-means)** | Partitionne les pixels en `k` groupes (clusters), `k` étant fixé a priori. Quatre étapes : (1) partition initiale en `k` sous-ensembles non vides ; (2) calcul du **centre** de chaque groupe (= moyenne de ses pixels) ; (3) affectation de chaque pixel au groupe dont le centre est **le plus proche** ; (4) retour à l'étape 2 jusqu'à stabilisation des groupes. En image, s'applique sur l'**intensité (gris)** ou sur la **couleur** (ex. 11 groupes). |

### 6.3 Segmentation en régions

| Algorithme | Ce qu'il fait |
|---|---|
| **Division–fusion (split-and-merge)** | **Division (split)** : on divise récursivement tout bloc **non homogène** (prédicat : variance, max–min…) en **4 sous-blocs**, en stockant la hiérarchie dans un **quadtree** ; on poursuit tant qu'il reste des feuilles non homogènes. **Fusion (merge)** : on regroupe les blocs **adjacents** représentant des régions homogènes selon un prédicat. Produit des régions **connexes**. |
| **Croissance de régions (region growing)** | On part de **germes** (seeds, amorces, semences) choisis manuellement ou automatiquement (en évitant les zones de fort gradient), puis on **étend** chaque région en y ajoutant les pixels voisins qui satisfont un **critère d'homogénéité** (variance faible, niveau de gris dans un seuil…). La région « grandit » à partir de son germe ; peut utiliser **plusieurs germes** simultanément. |

> Le cours insiste : aucune méthode n'est universelle ; tous ces algorithmes ont des **paramètres** (seuil constant ou relatif, prédicat fixe/dynamique, critère sur gris/couleur/gradient/moyenne/variance) qu'il faut régler au cas par cas.

---

## Chapitre 7 — Images binaires et morphologie

Source : [`07-Images_binaires.pdf`](cours/07-Images_binaires.pdf)

Outils de **post-segmentation** : nettoyage, étiquetage et mesure des objets binaires.

### 7.1 Connexité, distances et codage

| Algorithme | Ce qu'il fait |
|---|---|
| **Connexité-4 / connexité-8** | Deux pixels sont connexes-4 si `q ∈ N₄(p)` (4 voisins directs), connexes-8 si `q ∈ N₈(p)` (8 voisins, diagonales incluses). Convention du cours : on utilise en général la **connexité-8 pour les régions** et la **connexité-4 pour les contours** (ou l'inverse), pour éviter les ambiguïtés de voisinage. |
| **Distance D₄ (Manhattan)** | `D₄(p,q) = |x−s| + |y−t|`. Les points à distance ≤ 2 forment un **diamant** centré sur le pixel. |
| **Distance D₈ (échiquier)** | `D₈(p,q) = max(|x−s|, |y−t|)`. Les points à distance ≤ 2 forment un **carré** centré sur le pixel. |
| **Codage de Freeman** | Code la **direction des contours** par un chiffre de 0 à 7 (connexité 8 : `3 2 1 / 4 x 0 / 5 6 7`) ou de 0 à 3 (connexité 4, peu utilisé). On parcourt le contour depuis un pixel de départ, dans le sens horaire, en enregistrant la direction de chaque pas : c'est une **chaîne de contour** compacte. |

### 7.2 Étiquetage des composantes connexes

| Algorithme | Ce qu'il fait |
|---|---|
| **Étiquetage en deux parcours** | Donne un **numéro unique** à chaque région/objet connexe. **1ᵉʳ parcours** (haut→bas, gauche→droite) : chaque pixel de région reçoit soit la **plus petite étiquette** de ses voisins **haut et gauche**, soit une **nouvelle étiquette**. **2ᵉ parcours** (sens inverse) : chaque pixel reçoit la plus petite étiquette parmi la sienne et celles de ses voisins **bas et droite** ; on répète jusqu'à stabilité (une région en spirale peut nécessiter plus de deux parcours). |
| **Étiquetage en un seul parcours** | Variante utilisant une **table d'équivalence d'étiquettes**, mise à jour récursivement lorsque deux étiquettes « se rencontrent » : une seule passe suffit alors. |
| **Étiquetage des contours** | Même algorithme mais en **8-connexité** (on examine 4 voisins au lieu de 2) ; il faut ensuite **supprimer les pixels redondants (non-maxima)** pour ramener le contour à une épaisseur d'**un seul pixel**. |

### 7.3 Fermeture des contours

| Algorithme | Ce qu'il fait |
|---|---|
| **Suivi du meilleur chemin dans le gradient** | Les méthodes de gradient produisent des contours troués. Au bout d'un contour, on cherche le **chemin** permettant de rejoindre une autre extrémité, en suivant le **gradient le plus fort**, via un **graphe de chemins possibles**, en privilégiant les chemins **les plus courts** ou **les plus forts**. |
| **Seuillage par hystérésis** | Utilise **deux seuils** : un **seuil haut** (certitude d'être contour) et un **seuil bas** (minimum pour être contour). (1) On seuille avec le seuil haut ; (2) on **ajoute les contours connectés** dépassant le seuil bas. Reconstruit des contours continus sans accepter de bruit isolé. C'est le principe de l'opérateur de **Canny**. |

### 7.4 Morphologie mathématique

Principe : un **élément structurant** `B` (connexité-4 en croix, connexité-8 en carré, ou forme quelconque) « glisse » sur les bords de l'objet `A` et transforme les pixels sur son passage.

| Algorithme | Ce qu'il fait |
|---|---|
| **Érosion** | Si **un seul** pixel de l'élément structurant tombe sur du fond (0), le pixel central devient fond. **Rétrécit** les objets, supprime les petits objets et les détails fins, sépare des objets faiblement connectés. |
| **Dilatation** | Si **au moins un** pixel du masque appartient à l'objet (> 0), le pixel central devient objet. **Grossit** les objets, remplit les petits trous, reconnecte des objets proches — avec un risque de **fusion** d'objets voisins. |
| **Ouverture** | **Érosion puis dilatation**. Supprime les petits objets et les pointes fines (bruit) tout en **conservant la taille globale** des objets restants. |
| **Fermeture** | **Dilatation puis érosion**. **Bouche les trous** et les fissures internes aux objets, lisse les bords, sans grossir durablement les objets. |
| **Gradient interne** | `Image originale − Image érodée` → **contour intérieur** de l'objet. |
| **Gradient externe** | `Image dilatée − Image originale` → **contour extérieur** de l'objet. |
| **Gradient morphologique** | `Image dilatée − Image érodée` → contour **épais** (bande recouvrant les deux côtés de la frontière). |

> L'**élément structurant** (4-voisins vs 8-voisins, symétrique ou non) change radicalement le résultat : c'est le paramètre clé de tous les opérateurs morphologiques.

---

## Récapitulatif par catégorie

| Catégorie | Algorithmes | Chapitre |
|---|---|---|
| **Acquisition** | Échantillonnage, quantification, conversion A/N | 1 |
| **Statistiques** | Histogramme, luminance (moyenne), contraste (écart-type, max−min) | 2 |
| **Rehaussement ponctuel** | Transformation linéaire, avec saturation, par morceaux, gamma, égalisation globale et locale, correction de dynamique, LUT | 2 |
| **Arithmétique / logique** | AND, OR, addition, soustraction, multiplication par ratio, mélange pondéré | 2 |
| **Interpolation** | Plus proche voisin, bilinéaire, bicubique | 2 |
| **Filtrage spatial linéaire** | Convolution discrète, filtre moyenneur, filtre gaussien | 3 |
| **Filtrage spatial non linéaire** | Filtre médian, filtre min, filtre max | 3 |
| **Fréquentiel** | TF 2D, FFT, inversion des quadrants, FFT inverse, spectre rehaussé, passe-bas, passe-haut, coupe-bande Notch, rehaussement spectral | 4 |
| **Contours — 1ʳᵉ dérivée** | Dérivée discrète, Roberts, Prewitt, Sobel, filtre isotrope, seuillage du gradient, norme et direction du gradient | 5 |
| **Contours — 2ᵈᵉ dérivée** | Laplacien (masques 4 et 8 voisins), passage par zéro | 5 |
| **Contours — global** | Transformée de Hough (cartésienne et polaire) | 5 |
| **Segmentation — pixel** | Seuillage simple, multi-seuils, global, local/adaptatif, optimal, Otsu, Kittler | 6 |
| **Segmentation — clustering** | k-moyennes (intensité ou couleur) | 6 |
| **Segmentation — régions** | Division–fusion (split-and-merge, quadtree), croissance de régions (mono/multi-germes) | 6 |
| **Binaire — topologie** | Connexité-4/8, D₄, D₈, codage de Freeman | 7 |
| **Binaire — étiquetage** | Composantes connexes (2 parcours), 1 parcours + table d'équivalence, étiquetage des contours | 7 |
| **Binaire — fermeture** | Suivi du meilleur chemin, seuillage par hystérésis (Canny) | 7 |
| **Morphologie** | Érosion, dilatation, ouverture, fermeture, gradient interne, externe, morphologique | 7 |

**Total : environ 60 algorithmes / opérateurs distincts**, répartis sur 7 chapitres. Les algorithmes les plus détaillés (formules et étapes complètes) sont l'**égalisation d'histogramme**, la **convolution**, la **FFT et le filtrage spectral**, les opérateurs de **Sobel/Prewitt/Roberts/Laplacien/Hough**, l'**algorithme d'Otsu**, les **k-moyennes**, le **split-and-merge**, la **croissance de régions**, l'**étiquetage en deux parcours** et les **opérateurs morphologiques**.
