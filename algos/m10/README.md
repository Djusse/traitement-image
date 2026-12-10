# Lot M10 — Segmentation par seuillage et k-moyennes

**Responsable** : Charles-Henry  
**Langage** : C (gcc + libm, aucune autre dépendance)  
**Statut** : ✅ Prêt pour intégration — 6/6 algorithmes obligatoires + 1 bonus

## 📋 Algorithmes

| ID | Priorité | Description | Statut |
|---|---|---|---|
| `threshold` | O | Seuillage global simple : `≥ T` → 255, sinon 0 | ✅ |
| `threshold_multi` | O | `n` seuils croissants → `n+1` classes étalées sur 0–255 | ✅ |
| `otsu` | O | Seuil automatique minimisant la variance intra-classes | ✅ |
| `isodata` | O | Seuil automatique itératif `T = (μ1+μ2)/2` | ✅ |
| `threshold_adaptive` | O | Seuillage local (`mean`, `bradley`, `niblack`) en fenêtre `w×w` | ✅ |
| `kmeans` | O | k-moyennes sur l'intensité ou la couleur (k-means++) | ✅ |
| `threshold_optimal` | B | Deux gaussiennes ajustées (EM) + minimisation de l'erreur | ✅ |

**Légende** : O = Obligatoire, B = Bonus.

## 🏗️ Build

```bash
./build.sh            # génère bin/traitimg-m10
```

`src/imgio.{h,c}` est la copie **non modifiée** de `shared/imgio/` (cahier des charges §5.3).
Les warnings `-Wmisleading-indentation` affichés à la compilation viennent de ce fichier de référence.

## ✅ Tests

```bash
bin/traitimg-m10 --list        # identique à manifest.json (octet pour octet)
bin/traitimg-m10 selftest      # 22 vérifications (I/O, Otsu, isodata, optimal, k-means, RNG)
tests/run_tests.sh             # selftest + --list + 15 cas + codes d'erreur + déterminisme
python3 tests/reference_check.py   # recalcul indépendant en Python (outil de dev, 12 contrôles)
```

Résultats : `run_tests.sh` 16/16, `tools/validate.py algos/m10` 11/11, `tools/run_tests.py --only m10` 15/15.
Les sorties de `tests/expected/` ont été figées **après** vérification croisée par `reference_check.py`
(autre formulation d'Otsu — variance inter-classes —, fenêtres adaptatives calculées par force brute,
k-means++ réécrit à partir du RNG imposé).

Images de test (`tests/images/`, régénérables avec `tests/create_test_images.py`) :
`test_gray_256.pgm` (256×256, éclairage non uniforme + bruit), `test_color_128.ppm` (128×128),
plus deux images minuscules pour les cas limites.

## 🎯 Exemples

```bash
bin/traitimg-m10 threshold --in img.pgm --out /tmp/o --param threshold=100
bin/traitimg-m10 threshold_multi --in img.pgm --out /tmp/o --param thresholds=60,100,160
bin/traitimg-m10 otsu --in img.pgm --out /tmp/o
bin/traitimg-m10 isodata --in img.pgm --out /tmp/o --param max_iter=50
bin/traitimg-m10 threshold_adaptive --in img.pgm --out /tmp/o --param method=niblack --param window=25 --param k=-0.2
bin/traitimg-m10 kmeans --in img.ppm --out /tmp/o --param k=5 --param space=rgb --param seed=42
```

## 📐 Paramètres et sorties

| Algo | Paramètres (défaut) | Sorties |
|---|---|---|
| `threshold` | `threshold` int 0–255 (128) | `result.pgm` (binaire) |
| `threshold_multi` | `thresholds` string (`85,170`) — entiers 0–255 **strictement croissants** | `result.pgm` (gris) |
| `otsu` | — | `result.pgm` (binaire), `threshold.json` |
| `isodata` | `max_iter` int 1–10000 (100) | `result.pgm` (binaire), `threshold.json` |
| `threshold_optimal` | — | `result.pgm` (binaire), `threshold.json` |
| `threshold_adaptive` | `method` enum `mean,bradley,niblack` (`mean`) ; `window` int impair 3–101 (15) ; `offset` float −255…255 (10) ; `k` float −5…5 (−0.2) ; `t` float 0–1 (0.15) | `result.pgm` (binaire) |
| `kmeans` | `k` int 2–16 (3) ; `space` enum `gray,rgb` (`gray`) ; `max_iter` int 1–10000 (100) ; `seed` int ≥ 0 (1234) | `result.pgm` **ou** `result.ppm` (si `space=rgb`), `centers.json` |

