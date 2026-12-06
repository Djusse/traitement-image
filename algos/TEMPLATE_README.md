# Lot MXX — [Nom du lot]

**Responsable** : _[Ton nom]_  
**Langage** : _[C / Rust]_  
**Statut** : _[En cours / Prêt pour intégration / Intégré]_

## 📋 Algorithmes

| ID | Priorité | Description | Statut |
|---|---|---|---|
| `algo_1` | O | Description courte | ✅ / 🚧 / ❌ |
| `algo_2` | O | Description courte | ✅ / 🚧 / ❌ |
| `algo_3` | B | Description courte | ✅ / 🚧 / ❌ |

**Légende** : O = Obligatoire, B = Bonus, ✅ = Terminé et testé, 🚧 = En cours, ❌ = Pas commencé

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
