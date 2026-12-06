# Projet de Traitement d'Image

Projet universitaire de traitement d'image en équipe de 12 membres.

## 📚 Documentation

- **[CAHIER_DES_CHARGES_12_MEMBRES.md](CAHIER_DES_CHARGES_12_MEMBRES.md)** : Document principal à lire en entier avant de commencer
- **[ALGORITHMES_TRAITEMENT_IMAGE.md](ALGORITHMES_TRAITEMENT_IMAGE.md)** : Synthèse complète des algorithmes du cours

## 🏗️ Structure du projet

```
traitement-image/
├── algos/           # 12 lots d'algorithmes (un par membre)
│   ├── m01/         # Socle : I/O, statistiques
│   ├── m02/         # Transformations ponctuelles
│   ├── m03/         # Arithmétique et logique
│   ├── m04/         # Géométrie et interpolation
│   ├── m05/         # Convolution et filtres linéaires
│   ├── m06/         # Filtres non linéaires et bruit
│   ├── m07/         # Transformée de Fourier
│   ├── m08/         # Contours : dérivées premières
│   ├── m09/         # Contours : dérivées secondes et Hough
│   ├── m10/         # Segmentation par seuillage
│   ├── m11/         # Segmentation en régions
│   └── m12/         # Morphologie mathématique
├── app/             # Interface web (chef d'équipe)
├── shared/          # Ressources communes
│   ├── imgio/       # Code de référence lecture/écriture PGM/PPM
│   └── images/      # Images de test communes
├── tools/           # Scripts d'intégration et validation
└── cours/           # PDF du cours
```

## 🚀 Démarrage rapide

### 1. Clone le dépôt
```bash
git clone <url-du-depot>
cd traitement-image
```

### 2. Choisis ton lot
Consulte le tableau de répartition dans [CAHIER_DES_CHARGES_12_MEMBRES.md](CAHIER_DES_CHARGES_12_MEMBRES.md#annexe--récapitulatif-à-remplir)

### 3. Crée ta branche
```bash
git checkout -b mXX  # Remplace XX par ton numéro de lot (01-12)
```

### 4. Lis le cahier des charges
**Obligatoire** : lire en entier [CAHIER_DES_CHARGES_12_MEMBRES.md](CAHIER_DES_CHARGES_12_MEMBRES.md) avant d'écrire du code.

### 5. Commence à coder
Structure minimale de ton dossier `algos/mXX/` :
```
algos/mXX/
├── manifest.json          # Descripteur des algorithmes
├── README.md              # Documentation de ton lot
├── build.sh               # Script de compilation
├── bin/traitimg-mXX       # Binaire final (généré)
├── src/                   # Ton code source
└── tests/                 # Tests et images de référence
```

## 📋 Règles d'or

1. **Tu ne modifies QUE ton dossier** `algos/mXX/`
2. **Aucune dépendance externe** (pas de libpng, OpenCV, etc.)
3. **C ou Rust uniquement** (pas de Python pour la livraison)
4. **Respect strict du contrat** (section 3 du cahier des charges)
5. **Tests obligatoires** avant chaque Pull Request

## 🔄 Workflow Git

```bash
# Développe sur ta branche
git checkout mXX
git add algos/mXX/
git commit -m "mXX: description claire"
git push origin mXX

# Ouvre une Pull Request quand ton lot est prêt
# Le chef d'équipe validera et fusionnera
```

## 📅 Jalons

| Semaine | Objectif | Livrable |
|---------|----------|----------|
| S1 | Setup | `build.sh` fonctionnel, `imgio` opérationnel |
| S2 | Premiers algos | 2-3 algorithmes testés |
| S3 | Algorithmes centraux | 60% des obligatoires + `selftest` |
| S4 | Finalisation | Tous les obligatoires + tests complets |
| S5 | Intégration | Version finale + démonstration |

## 🛠️ Outils de validation

```bash
# Compiler ton lot
cd algos/mXX
./build.sh

# Lancer les tests
./tests/run_tests.sh

# Vérifier le manifest
bin/traitimg-mXX --list | jq .

# Auto-tests
bin/traitimg-mXX selftest
```

## 📞 Contact

- **Chef d'équipe** : _[À remplir]_
- **Canal de communication** : _[À remplir]_

## 📄 Licence

Projet académique - Université _[À remplir]_ - 2024/2025
