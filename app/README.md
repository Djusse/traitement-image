# Interface web

Application web pour tester tous les algorithmes de traitement d'image.

## 🌐 Fonctionnalités

- Upload d'image (PNG, JPEG, PGM, PPM)
- Formulaires générés automatiquement depuis `registry.json`
- Visualisation avant/après côte à côte
- Export des résultats (ZIP)
- Historique des exécutions
- Enchaînement de traitements

## 🏗️ Architecture

```
app/
├── server/          # Backend (Node.js / Python / Go)
├── client/          # Frontend (React / Vue / Svelte)
├── public/          # Assets statiques
└── package.json     # Dépendances
```

## 🚀 Démarrage

```bash
cd app
npm install          # ou pip install -r requirements.txt
npm run dev          # Lance le serveur de développement
```

L'interface sera accessible sur `http://localhost:3000`

## 📋 TODO

- [ ] Lecture de `registry.json`
- [ ] Génération des formulaires dynamiques
- [ ] Exécution des binaires avec timeout
- [ ] Conversion PNG ↔ PGM/PPM
- [ ] Visualisation des résultats
- [ ] Export des rapports
- [ ] Enchaînement d'algorithmes

## 📝 Responsable

**Chef d'équipe** : développe l'interface en parallèle des lots (jalons S1-S5).

## 🔒 Accès

Seul le chef d'équipe modifie ce dossier. Aucun membre ne touche à l'interface.
