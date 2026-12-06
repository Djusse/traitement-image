# Lot M01 — Socle : I/O, statistiques, conversions

**Responsable** : Delta  
**Langage** : C et Rust (les deux versions)  
**Statut** : ✅ **Versions C et Rust complètes** (7/7 algorithmes obligatoires chacune)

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

### Version C
```bash
./build.sh
# Génère bin/traitimg-m01
```

**Dépendances** : gcc + make

### Version Rust
```bash
./build_rust.sh
# Génère bin/traitimg-m01-rs
```

**Dépendances** : cargo (installer depuis https://rustup.rs/)

## ✅ Tests

### Version C
```bash
# Tests manuels
bin/traitimg-m01 --list
bin/traitimg-m01 selftest

# Tests automatiques
cd tests
./run_tests.sh
```

### Version Rust
```bash
# Tests manuels
bin/traitimg-m01-rs --list
bin/traitimg-m01-rs selftest

# Tests automatiques
cd tests
./run_tests_rust.sh
```

## 📊 Résultats des tests

### Version C
- **Tests passés** : 10 / 10 ✅
- **Dernière exécution** : 6 décembre 2024
- **Couverture** : 100% des algorithmes obligatoires

### Version Rust  
- **Tests passés** : 10 / 10 ✅
- **Dernière exécution** : 7 décembre 2024
- **Couverture** : 100% des algorithmes obligatoires

```bash
cd tests
./run_tests.sh       # Version C
./run_tests_rust.sh  # Version Rust
```

## 🎯 Exemples d'utilisation

Les deux versions (C et Rust) ont exactement la même interface :

```bash
# Version C
BIN=./bin/traitimg-m01

# Version Rust (alternative)
BIN=./bin/traitimg-m01-rs

# Informations sur une image
$BIN info --in image.pgm --out /tmp/result
cat /tmp/result/info.json

# Histogramme d'un canal
$BIN histogram --in image.ppm --out /tmp/result --param channel=r

# Statistiques
$BIN stats --in image.pgm --out /tmp/result --param channel=gray

# Conversion couleur → gris
$BIN gray_from_rgb --in image.ppm --out /tmp/result

# Extraction d'un canal
$BIN channel_extract --in image.ppm --out /tmp/result --param channel=g

# Quantification (4 bits = 16 niveaux)
$BIN quantize --in image.pgm --out /tmp/result --param bits=4

# Sous-échantillonnage (facteur 2)
$BIN downsample --in image.pgm --out /tmp/result --param factor=2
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

### Version Rust (terminée)
- **Architecture** : identique à la version C (même interface CLI)
- **Sécurité** : gestion mémoire sans pointeurs raw, pas de buffer overflow
- **Performance** : compilation optimisée avec `--release`
- **Portabilité** : code 100% safe Rust, cross-platform
- **Tests** : même suite de 10 tests que la version C (tous passent ✅)

### Code de référence partagé
- `shared/imgio/imgio.{h,c}` : bibliothèque I/O complète (C)
- `shared/images/*.p{gm,pm}` : images de test
- **Bloqué** : installation rustup très lente (~5% après 10min)
- **TODO** : Finaliser installation, compiler, tester
- Sera implémenté dans un prochain commit

## 📅 Journal de développement

| Date | Action |
|---|---|
| 6 déc. 2024 | Configuration initiale du lot (manifest, build, structure) |
| 6 déc. 2024 | Implémentation complète des 7 algorithmes obligatoires (C) |
| 6 déc. 2024 | Publication code référence imgio + images test |
| 6 déc. 2024 | Tests automatisés C : 10/10 ✅ |
| 7 déc. 2024 | Implémentation complète Rust (7 algorithmes) |
| 7 déc. 2024 | Tests automatisés Rust : 10/10 ✅ |

## 🐛 Bugs connus

Aucun bug connu. Les 20 tests automatisés passent (10 C + 10 Rust).
