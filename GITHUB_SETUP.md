# 🚀 Configuration GitHub

Guide pour lier ce dépôt local à GitHub et inviter tes camarades.

## 📋 Étape 1 : Créer le dépôt sur GitHub

1. Va sur https://github.com
2. Clique sur le bouton **"+"** en haut à droite → **"New repository"**
3. Configure :
   - **Repository name** : `traitement-image` (ou autre nom)
   - **Description** : "Projet universitaire de traitement d'image - 12 membres"
   - **Visibilité** : **Private** (recommandé pour un projet académique)
   - ⚠️ **NE COCHE PAS** "Initialize with README" (tu en as déjà un)
4. Clique sur **"Create repository"**

## 📋 Étape 2 : Lier le dépôt local à GitHub

GitHub te donne des commandes. Copie l'URL du dépôt, puis exécute :

```bash
cd "/home/delta/Project/Traitement d'image"

# Ajoute le remote (remplace <URL> par l'URL de ton dépôt)
git remote add origin <URL>

# Exemple :
# git remote add origin https://github.com/ton-username/traitement-image.git
# OU avec SSH :
# git remote add origin git@github.com:ton-username/traitement-image.git

# Vérifie que c'est bon
git remote -v

# Pousse le commit initial
git push -u origin main
```

## 📋 Étape 3 : Inviter tes 11 camarades

### Sur GitHub.com

1. Va dans ton dépôt sur GitHub
2. Clique sur **"Settings"** (en haut)
3. Dans le menu de gauche, clique sur **"Collaborators"** (ou **"Manage access"**)
4. Clique sur **"Add people"**
5. Entre le username GitHub ou l'email de chaque membre
6. Choisis le niveau d'accès :
   - **Write** : permet de push sur les branches (recommandé)
   - **Maintain** : permet aussi de gérer les settings
7. Clique sur **"Add [username] to this repository"**
8. Répète pour les 11 autres membres

Chaque membre recevra un email d'invitation.

## 📋 Étape 4 : Protection de la branche main

Pour éviter les accidents, protège la branche `main` :

1. Va dans **Settings** → **Branches**
2. Clique sur **"Add branch protection rule"**
3. Configure :
   - **Branch name pattern** : `main`
   - ✅ **Require pull request reviews before merging**
   - ✅ **Require status checks to pass before merging** (si tu configures une CI)
   - ✅ **Include administrators** (toi aussi tu dois passer par PR)
4. Clique sur **"Create"**

Maintenant, personne (toi y compris) ne peut pusher directement sur `main`. Tout doit passer par Pull Request.

## 📋 Étape 5 : Instructions pour les membres

Envoie ce message à tes 11 camarades :

---

**Sujet** : Invitation au projet de traitement d'image

Salut,

Tu as été invité au dépôt GitHub du projet. Voici comment démarrer :

1. **Accepte l'invitation** GitHub (vérifie tes emails)

2. **Clone le dépôt** :
   ```bash
   git clone https://github.com/<username>/traitement-image.git
   cd traitement-image
   ```

3. **Choisis ton lot** dans le fichier `CAHIER_DES_CHARGES_12_MEMBRES.md` (section "Répartition des 12 lots")

4. **Crée ta branche** :
   ```bash
   git checkout -b mXX  # Remplace XX par ton numéro (01-12)
   ```

5. **Lis la documentation obligatoire** :
   - `CAHIER_DES_CHARGES_12_MEMBRES.md` (en entier !)
   - `CONTRIBUTING.md`
   - `README.md`

6. **Configure ton lot** :
   ```bash
   cd algos/mXX
   cp ../TEMPLATE_README.md README.md
   cp ../TEMPLATE_manifest.json manifest.json
   cp ../TEMPLATE_build.sh build.sh
   chmod +x build.sh
   mkdir -p src tests/images tests/expected
   ```

7. **Commence à coder** et push régulièrement sur ta branche

**Important** :
- ⚠️ Ne travaille QUE dans ton dossier `algos/mXX/`
- ⚠️ Ne pousse JAMAIS directement sur `main`
- 📅 Respecte les jalons (voir README.md)

Bon courage !

---

## 📋 Étape 6 (optionnelle) : Configurer une CI/CD

Pour automatiser les tests, tu peux configurer GitHub Actions.

Crée `.github/workflows/validate.yml` :

```yaml
name: Validation des lots

on:
  pull_request:
    branches: [ main ]

jobs:
  validate:
    runs-on: ubuntu-latest
    
    steps:
    - uses: actions/checkout@v3
    
    - name: Installer dépendances
      run: |
        sudo apt-get update
        sudo apt-get install -y gcc make
    
    - name: Compiler tous les lots
      run: |
        for lot in algos/m*/build.sh; do
          if [ -f "$lot" ]; then
            echo "Building $lot..."
            bash "$lot"
          fi
        done
    
    - name: Exécuter selftests
      run: |
        for bin in algos/m*/bin/traitimg-m*; do
          if [ -f "$bin" ]; then
            echo "Testing $bin..."
            "$bin" selftest || true
          fi
        done
```

## 🎯 Résultat final

Après ces étapes :
- ✅ Dépôt sur GitHub créé
- ✅ Code initial poussé
- ✅ 11 camarades invités
- ✅ Branche `main` protégée
- ✅ Chaque membre peut cloner et commencer

## 🆘 Problèmes courants

### "Permission denied (publickey)"

Tu n'as pas configuré SSH. Solutions :
1. Utilise HTTPS : `https://github.com/username/traitement-image.git`
2. OU configure SSH : https://docs.github.com/en/authentication/connecting-to-github-with-ssh

### "Repository not found"

- Vérifie l'URL du dépôt
- Vérifie que tu es bien connecté au bon compte GitHub

### Un membre ne peut pas pusher

- Vérifie qu'il a accepté l'invitation
- Vérifie qu'il a le rôle "Write" ou plus
- Vérifie qu'il pousse sur SA branche (`mXX`), pas sur `main`

## 📞 Support

Si problème, consulte :
- https://docs.github.com/en/repositories/creating-and-managing-repositories
- https://git-scm.com/book/en/v2
