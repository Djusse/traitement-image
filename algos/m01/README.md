# Lot M01 — Socle : I/O, statistiques, conversions

**Responsable** : Delta  
**Langage** : C et Rust (les deux versions)  
**Statut** : ✅ **Version C complète** (7/7 algorithmes obligatoires) | 🚧 **Version Rust en cours**

## 📋 Algorithmes

| ID | Priorité | Description | Statut |
|---|---|---|---|
| `info` | O | Métadonnées de l'image | ✅ |
| `histogram` | O | Histogramme 256 bins | ✅ |
| `stats` | O | Statistiques globales | ✅ |
| `gray_from_rgb` | O | Conversion RGB → gris | ✅ |
| `channel_extract` | O | Extraction canal R/G/B | ✅ |
| `quantize` | O | Réduction de niveaux | ✅ |
| `downsample` | O | Sous-échantillonnage | ✅ |

**Légende** : O = Obligatoire, B = Bonus, ✅ = Terminé et testé, 🚧 = En cours, ❌ = Pas commencé

**Note importante** : M01 fournit le code de référence `imgio.{h,c}` disponible dans `shared/imgio/`.

**Note importante** : M01 doit aussi fournir le code de référence `imgio` en C et Rust.

## 🏗️ Build

```bash
./build.sh
# Génère bin/traitimg-mXX
```

**Dépendances** : gcc + make (ou cargo pour Rust)

## ✅ Tests

```bash
# Tests manuels
bin/traitimg-mXX --list
bin/traitimg-mXX selftest

# Tests automatiques
cd tests
./run_tests.sh
```

## 📊 Résultats des tests

- **Tests passés** : 10 / 10 ✅
- **Dernière exécution** : 6 décembre 2024
- **Couverture** : 100% des algorithmes obligatoires

```bash
cd tests
./run_tests.sh
```

## 🎯 Exemples d'utilisation

```bash
# Informations sur une image
./bin/traitimg-m01 info --in image.pgm --out /tmp/result
cat /tmp/result/info.json

# Histogramme d'un canal
./bin/traitimg-m01 histogram --in image.ppm --out /tmp/result --param channel=r

# Statistiques
./bin/traitimg-m01 stats --in image.pgm --out /tmp/result --param channel=gray

# Conversion couleur → gris
./bin/traitimg-m01 gray_from_rgb --in image.ppm --out /tmp/result

# Extraction d'un canal
./bin/traitimg-m01 channel_extract --in image.ppm --out /tmp/result --param channel=g

# Quantification (4 bits = 16 niveaux)
./bin/traitimg-m01 quantize --in image.pgm --out /tmp/result --param bits=4

# Sous-échantillonnage (facteur 2)
./bin/traitimg-m01 downsample --in image.pgm --out /tmp/result --param factor=2
```

## ⚠️ Limitations connues

- **Médiane** : tri O(n²) peut être lent sur très grandes images (>4K)
- **Formats** : seuls PGM/PPM sont supportés (pas de PNG, JPEG, etc.)
- **Profondeur** : uniquement 8 bits par canal (0-255)
- **Mémoire** : images chargées entièrement en RAM

## 📝 Notes d'implémentation

### Version C (terminée)
- **Formats supportés** : PGM/PPM P2, P3, P5, P6
- **Conversion RGB→Gris** : formule BT.601 (0.299R + 0.587G + 0.114B)
- **Gestion des bords** : modes zero-padding, replicate, mirror dans `imgio.c`
- **Tri médiane** : tri simple O(n²) pour clarté (acceptable pour images usuelles)
- **Manifest** : JSON embarqué dans le binaire (pas de fichier externe)

### Code de référence partagé
- `shared/imgio/imgio.{h,c}` : bibliothèque I/O complète
- `shared/images/*.p{gm,pm}` : images de test

### Version Rust (en cours d'installation)
- Structure Cargo créée dans `rust/`
- Code source `imgio.rs` et `main.rs` prêts
- **Bloqué** : installation rustup très lente (~5% après 10min)
- **TODO** : Finaliser installation, compiler, tester
- Sera implémenté dans un prochain commit

## 📅 Journal de développement

| Date | Action |
|---|---|
| 6 déc. 2024 | Configuration initiale du lot (manifest, build, structure) |
| 6 déc. 2024 | Implémentation complète des 7 algorithmes obligatoires (C) |
| 6 déc. 2024 | Publication code référence imgio + images test |
| 6 déc. 2024 | Tests automatisés : 10/10 ✅ |

## 🐛 Bugs connus

Aucun bug connu pour l'instant. Les 10 tests automatisés passent.