Tout paramètre hors bornes, de mauvais type ou d'enum inconnu est rejeté avec le **code 2** et un message sur stderr
(rien n'est corrigé silencieusement). Un nom de paramètre inconnu est ignoré avec un avertissement sur stderr.
Entrée illisible → code 3 ; `kmeans` en `space=rgb` sur image grise, ou `k` > nombre de pixels → code 4.

## 🧮 Choix d'implémentation

- **Entrée** : `P2/P3/P5/P6`. Une image couleur est convertie en gris (BT.601, arrondi `(int)(v+0.5)`) pour tous les algorithmes, sauf `kmeans` avec `space=rgb`.
- **Convention de seuil** : un pixel est blanc (255) si `valeur ≥ T`, pour tous les algorithmes. Otsu balaie `T = 1…255` (classe 1 = `[0, T−1]`, classe 2 = `[T, 255]`) ; son `T` vaut donc le seuil « OpenCV » + 1.
- **`otsu`** : minimise `σw² = P1·σ1² + P2·σ2²` (calcul exact par sommes entières), égalité → plus petit `T`. `sigma_within` est en niveaux². Image constante : `T = 0` (tout blanc).
- **`isodata`** : `T0` = moyenne, classes `v < T` / `v ≥ T`, arrêt quand `|ΔT| < 1`. `threshold` est `T` arrondi, `threshold_exact` la valeur non arrondie, `iterations` le nombre de mises à jour.
- **`threshold_optimal`** : les deux gaussiennes (fond sombre / objet clair) sont ajustées par EM sur l'histogramme, initialisées par la partition isodata (σ ≥ 1). `T` minimise `P(err) = P1·E1 + P2·E2` (correction de continuité −0,5). Distinct d'Otsu et de Kittler.
- **`threshold_multi`** : classe d'un pixel = nombre de seuils `≤` sa valeur ; sortie = `round(classe·255/n)`.
- **`threshold_adaptive`** : fenêtre `w×w` **complète en tout pixel** (bordure `replicate`), moyenne et écart-type de population via images intégrales (O(1) par pixel, exact). `mean` : `T = moyenne + offset` ; `bradley` : `T = moyenne·(1−t)` ; `niblack` : `T = moyenne + k·σ`. Le paramètre `t` (Bradley) est un ajout au cahier des charges, avec valeur par défaut, car la formule du cours n'en nomme pas la valeur.
- **`kmeans`** : initialisation **k-means++** avec le xorshift32 imposé (graine 0 → 1234), 1ᵉʳ centre = `⌊u·N⌋`, centres suivants tirés ∝ D² en parcours raster. Affectation au centre le plus proche (égalité → plus petit indice), centre = moyenne du groupe, **cluster vide → centre conservé**. Arrêt quand les étiquettes ne bougent plus ou à `max_iter` (`converged` l'indique). `centers.json` : `centers` dans l'ordre d'initialisation, `counts`, `iterations`, `converged`.
- Déterminisme : deux exécutions donnent des fichiers identiques à l'octet près (aucun `rand()`, aucun `time()`).

## ⏱️ Performances (512×512)

| Cas | Temps |
|---|---|
| `kmeans` gris, k=16 | ≈ 60 ms |
| `kmeans` rgb, k=16 (pire cas, bruit pur) | ≈ 1,4 s |
| `threshold_adaptive`, fenêtre 101 | ≈ 6 ms |
| autres | < 5 ms |

## ⚠️ Limitations connues

- **`imgio` de référence (hors lot)** : après `maxval`, `img_read` saute *tous* les blancs, y compris des octets de données valant 9, 10, 13 ou 32 s'ils sont les premiers pixels d'un fichier binaire `P5/P6`. Une telle image est lue décalée ou refusée (code 3). À signaler à M01 / au chef ; la copie n'est volontairement pas modifiée ici.
- `kmeans` en `space=rgb` écrit `result.ppm` (et non `result.pgm`) : le manifeste ne déclare que `result.pgm` (cas par défaut), la ligne JSON de stdout liste le fichier réellement produit.
- `threshold_optimal` suppose un histogramme bimodal ; sur une image quasi unimodale le seuil n'a pas de sens statistique.
- Images couleur : seuillages calculés sur le gris, jamais par canal.

## 📅 Journal de développement

| Date | Action |
|---|---|
| 2026-12-10 | Lot M10 complet : 6 obligatoires + `threshold_optimal`, tests, manifeste, README |
