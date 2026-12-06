# Lot M01 — Socle : I/O, statistiques, conversions

**Responsable** : Delta  
**Langage** : C et Rust (les deux versions)  
**Statut** : En cours

## 📋 Algorithmes

| ID | Priorité | Description | Statut |
|---|---|---|---|
| `info` | O | Métadonnées de l'image | ❌ |
| `histogram` | O | Histogramme 256 bins | ❌ |
| `stats` | O | Statistiques globales | ❌ |
| `gray_from_rgb` | O | Conversion RGB → gris | ❌ |
| `channel_extract` | O | Extraction canal R/G/B | ❌ |
| `quantize` | O | Réduction de niveaux | ❌ |
| `downsample` | O | Sous-échantillonnage | ❌ |

**Légende** : O = Obligatoire, B = Bonus, ✅ = Terminé et testé, 🚧 = En cours, ❌ = Pas commencé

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

- Tests passés : X / Y
- Dernière exécution : [date]

## 🎯 Exemples d'utilisation

```bash
# Exemple 1
bin/traitimg-mXX algo_1 --in image.pgm --out /tmp/out

# Exemple 2
bin/traitimg-mXX algo_2 --in image.pgm --out /tmp/out --param ksize=5
```

## ⚠️ Limitations connues

- _[Liste les limitations, cas non gérés, etc.]_

## 📝 Notes d'implémentation

- _[Choix techniques, optimisations, références utilisées]_

## 📅 Journal de développement

| Date | Action |
|---|---|
| _[Date]_ | Initialisation du lot |
| _[Date]_ | Algo 1 terminé |
| _[Date]_ | Tous les obligatoires terminés |

## 🐛 Bugs connus

- _[Liste des bugs à corriger]_
