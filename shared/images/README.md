# Images de test communes

Images utilisées par tous les membres pour les tests croisés.

## 📸 Contenu (fourni par M01)

| Fichier | Taille | Contenu |
|---|---|---|
| `scene_gray.pgm` | 256×256, gris | dégradé, disque, rectangle et damier |
| `scene_color.ppm` | 128×128, couleur | dégradé bicolore, disque et bande |
| `scene_ascii.pgm` | 32×32, gris, ASCII (`P2`) | même scène, pour tester la lecture ASCII |
| `test_gray.pgm` | 8×8, gris | dégradé diagonal |
| `test_color.ppm` | 4×4, couleur | rampe rouge et verte |

Les deux scènes tiennent le rôle de `lena.pgm` et `peppers.ppm` cités dans le
cahier des charges. Elles sont synthétiques, donc libres de droits et
reproductibles : `python3 algos/m01/tests/gen_cases.py --shared`.

## 🎯 Utilisation

```bash
# Depuis algos/mXX/
IMG=../../shared/images/scene_gray.pgm
bin/traitimg-m06 median --in "$IMG" --out /tmp/out --param ksize=3
```

## 📝 Responsable

**Membre M01** : fournit ces images lors du jalon S1.
