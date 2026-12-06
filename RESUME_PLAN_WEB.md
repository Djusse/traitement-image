# Résumé Exécutif — Plan Application Web

**Document complet** : [PLAN_APPLICATION_WEB.md](PLAN_APPLICATION_WEB.md)

---

## 🎯 En bref

Application web pour tester 91 algorithmes de traitement d'image développés par 12 membres.

**Stack recommandée** : Python Flask (backend) + React + Vite (frontend)

---

## 📐 Architecture

```
Navigateur (professeur)
    ↓ HTTP/JSON
Backend Flask (tu codes)
    ↓ Ligne de commande
12 binaires (C/Rust) - tes camarades
```

---

## ✨ Fonctionnalités principales

| # | Fonctionnalité | Complexité |
|---|----------------|------------|
| 1 | Upload d'image (PNG/JPEG → PGM/PPM) | Moyenne |
| 2 | Sélection algorithme (liste depuis registry.json) | Faible |
| 3 | **Formulaire dynamique** (généré depuis manifest.json) | **Élevée** |
| 4 | Exécution binaire (subprocess + timeout 10s) | Moyenne |
| 5 | Comparaison avant/après (slider) | Faible |
| 6 | Historique (SQLite) | Moyenne |
| 7 | Pipeline de traitements (enchaîner algos) | Élevée |

---

## 🏗️ Structure des dossiers

```
app/
├── backend/              # API Flask
│   ├── app.py
│   ├── api/              # Routes (/algorithms, /execute, /images)
│   ├── services/         # Logique métier (conversion, exécution)
│   └── models/           # Base de données SQLite
│
├── frontend/             # UI React
│   ├── src/
│   │   ├── components/   # ImageUploader, AlgorithmSelector, etc.
│   │   └── services/     # Appels API
│   └── package.json
│
├── database/
│   └── app.db            # SQLite (généré)
│
├── uploads/              # Images téléchargées
├── workdir/              # Dossiers de travail temporaires
└── results/              # Résultats persistés
```

---

## 🔑 Points critiques

### 1. Génération de formulaires dynamique

Le **challenge principal** : générer automatiquement les champs depuis `manifest.json`

**Exemple** :

```json
// Dans manifest.json
{
  "name": "ksize",
  "type": "int",
  "default": 3,
  "min": 3,
  "max": 15,
  "step": 2
}
```

Devient :

```jsx
<input 
  type="number" 
  defaultValue={3}
  min={3} max={15} step={2}
/>
```

**Types à gérer** : `int`, `float`, `bool`, `enum`, `image`, `image_list`, `string`

### 2. Conversion d'images

**Entrée utilisateur** : PNG, JPEG  
**Pour les binaires** : PGM (gris) ou PPM (couleur)  
**Pour l'affichage** : PNG

**Solution** : Librairie Pillow (Python) ou Sharp (Node.js)

### 3. Exécution sécurisée

```python
# Backend Python
result = subprocess.run(
    ["algos/m06/bin/traitimg-m06", "median",
     "--in", input_pgm, "--out", workdir,
     "--param", "ksize=5"],
    capture_output=True,
    timeout=10
)

# Parser stdout (JSON)
output = json.loads(result.stdout)
```

**Gestion d'erreurs** : codes retour 0, 2, 3, 4, 5, timeout

---

## 📋 Checklist de développement

### Semaine 1 : Setup
- [ ] Créer `app/backend/` et `app/frontend/`
- [ ] Installer Flask + React
- [ ] Mettre à jour `.gitignore` ✅ (déjà fait)
- [ ] Script `tools/scan.py` (générer registry.json)

### Semaine 2 : Backend
- [ ] Route `/api/algorithms` (lire registry.json)
- [ ] Route `/api/images/upload` (conversion PNG → PGM/PPM)
- [ ] Service d'exécution binaires (subprocess)
- [ ] Route `/api/execute`

### Semaine 3 : Frontend
- [ ] Composant `ImageUploader`
- [ ] Composant `AlgorithmSelector`
- [ ] **Composant `ParametersForm` (génération dynamique)**
- [ ] Composant `ResultViewer` (avant/après)

### Semaine 4 : Avancé
- [ ] Historique (DB + UI)
- [ ] Comparaison multi-résultats
- [ ] Pipeline

