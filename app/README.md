# Interface web

Application web pour tester tous les algorithmes de traitement d'image du projet.
Elle lit `registry.json` (généré par `tools/scan.py`), convertit les images
uploadées en PGM/PPM, invoque les binaires `algos/mXX/bin/traitimg-mXX` avec un
timeout, puis affiche les sorties en PNG avec un historique SQLite.

## 🌐 Fonctionnalités

| # | Fonctionnalité | Détail |
|---|---|---|
| F1 | Upload d'image | PNG, JPEG, PGM, PPM, PNM — 10 Mo max, conversion automatique en PGM (gris) ou PPM (couleur) |
| F2 | Sélection d'algorithme | Arbre par lot, recherche, lots non compilés grisés, incompatibilités d'entrée signalées |
| F3 | Formulaire dynamique | Généré depuis les `params` du manifeste : `int` (slider si plage ≤ 40), `float`, `bool`, `enum`, `image`, `image_list`, `string` |
| F4 | Exécution | Timeout 10 s, validation stricte des paramètres, code retour mappé en erreur HTTP |
| F5 | Visualisation | Slider avant/après, téléchargement par fichier, ZIP, JSON affiché (table de clés/valeurs ou JSON brut), histogramme |
| F6 | Historique | SQLite, pagination, aperçu miniature, suppression, export texte du rapport |
| F7 | Comparaison | Exécution en lot jusqu'à 8 images + tableau comparatif des sorties |
| F8 | Pipeline | Enchaînement d'étapes, sortie image d'une étape réinjectée comme entrée de la suivante |
| F9 | Chaînage manuel | Bouton « Utiliser comme entrée » pour repartir d'un résultat |

## 🏗️ Architecture

```
app/
├── backend/                 # Flask (Python 3.11+)
│   ├── app.py               # factory create_app() + CLI
│   ├── config.py            # chemins, limites, sécurité
│   ├── api/                 # blueprints REST (/api)
│   │   ├── algorithms.py    # /algorithms, /registry
│   │   ├── images.py        # upload, preview, download
│   │   ├── execute.py       # /execute, /execute/batch
│   │   ├── results.py       # fichiers de sortie, ZIP, JSON
│   │   ├── history.py       # /history, /stats, /report
│   │   └── pipeline.py      # /pipelines
│   ├── models/database.py   # SQLite (images, executions, pipelines)
│   ├── services/
│   │   ├── registry.py      # lecture de registry.json (rechargement par mtime)
│   │   ├── converter.py     # Netpbm P2/P3/P5/P6 + Pillow ↔ PNG
│   │   ├── validator.py     # validation + normalisation des paramètres
│   │   ├── executor.py      # subprocess sans shell, timeout, parsing JSON
│   │   └── errors.py        # ApiError → HTTP
│   ├── utils/               # filemanager, logger
│   └── requirements.txt
├── frontend/                # React 18 + Vite 5
│   ├── index.html
│   ├── vite.config.js       # proxy /api → 127.0.0.1:5000
│   └── src/
│       ├── App.jsx
│       ├── styles.css
│       ├── components/      # ImageUploader, AlgorithmSelector, ParametersForm,
│       │                    # ResultViewer, Comparison, History, Pipeline, ui
│       └── services/        # api.js, params.js
├── database/                # app.db (créé au démarrage)
├── uploads/                 # images originales + PGM/PPM + previews PNG
├── workdir/                 # un dossier par exécution
├── results/                 # sorties servies par /api/results
└── README.md
```

Le frontend n'a **aucune dépendance d'affichage** en dehors de React : le slider
avant/après est implémenté localement.

## 🚀 Démarrage

### 1. Prérequis

- Python ≥ 3.10, Node ≥ 18, `gcc` (pour compiler les lots)
- Aucune dépendance système particulière (SQLite est dans la bibliothèque standard)

### 2. Générer le registre et compiler un lot

```bash
python3 tools/scan.py            # → registry.json à la racine
bash algos/m01/build.sh          # → algos/m01/bin/traitimg-m01
```

`scan.py` interroge `--list` de chaque binaire et compare le résultat à
`manifest.json`. Un lot non compilé reste visible dans l'interface, en grisé.

### 3. Backend

```bash
cd app/backend
python3 -m venv venv
./venv/bin/pip install -r requirements.txt    # Flask, flask-cors, Pillow, numpy
./venv/bin/python app.py                      # http://127.0.0.1:5000/api
```

Options : `--host`, `--port`, `--debug`, `--serve-frontend`.

### 4. Frontend (développement)

```bash
cd app/frontend
npm install
npm run dev        # http://localhost:3000 (proxy /api → port 5000)
```

### 5. Mode production (un seul port)

```bash
cd app/frontend && npm run build              # → app/frontend/dist
cd ../backend && ./venv/bin/python app.py --serve-frontend --port 5000
```

