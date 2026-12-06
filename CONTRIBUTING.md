# Guide de contribution

## 🎯 Principe fondamental

**Chaque membre travaille UNIQUEMENT dans son dossier `algos/mXX/`**

Aucune modification en dehors de ce dossier n'est acceptée (sauf exception validée par le chef d'équipe).

## 📋 Workflow

### 1. Récupérer le projet

```bash
git clone <url-du-depot>
cd traitement-image
git checkout -b mXX  # Remplace XX par ton numéro (01-12)
```

### 2. Configuration initiale

```bash
cd algos/mXX
cp ../TEMPLATE_README.md README.md
cp ../TEMPLATE_manifest.json manifest.json
cp ../TEMPLATE_build.sh build.sh
chmod +x build.sh
mkdir -p src tests/images tests/expected
```

### 3. Copier le code de référence

```bash
# Version C
cp ../../shared/imgio/imgio.h src/
cp ../../shared/imgio/imgio.c src/

# OU version Rust
cp ../../shared/imgio/imgio.rs src/
```

### 4. Développer

```bash
# Édite tes fichiers dans src/
# Compile régulièrement
./build.sh

# Teste après chaque algorithme
bin/traitimg-mXX --list
bin/traitimg-mXX selftest
```

### 5. Commiter régulièrement

```bash
git add algos/mXX/
git commit -m "mXX: implémentation de [algo_name]"
git push origin mXX
```

**Convention de messages** :
- `mXX: ajoute [algo]` pour un nouvel algorithme
- `mXX: corrige [bug]` pour une correction
- `mXX: améliore [algo]` pour une optimisation
- `mXX: tests pour [algo]` pour l'ajout de tests

### 6. Pull Request

Quand tous tes algorithmes obligatoires sont terminés et testés :

```bash
git push origin mXX
```

Puis ouvre une Pull Request sur GitHub :
- **Titre** : `[MXX] Lot complet : [nom du lot]`
- **Description** :
  ```
  - ✅ X/Y algorithmes obligatoires
  - ✅ build.sh fonctionnel
  - ✅ selftest passé
  - ✅ tests/run_tests.sh passé
  - ✅ manifest.json validé
  - ✅ README.md à jour
  ```

## ✅ Checklist avant PR

- [ ] `./build.sh` compile sans erreur
- [ ] `bin/traitimg-mXX --list` affiche un JSON valide
- [ ] `bin/traitimg-mXX selftest` retourne 0
- [ ] `tests/run_tests.sh` passe tous les tests
- [ ] `manifest.json` est identique à `--list`
- [ ] Pas de `printf` de debug sur stdout
- [ ] README.md est à jour
- [ ] Aucune modification en dehors de `algos/mXX/`

## 🚫 Interdictions strictes

1. ❌ Ne touche pas aux dossiers d'autres membres
2. ❌ Ne touche pas à `app/`
3. ❌ Ne touche pas à `tools/` (sauf demande du chef)
4. ❌ Ne touche pas à `shared/imgio/` (copie-le localement)
5. ❌ Ne touche pas à `registry.json`
6. ❌ Ne commite pas de binaires (`bin/`, `*.o`, `target/`)
7. ❌ Ne commite pas de fichiers temporaires

## 🤝 Communication

- **Questions générales** : _[canal Discord/Slack]_
- **Questions sur le contrat** : chef d'équipe
- **Bug dans imgio** : signale à M01
- **Conflit de numérotation d'algo** : signale immédiatement

## 🆘 En cas de problème

### Mon build ne marche pas
```bash
# Vérifie que tu as les outils
gcc --version    # ou cargo --version
make --version
```

### Mon test échoue
```bash
# Compare manuellement
bin/traitimg-mXX algo --in test.pgm --out /tmp/o
# Ouvre les images avec GIMP ou affiche le diff
```

### Git me refuse le push
```bash
# Tu es peut-être sur main au lieu de ta branche
git branch
# Si tu es sur main, crée ta branche maintenant
git checkout -b mXX
```

### Je veux abandonner des modifications
```bash
# Annuler les modifications non commitées
git restore algos/mXX/

# Annuler le dernier commit (mais garder les modifications)
git reset HEAD~1
```

## 📅 Jalons rappel

| Deadline | Objectif |
|----------|----------|
| S1 | Build + imgio opérationnel |
| S2 | 2-3 premiers algos testés |
| S3 | 60% obligatoires + selftest |
| S4 | Pull Request prête |
| S5 | Intégration finale |

## 🏆 Bonnes pratiques

- ✅ Commite souvent (au moins une fois par jour de travail)
- ✅ Teste après chaque algorithme
- ✅ Écris des messages de commit clairs
- ✅ Documente tes choix dans le README
- ✅ Signale rapidement si tu prends du retard
- ✅ Aide tes camarades (sans toucher à leur code)