### Semaine 5-6 : Tests et déploiement
- [ ] Tester avec tous les 91 algorithmes
- [ ] Docker (optionnel)
- [ ] Documentation utilisateur

---

## 🛠️ Technologies

### Backend (Python Flask)

```bash
# Installation
cd app/backend
python3 -m venv venv
source venv/bin/activate
pip install Flask Flask-CORS Pillow numpy imageio
```

**Pourquoi Flask** :
- ✅ Excellente manipulation d'images (NumPy, Pillow)
- ✅ Support natif PGM/PPM
- ✅ Simple pour API REST

### Frontend (React + Vite)

```bash
# Installation
cd app/frontend
npm create vite@latest . -- --template react
npm install axios react-compare-image
```

**Pourquoi React** :
- ✅ Composants réutilisables
- ✅ Génération dynamique de formulaires
- ✅ Écosystème riche

---

## 🔐 Sécurité

| Risque | Mitigation |
|--------|------------|
| Injection de commande | Pas de `shell=True`, validation des paramètres |
| Upload malveillants | Validation format, limite 10 MB |
| Path traversal | Validation des chemins |
| DoS | Timeout 10s, limite de requêtes |

---

## 📊 Estimation

**Temps total** : ~120-150 heures

**Répartition** :
- Backend : 30h
- Frontend : 40h
- Conversion images : 10h
- Formulaires dynamiques : 15h
- Tests : 15h
- Pipeline : 15h
- Debug/Polish : 15h

**Rythme recommandé** : 15-20h/semaine pendant 6-8 semaines

---

## 📚 Ressources clés

### Documentation
- **Flask** : https://flask.palletsprojects.com/
- **React** : https://react.dev/
- **Pillow** : https://pillow.readthedocs.io/

### Librairies importantes
- **react-compare-image** : Slider avant/après
- **imageio** : Lecture/écriture PGM/PPM en Python

### Tutoriels
- Flask + React : https://blog.miguelgrinberg.com/post/how-to-create-a-react--flask-project
- Dynamic forms : https://www.robinwieruch.de/react-dynamic-form/

---

## 🚀 Pour démarrer

1. **Lire le plan complet** : [PLAN_APPLICATION_WEB.md](PLAN_APPLICATION_WEB.md)

2. **Créer la structure** :
```bash
mkdir -p app/{backend,frontend,database,uploads,workdir,results}
```

3. **Backend minimal** :
```bash
cd app/backend
python3 -m venv venv
source venv/bin/activate
pip install Flask Flask-CORS
# Créer app.py avec route /api/hello
```

4. **Frontend minimal** :
```bash
cd app/frontend
npm create vite@latest . -- --template react
npm install
npm run dev
```

5. **Tester l'intégration** :
- Backend sur port 5000
- Frontend sur port 3000
- Faire un appel API depuis React

---

## ❓ Questions fréquentes

**Q: Dois-je tout coder d'un coup ?**  
R: Non ! Commence par l'upload d'image et l'exécution d'un seul algorithme. Ajoute les fonctionnalités progressivement.

**Q: Comment gérer les 91 algorithmes ?**  
R: Tu n'as pas besoin de code spécifique par algorithme ! Tout est dans `registry.json`. Tu lis ce fichier et génères les formulaires automatiquement.

**Q: Et si un binaire plante ?**  
R: Catch l'exception Python, affiche le message d'erreur, enregistre dans les logs. L'interface doit être robuste aux erreurs.

**Q: Dois-je utiliser Docker ?**  
R: Optionnel. Pour le dev local, `venv` Python + `npm` suffit. Docker est utile pour le déploiement.

**Q: Comment tester sans avoir tous les binaires ?**  
R: Utilise d'abord M01 (que tu as terminé). Teste avec `info`, `histogram`, etc. L'interface doit fonctionner avec un seul lot.

---

## 🎓 Conseil final

**Start small, iterate fast**

1. Commence par le backend minimal (1 route d'upload)
2. Ajoute 1 algorithme de test (M01/info)
3. Affiche le résultat (sans comparaison)
4. **Itère** : ajoute les fonctionnalités une par une

Ne cherche pas la perfection dès le départ. Une interface simple qui fonctionne vaut mieux qu'une interface complexe qui ne compile pas.

Bonne chance ! 🚀

---

*Dernière mise à jour : 7 décembre 2024*