L'interface et l'API sont alors servies sur `http://127.0.0.1:5000` ; toute route
inconnue hors `/api` renvoie `index.html`, et `/api/...` inconnue reste un JSON 404.

### Variables d'environnement

| Variable | Défaut | Rôle |
|---|---|---|
| `TRAITIMG_HOST` | `127.0.0.1` | Interface d'écoute |
| `TRAITIMG_PORT` | `5000` | Port |
| `TRAITIMG_DEBUG` | `0` | `1` active le mode debug Flask |
| `TRAITIMG_CORS` | `*` | Origines CORS autorisées |
| `SECRET_KEY` | valeur de dev | Clé de session Flask |
| `VITE_API_TARGET` | `http://127.0.0.1:5000` | Cible du proxy Vite |

## 🔌 API

Toutes les routes sont préfixées par `/api`. Les erreurs renvoient
`{"error": "...", "code": "...", "details": [...]}`.

| Méthode | Route | Description |
|---|---|---|
| GET | `/health` | État du service, registre, base |
| GET | `/` | Index des endpoints |
| GET | `/algorithms` | Algorithmes groupés (`?group=M01`, `?q=filtre`) |
| GET | `/algorithms/<id>` | Détail d'un algorithme (schéma de paramètres) |
| GET | `/registry` | Contenu du registre |
| POST | `/registry/refresh` | Recharge `registry.json` |
| POST | `/images/upload` | `multipart/form-data` champ `file` |
| GET | `/images` | Liste des images (`?limit=`) |
| GET | `/images/<id>` | Métadonnées |
| GET | `/images/<id>/preview` | Aperçu PNG |
| GET | `/images/<id>/original` | Fichier d'origine |
| GET | `/images/<id>/download` | PGM/PPM converti |
| DELETE | `/images/<id>` | Supprime image + fichiers |
| POST | `/execute` | `{image_id, algorithm_id, params}` |
| POST | `/execute/batch` | `{image_ids[], algorithm_id, params}` (8 max) |
| GET | `/results/<run>/<file>` | Fichier de sortie |
| GET | `/results/<run>/<file>/json` | Sortie JSON déjà parsée |
| GET | `/results/<run>/download.zip` | Archive des sorties |
| GET | `/history` | Historique (`?limit=&offset=`) |
| GET | `/history/<id>` | Détail d'une exécution |
| DELETE | `/history/<id>` | Supprime une exécution |
| DELETE | `/history` | Vide l'historique |
| GET | `/stats` | Statistiques base + registre |
| GET | `/report` | Rapport texte (pièce jointe) |
| GET | `/pipelines` | Pipelines enregistrés |
| POST | `/pipelines` | Crée un pipeline |
| DELETE | `/pipelines/<id>` | Supprime un pipeline |
| POST | `/pipelines/run` | Exécute un pipeline sur une image |

Exemple :

```bash
curl -F "file=@shared/images/test_color.ppm" http://127.0.0.1:5000/api/images/upload
curl -X POST http://127.0.0.1:5000/api/execute \
     -H 'Content-Type: application/json' \
     -d '{"image_id":"img_...","algorithm_id":"quantize","params":{"bits":3}}'
```

## 🔐 Sécurité

- `subprocess.run` **sans `shell=True`**, arguments en liste, `cwd` fixé au lot
- Timeout d'exécution 10 s par appel ; upload limité à 10 Mo
- Toute lecture/écriture passe par `safe_join`, qui refuse de sortir du dossier de travail
- Validation stricte des paramètres (type, bornes, appartenance à `enum`) sans correction silencieuse
- Extensions autorisées en liste blanche ; dimension maximale 2048 px
- Aucun exécutable n'est choisi par l'utilisateur : le chemin vient exclusivement de `registry.json`

## 🧪 Vérification

```bash
python3 tools/scan.py --check          # registre cohérent avec les binaires
python3 tools/validate.py algos/m01    # 11 vérifications du cahier des charges
python3 tools/run_tests.py             # tests/cases.json de tous les lots
```

État actuel : `validate.py` → **11/11**, `run_tests.py` → **13/13** sur M01.

## 📋 Limites connues

- Un paramètre de type `image` doit référencer une image déjà uploadée ; le
  formulaire propose un import de fichier mais les traitements multi-images
  (`M03`) ne sont pas encore testés faute de lot implémenté.
- Le binaire M01 renvoie `"outputs": []` ; l'exécuteur liste alors le dossier de
  sortie pour retrouver les fichiers produits.
- Pas d'authentification : l'application est prévue pour un usage local.

## 📝 Responsable

**Chef d'équipe** : développe l'interface en parallèle des lots (jalons S1-S5).

## 🔒 Accès

Seul le chef d'équipe modifie ce dossier. Aucun membre ne touche à l'interface.
