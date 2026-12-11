# M04 — Géométrie et interpolation

**Responsable :** Nom Prénom  
**Langage :** C  
**Binaire :** `bin/traitimg-m04`

---

## Algorithmes

### Obligatoires

| id | Description | Paramètres | Sortie |
|----|-------------|------------|--------|
| `resize_nearest` | Redimensionnement plus proche voisin | `scale` float ∈ [0.1, 8.0], défaut 2.0 | `result.pgm` |
| `resize_bilinear` | Interpolation bilinéaire (4 voisins) | `scale` float ∈ [0.1, 8.0], défaut 2.0 | `result.pgm` |
| `resize_bicubic` | Interpolation bicubique (16 voisins, noyau de Keys a=−0.5) | `scale` float ∈ [0.1, 8.0], défaut 2.0 | `result.pgm` |
| `flip` | Miroir horizontal/vertical | `axis` enum `h\|v\|both`, défaut `h` | `result.pgm` |
| `rotate90` | Rotation multiple de 90° (sens horaire) | `quarter` int ∈ [0, 3], défaut 1 | `result.pgm` |
| `crop` | Recadrage rectangulaire | `x`, `y`, `width`, `height` int | `result.pgm` |

### Bonus

| id | Description | Paramètres | Sortie |
|----|-------------|------------|--------|
| `rotate` | Rotation libre autour du centre, interpolation bilinéaire | `angle` float ∈ [−360, 360], `fill` int ∈ [0, 255] | `result.pgm` |

---

## Exemples d'utilisation

```bash
# Zoom ×2 plus proche voisin
bin/traitimg-m04 resize_nearest --in image.pgm --out /tmp/out --param scale=2.0

# Zoom ×2 bilinéaire
bin/traitimg-m04 resize_bilinear --in image.pgm --out /tmp/out --param scale=2.0

# Zoom ×2 bicubique
bin/traitimg-m04 resize_bicubic --in image.pgm --out /tmp/out --param scale=2.0

# Réduction à 50%
bin/traitimg-m04 resize_nearest --in image.pgm --out /tmp/out --param scale=0.5

# Miroir horizontal
bin/traitimg-m04 flip --in image.pgm --out /tmp/out --param axis=h

# Rotation 90° horaire
bin/traitimg-m04 rotate90 --in image.pgm --out /tmp/out --param quarter=1

# Recadrage 64×64 à partir de (10, 10)
bin/traitimg-m04 crop --in image.pgm --out /tmp/out \
    --param x=10 --param y=10 --param width=64 --param height=64

# Rotation libre 45° (bonus)
bin/traitimg-m04 rotate --in image.pgm --out /tmp/out --param angle=45.0 --param fill=0

# Afficher le manifest
bin/traitimg-m04 --list

# Selftest
bin/traitimg-m04 selftest
```

---

## Compilation

```bash
./build.sh
```

Prérequis : `gcc` et `make` uniquement. Aucune bibliothèque tierce.

---

## Tests

```bash
# Copier une image de test grise dans tests/images/test_gray.pgm, puis :
./tests/run_tests.sh
```

Au premier lancement, les images de référence sont générées automatiquement dans `tests/expected/`.  
Les relances suivantes comparent les sorties à ces références.

---

## Détails d'implémentation

### Dimensions de sortie

```
new_w = max(1, round(w × scale))
new_h = max(1, round(h × scale))
```

### Interpolation bilinéaire

Coordonnée source `(fx, fy) = (x/scale, y/scale)`. Les quatre voisins entourant ce point sont pondérés par les distances fractionnaires `dx`, `dy`.

### Interpolation bicubique

Noyau de Keys avec `a = −0.5` :

```
w(t) = (a+2)|t|³ − (a+3)|t|² + 1       pour |t| < 1
w(t) = a|t|³ − 5a|t|² + 8a|t| − 4a     pour 1 ≤ |t| < 2
w(t) = 0                                 sinon
```

Bordure gérée par replicate (clamp des indices source).

### Rotation libre

Rétroprojection : pour chaque pixel de sortie `(x, y)`, on calcule la coordonnée source par rotation inverse, puis on interpole bilinéairement. Pixels hors image → valeur `fill`.

### crop

Si `x + width > w` ou `y + height > h` → rejet avec le code retour 2 (pas de clamp implicite).

---

## Limitations connues

- Les algorithmes de redimensionnement n'acceptent que des images PGM/PPM 8 bits (maxval ≤ 255).
- `rotate` conserve les dimensions de l'image d'entrée (pas de canvas agrandi) ; les coins peuvent être coupés pour de grands angles.
- `resize_bicubic` peut produire de légères sur/sous-shoots (valeurs hors [0, 255] clampées à l'écriture) : c'est le comportement attendu du noyau de Keys.
