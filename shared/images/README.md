# Images de test communes

Images utilisées par tous les membres pour les tests croisés.

## 📸 Contenu (fourni par M01)

- `lena.pgm` : 256×256, niveaux de gris (image de référence)
- `peppers.ppm` : 128×128, couleur RGB

## 🎯 Utilisation

Ces images sont utilisées dans tous les `tests/run_tests.sh` pour garantir que les algorithmes produisent des résultats cohérents entre membres.

```bash
# Exemple dans ton script de test
IMG=../../shared/images/lena.pgm
bin/traitimg-m06 median --in "$IMG" --out /tmp/out --param ksize=3
```

## 📝 Responsable

**Membre M01** : fournit ces images lors du jalon S1.
