# Plan détaillé — Application Web de Test d'Algorithmes

**Projet** : Interface web pour tester les 91 algorithmes de traitement d'image  
**Responsable** : Chef d'équipe (Delta)  
**Version** : 1.0  
**Date** : 7 décembre 2024

---

## 📋 Table des matières

1. [Vue d'ensemble](#1-vue-densemble)
2. [Architecture technique](#2-architecture-technique)
3. [Stack technologique recommandée](#3-stack-technologique-recommandée)
4. [Structure du projet](#4-structure-du-projet)
5. [Fonctionnalités détaillées](#5-fonctionnalités-détaillées)
6. [Backend (API)](#6-backend-api)
7. [Frontend (Interface utilisateur)](#7-frontend-interface-utilisateur)
8. [Base de données](#8-base-de-données)
9. [Utilitaires et scripts](#9-utilitaires-et-scripts)
10. [Déploiement et tests](#10-déploiement-et-tests)
11. [Sécurité](#11-sécurité)
12. [Checklist de développement](#12-checklist-de-développement)
13. [Références et ressources](#13-références-et-ressources)

---

## 1. Vue d'ensemble

### 1.1 Objectif

Créer une interface web intuitive permettant au professeur de :
- Charger une image (PNG, JPEG, PGM, PPM)
- Choisir un algorithme parmi les 91 disponibles (12 lots)
- Configurer les paramètres via un formulaire généré automatiquement
- Visualiser le résultat avant/après en temps réel
- Télécharger les résultats
- Comparer plusieurs exécutions
- Enchaîner des traitements (pipeline)

### 1.2 Contraintes

- **Aucun membre ne touche au code de l'interface** (sauf le chef)
- Interface **agnostique au langage** (C/Rust transparent)
- Génération automatique des formulaires depuis `manifest.json`
- Timeout de 10s par algorithme
- Conversion automatique PGM/PPM ↔ PNG/JPEG pour l'affichage
- Support multi-lots (12 binaires indépendants)

### 1.3 Flux utilisateur

```
1. Télécharger image → 2. Choisir algorithme → 3. Configurer paramètres
        ↓                        ↓                        ↓
4. Exécuter → 5. Voir résultats → 6. Exporter/Comparer/Enchaîner
```

---

## 2. Architecture technique

### 2.1 Architecture globale

```
┌─────────────────────────────────────────────────────┐
│          Frontend (React/Vue/Svelte)                │
│   - Upload images                                    │
│   - Formulaires dynamiques                          │
│   - Comparaison avant/après                         │
│   - Historique                                      │
└──────────────────┬──────────────────────────────────┘
                   │ HTTP/REST API (JSON)
┌──────────────────▼──────────────────────────────────┐
│          Backend (Node.js / Python Flask)           │
│   - Lecture registry.json                           │
│   - Génération formulaires                          │
│   - Conversion d'images (PGM/PPM ↔ PNG)            │
│   - Exécution binaires (spawn process)             │
│   - Gestion historique                              │
└──────────────────┬──────────────────────────────────┘
                   │ Processus système
┌──────────────────▼──────────────────────────────────┐
│          Binaires (C/Rust)                          │
│   algos/m01/bin/traitimg-m01                       │
│   algos/m02/bin/traitimg-m02                       │
│   ...                                               │
│   algos/m12/bin/traitimg-m12                       │
└─────────────────────────────────────────────────────┘
```

### 2.2 Communication

- **Frontend ↔ Backend** : REST API (JSON)
- **Backend ↔ Binaires** : Ligne de commande + fichiers
- **Stockage** : Système de fichiers + SQLite (historique)

---

## 3. Stack technologique recommandée

### 3.1 Option 1 : Node.js (Recommandé pour rapidité)

| Composant | Technologie | Raison |
|-----------|-------------|--------|
| **Backend** | Node.js + Express | Rapide, async I/O, spawn facile |
| **Frontend** | React + Vite | Composants réactifs, dev rapide |
| **Base de données** | SQLite | Léger, sans serveur, portable |
| **Conversion images** | Sharp (Node) | Très rapide, format PGM/PPM via plugin |
| **Style** | Tailwind CSS | Utility-first, rapide à styler |
| **Comparaison images** | react-compare-image | Slider avant/après |

**Avantages** :
- Stack JavaScript unifiée
- Écosystème riche (npm)
- Développement rapide
- Bon pour prototypage

**Inconvénients** :
- Moins performant que Python pour manipulation d'images scientifiques
- Conversion PGM/PPM nécessite librairie tierce

### 3.2 Option 2 : Python Flask (Recommandé pour scientifique)

| Composant | Technologie | Raison |
|-----------|-------------|--------|
| **Backend** | Python Flask | Excellent pour traitement d'images |
| **Frontend** | React + Vite | Même frontend qu'option 1 |
| **Base de données** | SQLite | Idem |
| **Conversion images** | Pillow + imageio | Support natif PGM/PPM |
| **Exécution binaires** | subprocess | Natif Python |

**Avantages** :
- Excellente manipulation d'images (NumPy, Pillow)
- Support natif PGM/PPM
- Idéal pour validation scientifique

**Inconvénients** :
- Nécessite environnement virtuel Python
- Légèrement plus verbeux

### 3.3 Recommandation finale

**→ Python Flask** pour le backend (manipulation d'images scientifiques)  
**→ React + Vite** pour le frontend (UI moderne et réactive)

---

## 4. Structure du projet

```
traitement-image/
├── app/
│   ├── backend/                    # API Python Flask
│   │   ├── app.py                  # Point d'entrée
│   │   ├── config.py               # Configuration
│   │   ├── requirements.txt        # Dépendances Python
│   │   ├── api/
│   │   │   ├── __init__.py
│   │   │   ├── algorithms.py       # Routes /api/algorithms
│   │   │   ├── execute.py          # Routes /api/execute
│   │   │   ├── images.py           # Routes /api/images
│   │   │   └── history.py          # Routes /api/history
│   │   ├── services/
│   │   │   ├── __init__.py
│   │   │   ├── registry.py         # Lecture registry.json
│   │   │   ├── converter.py        # Conversion PGM/PPM ↔ PNG
│   │   │   ├── executor.py         # Exécution binaires
│   │   │   └── validator.py        # Validation paramètres
│   │   ├── models/
│   │   │   ├── __init__.py
│   │   │   └── database.py         # Schéma SQLite
│   │   └── utils/
│   │       ├── __init__.py
│   │       ├── filemanager.py      # Gestion fichiers temporaires
│   │       └── logger.py           # Logging
│   │
│   ├── frontend/                   # UI React
│   │   ├── package.json
│   │   ├── vite.config.js
│   │   ├── index.html
│   │   ├── src/
│   │   │   ├── main.jsx
│   │   │   ├── App.jsx
│   │   │   ├── components/
│   │   │   │   ├── ImageUploader.jsx
│   │   │   │   ├── AlgorithmSelector.jsx
│   │   │   │   ├── ParametersForm.jsx
│   │   │   │   ├── ResultViewer.jsx
│   │   │   │   ├── Comparison.jsx
│   │   │   │   ├── History.jsx
│   │   │   │   └── Pipeline.jsx
│   │   │   ├── services/
│   │   │   │   └── api.js          # Appels API
│   │   │   ├── utils/
│   │   │   │   └── helpers.js
│   │   │   └── styles/
│   │   │       └── main.css
│   │   └── public/
│   │       └── favicon.ico
│   │
│   ├── database/
│   │   └── app.db                  # SQLite (généré)
│   │
│   ├── uploads/                    # Images téléchargées (temporaire)
│   ├── workdir/                    # Dossiers de travail (/tmp ou local)
│   ├── results/                    # Résultats persistés
│   │
│   ├── docker-compose.yml          # Optionnel : déploiement Docker
│   ├── Dockerfile.backend
│   ├── Dockerfile.frontend
│   │
│   └── README.md                   # Documentation de l'app
│
├── .gitignore                      # IMPORTANT : voir section 4.1
└── ... (reste du projet)
```

### 4.1 Mise à jour du `.gitignore`

**CRITIQUE** : Ajouter ces lignes au `.gitignore` **immédiatement** :

```gitignore
# Application web
app/backend/__pycache__/
app/backend/*.pyc
app/backend/.env
app/backend/venv/
app/backend/env/

app/frontend/node_modules/
app/frontend/dist/
app/frontend/.vite/

app/database/*.db
app/database/*.db-journal

app/uploads/
app/workdir/
app/results/

# Logs
app/backend/logs/
*.log

# OS
.DS_Store
Thumbs.db
```

---

## 5. Fonctionnalités détaillées

### 5.1 F1 : Upload d'image

**Description** : Télécharger une image depuis le navigateur

**Formats acceptés** : 
- Entrée utilisateur : PNG, JPEG, JPG, PGM, PPM
- Conversion automatique vers PGM (gris) ou PPM (couleur) pour les binaires

**Interface** :
- Zone de glisser-déposer (drag & drop)
- Bouton "Parcourir"
- Aperçu de l'image uploadée
- Affichage des métadonnées (dimensions, canaux)

**Backend** :
- Validation de la taille (max 10 MB)
- Validation du format
- Conversion PNG/JPEG → PGM/PPM via Pillow
- Stockage dans `uploads/<session_id>/input.*`

**API** :
```
POST /api/images/upload
Content-Type: multipart/form-data

Response:
{
  "image_id": "uuid-123",
  "filename": "image.png",
  "dimensions": {"width": 512, "height": 512},
  "channels": 3,
  "format": "png",
  "pgm_path": "/uploads/uuid-123/input.ppm"
}
```

---

### 5.2 F2 : Sélection d'algorithme

**Description** : Choisir un algorithme parmi les 91 disponibles

**Interface** :
- Liste déroulante groupée par :
  - Lot (M01, M02, ..., M12)
  - Chapitre du cours (1–7)
- Affichage :
  - ID de l'algo
  - Label français
  - Résumé (1-2 phrases)
  - Statut (obligatoire/bonus)
  - Contraintes d'entrée (gray/rgb/any)

**Backend** :
- Lecture de `registry.json` au démarrage
- Cache en mémoire
- Endpoint pour récupérer la liste

**API** :
```
GET /api/algorithms

Response:
{
  "groups": [
    {
      "group": "M01",
      "owner": "Delta",
      "language": "c",
      "algorithms": [
        {
          "id": "info",
          "label": "Informations sur l'image",
          "chapter": 1,
          "summary": "...",
          "status": "obligatoire",
          "input": "any",
          "outputs": [...],
          "params": [...]
        },
        ...
      ]
    },
    ...
  ]
}
```

---

### 5.3 F3 : Formulaire de paramètres dynamique

**Description** : Générer automatiquement un formulaire depuis `params` du manifest

**Types de champs** :

| Type manifest | Composant React | Validation |
|---------------|----------------|------------|
| `int` | `<input type="number">` | min, max, step |
| `float` | `<input type="number" step="0.1">` | min, max |
| `bool` | `<input type="checkbox">` | — |
| `enum` | `<select>` | valeurs fixes |
| `image` | `<input type="file">` | format PGM/PPM |
| `image_list` | `<input type="file" multiple>` | liste de fichiers |
| `string` | `<input type="text">` | — |

**Exemple de génération** :

Manifest :
```json
{
  "name": "ksize",
  "label": "Taille du noyau",
  "type": "int",
  "default": 3,
  "min": 3,
  "max": 15,
  "step": 2
}
```

React Component:
```jsx
<div className="param-field">
  <label htmlFor="ksize">Taille du noyau</label>
  <input 
    type="number" 
    id="ksize" 
    name="ksize"
    defaultValue={3}
    min={3}
    max={15}
    step={2}
    onChange={handleParamChange}
  />
</div>
```

**Validation côté client** :
- Vérifier min/max avant soumission
- Désactiver le bouton "Exécuter" si invalide
- Afficher un message d'erreur sous le champ

---

### 5.4 F4 : Exécution d'algorithme

**Description** : Lancer le binaire avec les paramètres

**Flux backend** :

```python
# 1. Créer dossier de travail unique
work_dir = f"/tmp/run_{uuid4()}"
os.makedirs(work_dir, exist_ok=True)

# 2. Construire la commande
cmd = [
    f"algos/{group}/bin/{binary}",
    algo_id,
    "--in", input_pgm_path,
    "--out", work_dir
]

# 3. Ajouter paramètres
for key, value in params.items():
    cmd.extend(["--param", f"{key}={value}"])

# 4. Exécuter avec timeout 10s
process = subprocess.run(
    cmd,
    capture_output=True,
    text=True,
    timeout=10,
    cwd=os.getcwd()
)

# 5. Parser la sortie JSON sur stdout
result = json.loads(process.stdout)

# 6. Vérifier status
if result["status"] != "ok":
    raise ExecutionError(result.get("message"))

# 7. Lire les fichiers de sortie
output_files = []
for output in manifest["outputs"]:
    file_path = os.path.join(work_dir, output["file"])
    if os.path.exists(file_path):
        # Convertir PGM/PPM → PNG pour l'affichage
        png_path = convert_to_png(file_path)
        output_files.append({
            "file": output["file"],
            "label": output["label"],
            "type": output["type"],
            "url": f"/api/results/{uuid}/{output['file']}.png"
        })

# 8. Enregistrer dans l'historique (DB)
save_to_history(image_id, algo_id, params, output_files, execution_time)

return {
    "status": "ok",
    "outputs": output_files,
    "execution_time_ms": result["ms"]
}
```

**Gestion d'erreurs** :

| Code retour | Traitement |
|-------------|------------|
| 0 | Succès, parser JSON |
| 2 | Erreur de paramètres → afficher message |
| 3 | Erreur lecture image → vérifier format |
| 4 | Opération impossible → afficher raison |
| 5 | Erreur interne → contacter développeur du lot |
| Timeout | Afficher "Timeout (>10s)" |
| Crash | Afficher stderr + contacter développeur |

**API** :
```
POST /api/execute

Body:
{
  "image_id": "uuid-123",
  "algorithm_id": "median",
  "params": {
    "ksize": 5,
    "border": "replicate"
  }
}

Response (succès):
{
  "status": "ok",
  "execution_id": "uuid-456",
  "execution_time_ms": 42,
  "outputs": [
    {
      "file": "result.pgm",
      "label": "Image filtrée",
      "type": "gray",
      "url": "/api/results/uuid-456/result.png",
      "download_url": "/api/results/uuid-456/result.pgm"
    }
  ]
}

Response (erreur):
{
  "status": "error",
  "code": 2,
  "message": "invalid parameter ksize: must be odd"
}
```

---

### 5.5 F5 : Visualisation des résultats

**Description** : Afficher les résultats de manière interactive

**Composants** :

1. **Comparaison avant/après** (slider)
   - Librairie : `react-compare-image`
   - Image originale à gauche
   - Image traitée à droite
   - Slider pour comparer

2. **Affichage multiple** (sorties multiples)
   - Grid 2×2 pour jusqu'à 4 images
   - Tabs pour plus de 4 images
   - Chaque image avec son label

3. **Données JSON** (métadonnées, mesures)
   - Tableau formaté
   - Téléchargement JSON brut
   - Exemple : histogramme, lignes Hough, régions

4. **Métadonnées**
   - Algorithme utilisé
   - Paramètres appliqués
   - Temps d'exécution
   - Dimensions sortie

**Boutons d'action** :
- Télécharger résultat (PGM/PPM original)
- Télécharger PNG (pour rapport)
- Utiliser comme entrée (enchaînement)
- Ajouter à la comparaison
- Partager (lien unique)

---

### 5.6 F6 : Historique des exécutions

**Description** : Garder trace des traitements effectués

**Base de données** (SQLite) :

```sql
CREATE TABLE executions (
    id TEXT PRIMARY KEY,
    timestamp DATETIME DEFAULT CURRENT_TIMESTAMP,
    image_id TEXT NOT NULL,
    image_name TEXT,
    algorithm_id TEXT NOT NULL,
    algorithm_label TEXT,
    params JSON,
    execution_time_ms INTEGER,
    status TEXT,
    error_message TEXT,
    output_files JSON
);

CREATE TABLE images (
    id TEXT PRIMARY KEY,
    filename TEXT NOT NULL,
    upload_timestamp DATETIME DEFAULT CURRENT_TIMESTAMP,
    dimensions JSON,
    format TEXT
);
```

**Interface** :
- Liste chronologique des exécutions
- Filtres :
  - Par image source
  - Par algorithme
  - Par date
  - Par statut (succès/erreur)
- Tri par date, durée, algorithme
- Actions :
  - Revoir résultat
  - Réexécuter avec mêmes paramètres
  - Supprimer

**API** :
```
GET /api/history?limit=50&offset=0

Response:
{
  "total": 142,
  "executions": [
    {
      "id": "uuid-789",
      "timestamp": "2024-12-07T10:30:00Z",
      "image_name": "lena.png",
      "algorithm": "median",
      "params": {"ksize": 5},
      "execution_time_ms": 42,
      "status": "ok"
    },
    ...
  ]
}
```

---

### 5.7 F7 : Comparaison multi-résultats

**Description** : Comparer plusieurs résultats côte à côte

**Interface** :
- Sélectionner 2-4 résultats depuis l'historique
- Affichage en grille synchronisée
- Zoom synchronisé sur les 4 vues
- Affichage des différences :
  - Différence absolue pixel à pixel
  - PSNR, SSIM (optionnel)

**Mode** :
- Grid 2×2
- Slider multi-images (cycle)
- Split screen vertical/horizontal

---

### 5.8 F8 : Pipeline de traitements

**Description** : Enchaîner plusieurs algorithmes

**Concept** :
```
Image initiale 
  → Algo 1 (résultat 1) 
  → Algo 2 (résultat 2) 
  → Algo 3 (résultat final)
```

**Interface** :
- Builder visuel de pipeline (drag & drop)
- Chaque étape = carte avec :
  - Algorithme sélectionné
  - Paramètres configurables
  - Aperçu du résultat intermédiaire
- Bouton "Exécuter pipeline"
- Sauvegarde de pipelines (JSON)

**Exemple de pipeline** :
```json
{
  "name": "Contours robustes",
  "steps": [
    {
      "algorithm": "gaussian",
      "params": {"ksize": 5, "sigma": 1.4}
    },
    {
      "algorithm": "sobel",
      "params": {}
    },
    {
      "algorithm": "threshold",
      "params": {"threshold": 60}
    }
  ]
}
```

**Exécution** :
- Séquentielle (sortie N → entrée N+1)
- Afficher barre de progression
- Arrêter si une étape échoue

---

## 6. Backend (API)

### 6.1 Configuration (`config.py`)

```python
import os
from pathlib import Path

class Config:
    # Chemins
    BASE_DIR = Path(__file__).parent.parent.parent
    ALGOS_DIR = BASE_DIR / "algos"
    REGISTRY_PATH = BASE_DIR / "registry.json"
    
    UPLOAD_DIR = BASE_DIR / "app" / "uploads"
    WORKDIR = BASE_DIR / "app" / "workdir"
    RESULTS_DIR = BASE_DIR / "app" / "results"
    DATABASE_PATH = BASE_DIR / "app" / "database" / "app.db"
    
    # Limites
    MAX_UPLOAD_SIZE = 10 * 1024 * 1024  # 10 MB
    EXECUTION_TIMEOUT = 10  # secondes
    MAX_IMAGE_DIMENSION = 2048
    
    # Formats supportés
    ALLOWED_UPLOAD_FORMATS = {'png', 'jpg', 'jpeg', 'pgm', 'ppm'}
    
    # Flask
    SECRET_KEY = os.environ.get('SECRET_KEY') or 'dev-secret-key-change-in-prod'
    
    # Conversion
    PGM_PPM_MAXVAL = 255
```

### 6.2 Service de conversion (`services/converter.py`)

```python
from PIL import Image
import numpy as np
from pathlib import Path

class ImageConverter:
    @staticmethod
    def to_pgm_ppm(input_path: str, output_path: str) -> dict:
        """Convertit PNG/JPEG → PGM/PPM"""
        img = Image.open(input_path)
        
        # Convertir en RGB ou L (grayscale)
        if img.mode not in ('RGB', 'L'):
            if 'A' in img.mode:  # Supprimer alpha
                img = img.convert('RGB')
            else:
                img = img.convert('L')
        
        # Convertir en numpy array
        arr = np.array(img)
        
        # Déterminer format de sortie
        is_grayscale = (img.mode == 'L')
        channels = 1 if is_grayscale else 3
        
        # Écrire PGM (P5) ou PPM (P6)
        with open(output_path, 'wb') as f:
            if is_grayscale:
                f.write(b'P5\n')
            else:
                f.write(b'P6\n')
            
            f.write(f'{img.width} {img.height}\n'.encode())
            f.write(b'255\n')
            f.write(arr.tobytes())
        
        return {
            'width': img.width,
            'height': img.height,
            'channels': channels,
            'format': 'pgm' if is_grayscale else 'ppm'
        }
    
    @staticmethod
    def to_png(input_path: str, output_path: str):
        """Convertit PGM/PPM → PNG pour affichage web"""
        # Lire format
        with open(input_path, 'rb') as f:
            magic = f.readline().strip()
            
            # Sauter commentaires
            line = f.readline()
            while line.startswith(b'#'):
                line = f.readline()
            
            # Lire dimensions
            width, height = map(int, line.split())
            maxval = int(f.readline().strip())
            
            # Lire données
            if magic == b'P5':  # PGM binaire
                data = np.frombuffer(f.read(), dtype=np.uint8)
                img = Image.fromarray(data.reshape((height, width)), mode='L')
            elif magic == b'P6':  # PPM binaire
                data = np.frombuffer(f.read(), dtype=np.uint8)
                img = Image.fromarray(data.reshape((height, width, 3)), mode='RGB')
            else:
                raise ValueError(f"Format non supporté: {magic}")
        
        # Sauvegarder en PNG
        img.save(output_path, 'PNG')
```

### 6.3 Service d'exécution (`services/executor.py`)

```python
import subprocess
import json
import os
from pathlib import Path
from uuid import uuid4
from typing import Dict, List

class BinaryExecutor:
    def __init__(self, config):
        self.config = config
        self.algos_dir = config.ALGOS_DIR
        self.workdir = config.WORKDIR
        self.timeout = config.EXECUTION_TIMEOUT
    
    def execute(self, group: str, binary: str, algo_id: str, 
                input_path: str, params: Dict) -> Dict:
        """Exécute un binaire et retourne les résultats"""
        
        # 1. Créer dossier de travail unique
        run_id = str(uuid4())
        work_dir = self.workdir / run_id
        work_dir.mkdir(parents=True, exist_ok=True)
        
        # 2. Construire commande
        binary_path = self.algos_dir / group / "bin" / binary
        cmd = [
            str(binary_path),
            algo_id,
            "--in", input_path,
            "--out", str(work_dir)
        ]
        
        # 3. Ajouter paramètres
        for key, value in params.items():
            cmd.extend(["--param", f"{key}={value}"])
        
        # 4. Exécuter
        try:
            result = subprocess.run(
                cmd,
                capture_output=True,
                text=True,
                timeout=self.timeout,
                cwd=str(self.algos_dir.parent)
            )
            
            # 5. Parser stdout (JSON)
            try:
                json_result = json.loads(result.stdout)
            except json.JSONDecodeError:
                return {
                    'status': 'error',
                    'code': 5,
                    'message': f'Invalid JSON output. Stdout: {result.stdout[:200]}'
                }
            
            # 6. Vérifier statut
            if json_result['status'] != 'ok':
                return json_result
            
            # 7. Collecter les fichiers de sortie
            output_files = []
            for file in work_dir.iterdir():
                if file.is_file():
                    output_files.append({
                        'filename': file.name,
                        'path': str(file),
                        'size': file.stat().st_size
                    })
            
            return {
                'status': 'ok',
                'run_id': run_id,
                'execution_time_ms': json_result.get('ms', 0),
                'outputs': output_files,
                'work_dir': str(work_dir)
            }
            
        except subprocess.TimeoutExpired:
            return {
                'status': 'error',
                'code': 5,
                'message': f'Timeout après {self.timeout}s'
            }
        except Exception as e:
            return {
                'status': 'error',
                'code': 5,
                'message': str(e)
            }
```

### 6.4 Routes principales (`api/execute.py`)

```python
from flask import Blueprint, request, jsonify
from services.executor import BinaryExecutor
from services.converter import ImageConverter
from services.registry import RegistryService
import logging

bp = Blueprint('execute', __name__)
executor = BinaryExecutor(config)
converter = ImageConverter()
registry = RegistryService(config.REGISTRY_PATH)

@bp.route('/execute', methods=['POST'])
def execute_algorithm():
    """Exécute un algorithme sur une image"""
    
    data = request.json
    image_id = data.get('image_id')
    algo_id = data.get('algorithm_id')
    params = data.get('params', {})
    
    # 1. Récupérer info image
    image_info = get_image_info(image_id)  # depuis DB ou uploads/
    if not image_info:
        return jsonify({'error': 'Image not found'}), 404
    
    # 2. Récupérer info algorithme
    algo_info = registry.get_algorithm(algo_id)
    if not algo_info:
        return jsonify({'error': 'Algorithm not found'}), 404
    
    # 3. Valider paramètres
    validation_errors = validate_params(params, algo_info['params'])
    if validation_errors:
        return jsonify({'errors': validation_errors}), 400
    
    # 4. Exécuter binaire
    result = executor.execute(
        group=algo_info['group'],
        binary=algo_info['binary'],
        algo_id=algo_id,
        input_path=image_info['pgm_path'],
        params=params
    )
    
    if result['status'] != 'ok':
        logging.error(f"Execution failed: {result}")
        return jsonify(result), 500
    
    # 5. Convertir sorties PGM/PPM → PNG
    output_urls = []
    for output_file in result['outputs']:
        if output_file['filename'].endswith(('.pgm', '.ppm')):
            png_path = output_file['path'].replace('.pgm', '.png').replace('.ppm', '.png')
            converter.to_png(output_file['path'], png_path)
            output_urls.append({
                'file': output_file['filename'],
                'url': f"/api/results/{result['run_id']}/{output_file['filename']}.png",
                'download_url': f"/api/results/{result['run_id']}/{output_file['filename']}"
            })
        elif output_file['filename'].endswith('.json'):
            output_urls.append({
                'file': output_file['filename'],
                'url': f"/api/results/{result['run_id']}/{output_file['filename']}"
            })
    
    # 6. Enregistrer dans historique
    save_execution_history(image_id, algo_id, params, result)
    
    return jsonify({
        'status': 'ok',
        'execution_id': result['run_id'],
        'execution_time_ms': result['execution_time_ms'],
        'outputs': output_urls
    })
```

---

## 7. Frontend (Interface utilisateur)

### 7.1 Composant principal (`App.jsx`)

```jsx
import React, { useState, useEffect } from 'react';
import ImageUploader from './components/ImageUploader';
import AlgorithmSelector from './components/AlgorithmSelector';
import ParametersForm from './components/ParametersForm';
import ResultViewer from './components/ResultViewer';
import History from './components/History';
import { fetchAlgorithms, executeAlgorithm } from './services/api';

function App() {
  const [algorithms, setAlgorithms] = useState([]);
  const [uploadedImage, setUploadedImage] = useState(null);
  const [selectedAlgorithm, setSelectedAlgorithm] = useState(null);
  const [parameters, setParameters] = useState({});
  const [result, setResult] = useState(null);
  const [loading, setLoading] = useState(false);
  const [error, setError] = useState(null);

  // Charger la liste des algorithmes au démarrage
  useEffect(() => {
    fetchAlgorithms()
      .then(data => setAlgorithms(data.groups))
      .catch(err => setError(err.message));
  }, []);

  const handleImageUpload = (imageData) => {
    setUploadedImage(imageData);
    setResult(null);
  };

  const handleAlgorithmSelect = (algo) => {
    setSelectedAlgorithm(algo);
    // Initialiser les paramètres avec les valeurs par défaut
    const defaultParams = {};
    algo.params.forEach(p => {
      if (p.default !== undefined) {
        defaultParams[p.name] = p.default;
      }
    });
    setParameters(defaultParams);
  };

  const handleExecute = async () => {
    setLoading(true);
    setError(null);
    
    try {
      const result = await executeAlgorithm({
        image_id: uploadedImage.id,
        algorithm_id: selectedAlgorithm.id,
        params: parameters
      });
      setResult(result);
    } catch (err) {
      setError(err.message);
    } finally {
      setLoading(false);
    }
  };

  return (
    <div className="app-container">
      <header>
        <h1>Plateforme de Test - Traitement d'Image</h1>
        <p>91 algorithmes disponibles | 12 lots</p>
      </header>

      <main className="main-grid">
        <section className="upload-section">
          <h2>1. Charger une image</h2>
          <ImageUploader onUpload={handleImageUpload} />
        </section>

        <section className="algorithm-section">
          <h2>2. Choisir un algorithme</h2>
          <AlgorithmSelector 
            algorithms={algorithms}
            onSelect={handleAlgorithmSelect}
            disabled={!uploadedImage}
          />
        </section>

        <section className="params-section">
          <h2>3. Configurer les paramètres</h2>
          {selectedAlgorithm && (
            <ParametersForm
              algorithm={selectedAlgorithm}
              parameters={parameters}
              onChange={setParameters}
            />
          )}
          <button 
            onClick={handleExecute}
            disabled={!selectedAlgorithm || loading}
            className="execute-button"
          >
            {loading ? 'Exécution...' : 'Exécuter'}
          </button>
        </section>

        <section className="result-section">
          <h2>4. Résultats</h2>
          {error && <div className="error">{error}</div>}
          {result && (
            <ResultViewer 
              original={uploadedImage}
              result={result}
            />
          )}
        </section>

        <section className="history-section">
          <h2>Historique</h2>
          <History onReload={handleExecute} />
        </section>
      </main>
    </div>
  );
}

export default App;
```

### 7.2 Composant `ParametersForm.jsx`

```jsx
import React from 'react';

function ParametersForm({ algorithm, parameters, onChange }) {
  const handleChange = (paramName, value) => {
    onChange({
      ...parameters,
      [paramName]: value
    });
  };

  const renderParam = (param) => {
    switch (param.type) {
      case 'int':
      case 'float':
        return (
          <div key={param.name} className="param-field">
            <label htmlFor={param.name}>
              {param.label}
              {param.min !== undefined && ` (${param.min}–${param.max})`}
            </label>
            <input
              type="number"
              id={param.name}
              value={parameters[param.name] || param.default}
              min={param.min}
              max={param.max}
              step={param.step || (param.type === 'float' ? 0.1 : 1)}
              onChange={(e) => handleChange(param.name, parseFloat(e.target.value))}
            />
          </div>
        );

      case 'bool':
        return (
          <div key={param.name} className="param-field checkbox">
            <label>
              <input
                type="checkbox"
                checked={parameters[param.name] || param.default}
                onChange={(e) => handleChange(param.name, e.target.checked)}
              />
              {param.label}
            </label>
          </div>
        );

      case 'enum':
        return (
          <div key={param.name} className="param-field">
            <label htmlFor={param.name}>{param.label}</label>
            <select
              id={param.name}
              value={parameters[param.name] || param.default}
              onChange={(e) => handleChange(param.name, e.target.value)}
            >
              {param.values.map(v => (
                <option key={v} value={v}>{v}</option>
              ))}
            </select>
          </div>
        );

      case 'string':
        return (
          <div key={param.name} className="param-field">
            <label htmlFor={param.name}>{param.label}</label>
            <input
              type="text"
              id={param.name}
              value={parameters[param.name] || param.default || ''}
              onChange={(e) => handleChange(param.name, e.target.value)}
              placeholder={param.default}
            />
          </div>
        );

      case 'image':
        return (
          <div key={param.name} className="param-field">
            <label htmlFor={param.name}>{param.label}</label>
            <input
              type="file"
              id={param.name}
              accept=".pgm,.ppm,.png,.jpg,.jpeg"
              onChange={(e) => {
                // Upload + récupérer chemin serveur
                // handleChange(param.name, server_path)
              }}
            />
          </div>
        );

      default:
        return null;
    }
  };

  return (
    <form className="parameters-form">
      {algorithm.params.map(renderParam)}
    </form>
  );
}

export default ParametersForm;
```

### 7.3 Composant `ResultViewer.jsx` (avec slider avant/après)

```jsx
import React from 'react';
import ReactCompareImage from 'react-compare-image';

function ResultViewer({ original, result }) {
  const mainOutput = result.outputs.find(o => o.file.startsWith('result'));

  return (
    <div className="result-viewer">
      {/* Comparaison avant/après avec slider */}
      <div className="comparison">
        <h3>Comparaison avant/après</h3>
        <ReactCompareImage
          leftImage={original.url}
          rightImage={mainOutput?.url}
          sliderLineColor="#3b82f6"
        />
      </div>

      {/* Autres sorties */}
      <div className="outputs-grid">
        {result.outputs.map(output => (
          <div key={output.file} className="output-card">
            <h4>{output.label || output.file}</h4>
            {output.file.endsWith('.json') ? (
              <pre>{JSON.stringify(output.data, null, 2)}</pre>
            ) : (
              <img src={output.url} alt={output.label} />
            )}
            <div className="actions">
              <button onClick={() => window.open(output.download_url)}>
                Télécharger
              </button>
              <button onClick={() => useAsInput(output)}>
                Utiliser comme entrée
              </button>
            </div>
          </div>
        ))}
      </div>

      {/* Métadonnées */}
      <div className="metadata">
        <p><strong>Temps d'exécution :</strong> {result.execution_time_ms} ms</p>
        <p><strong>Algorithme :</strong> {result.algorithm_label}</p>
        <p><strong>Paramètres :</strong> {JSON.stringify(result.params)}</p>
      </div>
    </div>
  );
}

export default ResultViewer;
```

---

## 8. Base de données

### 8.1 Schéma SQLite

```sql
-- Fichier: app/database/schema.sql

CREATE TABLE IF NOT EXISTS images (
    id TEXT PRIMARY KEY,
    filename TEXT NOT NULL,
    upload_timestamp DATETIME DEFAULT CURRENT_TIMESTAMP,
    dimensions_json TEXT,  -- {"width": 512, "height": 512}
    channels INTEGER,
    format TEXT,
    pgm_path TEXT,  -- Chemin vers PGM/PPM converti
    original_path TEXT  -- Chemin vers upload original
);

CREATE TABLE IF NOT EXISTS executions (
    id TEXT PRIMARY KEY,
    timestamp DATETIME DEFAULT CURRENT_TIMESTAMP,
    image_id TEXT NOT NULL,
    algorithm_id TEXT NOT NULL,
    algorithm_label TEXT,
    algorithm_group TEXT,  -- M01, M02, etc.
    params_json TEXT,  -- {"ksize": 5, "sigma": 1.4}
    execution_time_ms INTEGER,
    status TEXT,  -- 'ok' ou 'error'
    error_code INTEGER,
    error_message TEXT,
    work_dir TEXT,  -- Dossier contenant les sorties
    outputs_json TEXT,  -- [{"file": "result.pgm", "label": "..."}]
    FOREIGN KEY (image_id) REFERENCES images(id)
);

CREATE INDEX idx_executions_timestamp ON executions(timestamp DESC);
CREATE INDEX idx_executions_image ON executions(image_id);
CREATE INDEX idx_executions_algorithm ON executions(algorithm_id);

CREATE TABLE IF NOT EXISTS pipelines (
    id TEXT PRIMARY KEY,
    name TEXT NOT NULL,
    description TEXT,
    created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
    steps_json TEXT  -- [{"algorithm": "gaussian", "params": {...}}, ...]
);
```

---

## 9. Utilitaires et scripts

### 9.1 Script de génération du registry (`tools/scan.py`)

```python
#!/usr/bin/env python3
"""
Génère registry.json en appelant --list sur tous les binaires
"""
import json
import subprocess
from pathlib import Path

ALGOS_DIR = Path(__file__).parent.parent / "algos"
OUTPUT = Path(__file__).parent.parent / "registry.json"

def scan_algorithms():
    registry = {"groups": []}
    
    for lot_dir in sorted(ALGOS_DIR.glob("m*")):
        if not lot_dir.is_dir():
            continue
        
        # Trouver le binaire
        bin_dir = lot_dir / "bin"
        binaries = list(bin_dir.glob("traitimg-*"))
        
        if not binaries:
            print(f"⚠️  {lot_dir.name}: pas de binaire trouvé")
            continue
        
        binary = binaries[0]
        
        # Appeler --list
        try:
            result = subprocess.run(
                [str(binary), "--list"],
                capture_output=True,
                text=True,
                timeout=5
            )
            
            if result.returncode != 0:
                print(f"❌ {lot_dir.name}: --list a échoué")
                continue
            
            manifest = json.loads(result.stdout)
            registry["groups"].append(manifest)
            print(f"✅ {manifest['group']}: {len(manifest['algorithms'])} algorithmes")
            
        except Exception as e:
            print(f"❌ {lot_dir.name}: erreur {e}")
    
    # Écrire registry.json
    with open(OUTPUT, 'w', encoding='utf-8') as f:
        json.dump(registry, f, indent=2, ensure_ascii=False)
    
    print(f"\n📄 Registry généré: {OUTPUT}")
    print(f"   Total: {sum(len(g['algorithms']) for g in registry['groups'])} algorithmes")

if __name__ == "__main__":
    scan_algorithms()
```

### 9.2 Script de validation (`tools/validate.py`)

```python
#!/usr/bin/env python3
"""
Valide qu'un lot respecte le contrat d'intégration
"""
import sys
import json
import subprocess
from pathlib import Path

def validate_lot(lot_path: Path):
    errors = []
    warnings = []
    
    # 1. Vérifier build.sh
    build_script = lot_path / "build.sh"
    if not build_script.exists():
        errors.append("build.sh manquant")
    elif not build_script.is_file() or not (build_script.stat().st_mode & 0o111):
        warnings.append("build.sh n'est pas exécutable")
    
    # 2. Trouver binaire
    bin_dir = lot_path / "bin"
    binaries = list(bin_dir.glob("traitimg-*"))
    if not binaries:
        errors.append("Aucun binaire dans bin/")
        return errors, warnings
    
    binary = binaries[0]
    
    # 3. Vérifier manifest.json
    manifest_path = lot_path / "manifest.json"
    if not manifest_path.exists():
        errors.append("manifest.json manquant")
        return errors, warnings
    
    with open(manifest_path) as f:
        manifest = json.load(f)
    
    # 4. Comparer --list avec manifest.json
    result = subprocess.run([str(binary), "--list"], capture_output=True, text=True)
    if result.returncode != 0:
        errors.append("--list a échoué")
    else:
        try:
            list_output = json.loads(result.stdout)
            if list_output != manifest:
                errors.append("--list != manifest.json")
        except json.JSONDecodeError:
            errors.append("--list ne produit pas de JSON valide")
    
    # 5. Tester chaque algorithme
    test_image = Path(__file__).parent.parent / "shared" / "images" / "lena.pgm"
    if not test_image.exists():
        warnings.append("Image de test manquante")
    else:
        for algo in manifest['algorithms']:
            result = subprocess.run(
                [str(binary), algo['id'], "--in", str(test_image), "--out", "/tmp/validate"],
                capture_output=True,
                timeout=10
            )
            if result.returncode != 0:
                errors.append(f"Algo {algo['id']} échoue sur image test")
    
    return errors, warnings

if __name__ == "__main__":
    if len(sys.argv) != 2:
        print("Usage: validate.py algos/mXX")
        sys.exit(1)
    
    lot_path = Path(sys.argv[1])
    errors, warnings = validate_lot(lot_path)
    
    if errors:
        print("❌ ERREURS:")
        for e in errors:
            print(f"   - {e}")
    
    if warnings:
        print("⚠️  AVERTISSEMENTS:")
        for w in warnings:
            print(f"   - {w}")
    
    if not errors:
        print("✅ Validation réussie")
        sys.exit(0)
    else:
        sys.exit(1)
```

---

## 10. Déploiement et tests

### 10.1 Installation locale

```bash
# 1. Backend Python
cd app/backend
python3 -m venv venv
source venv/bin/activate
pip install -r requirements.txt

# 2. Frontend React
cd ../frontend
npm install

# 3. Générer registry.json
cd ../..
python3 tools/scan.py

# 4. Initialiser la base de données
cd app/backend
python3 -c "from models.database import init_db; init_db()"

# 5. Lancer le backend (port 5000)
python3 app.py

# 6. Lancer le frontend (port 3000)
cd ../frontend
npm run dev
```

### 10.2 Dépendances Python (`requirements.txt`)

```
Flask==3.0.0
Flask-CORS==4.0.0
Pillow==10.1.0
numpy==1.26.2
imageio==2.33.0
```

### 10.3 Configuration npm (`package.json`)

```json
{
  "name": "traitement-image-frontend",
  "version": "1.0.0",
  "type": "module",
  "scripts": {
    "dev": "vite",
    "build": "vite build",
    "preview": "vite preview"
  },
  "dependencies": {
    "react": "^18.2.0",
    "react-dom": "^18.2.0",
    "react-compare-image": "^3.4.0",
    "axios": "^1.6.2"
  },
  "devDependencies": {
    "@vitejs/plugin-react": "^4.2.0",
    "vite": "^5.0.0",
    "tailwindcss": "^3.3.0"
  }
}
```

### 10.4 Docker (optionnel)

```dockerfile
# Dockerfile.backend
FROM python:3.11-slim

WORKDIR /app

COPY app/backend/requirements.txt .
RUN pip install --no-cache-dir -r requirements.txt

COPY app/backend/ .
COPY algos/ /app/algos/
COPY shared/ /app/shared/
COPY registry.json .

EXPOSE 5000
CMD ["python", "app.py"]
```

```yaml
# docker-compose.yml
version: '3.8'

services:
  backend:
    build:
      context: .
      dockerfile: Dockerfile.backend
    ports:
      - "5000:5000"
    volumes:
      - ./app/database:/app/database
      - ./app/uploads:/app/uploads
      - ./app/workdir:/app/workdir
  
  frontend:
    build:
      context: .
      dockerfile: Dockerfile.frontend
    ports:
      - "3000:80"
    depends_on:
      - backend
```

---

## 11. Sécurité

### 11.1 Risques identifiés

| Risque | Impact | Mitigation |
|--------|--------|------------|
| Injection de commande | Critique | Pas de `shell=True`, validation stricte des paramètres |
| Upload de fichiers malveillants | Élevé | Validation du format, limite de taille, scan antivirus optionnel |
| Path traversal | Élevé | Validation des chemins, pas de `../` |
| DoS via timeout | Moyen | Timeout 10s par exécution, limite de requêtes |
| Exécution arbitraire | Critique | Binaires signés, permissions restreintes |

### 11.2 Mesures de sécurité

```python
# 1. Validation stricte des paramètres
def validate_param_value(param_def, value):
    if param_def['type'] == 'int':
        try:
            v = int(value)
            if 'min' in param_def and v < param_def['min']:
                raise ValueError
            if 'max' in param_def and v > param_def['max']:
                raise ValueError
            return v
        except:
            raise ValueError(f"Invalid int: {value}")
    
    elif param_def['type'] == 'enum':
        if value not in param_def['values']:
            raise ValueError(f"Invalid enum: {value}")
        return value
    
    # ... autres types

# 2. Sanitization des chemins
def safe_path(base_dir, user_input):
    path = Path(base_dir) / user_input
    path = path.resolve()
    if not str(path).startswith(str(base_dir.resolve())):
        raise ValueError("Path traversal detected")
    return path

# 3. Limite de taille upload
app.config['MAX_CONTENT_LENGTH'] = 10 * 1024 * 1024  # 10 MB

# 4. Nettoyage des fichiers temporaires
@app.after_request
def cleanup_old_files(response):
    # Supprimer les fichiers > 24h dans workdir/
    cutoff = time.time() - 86400
    for path in Path(config.WORKDIR).glob("*"):
        if path.stat().st_mtime < cutoff:
            shutil.rmtree(path, ignore_errors=True)
    return response
```

---

## 12. Checklist de développement

### Phase 1 : Setup (Semaine 1)
- [ ] Créer structure `app/backend/` et `app/frontend/`
- [ ] Configurer environnement Python (venv)
- [ ] Initialiser projet React avec Vite
- [ ] Mettre à jour `.gitignore`
- [ ] Créer schéma SQLite
- [ ] Script `tools/scan.py` fonctionnel

### Phase 2 : Backend Core (Semaine 2)
- [ ] Service de lecture `registry.json`
- [ ] Service de conversion PGM/PPM ↔ PNG
- [ ] Service d'exécution des binaires
- [ ] Route `/api/algorithms` (liste)
- [ ] Route `/api/images/upload`
- [ ] Route `/api/execute`
- [ ] Gestion d'erreurs robuste

### Phase 3 : Frontend Core (Semaine 2-3)
- [ ] Composant `ImageUploader`
- [ ] Composant `AlgorithmSelector`
- [ ] Composant `ParametersForm` (génération dynamique)
- [ ] Composant `ResultViewer` (avant/après)
- [ ] Service API (`axios`)
- [ ] Gestion de l'état (useState/useContext)

### Phase 4 : Fonctionnalités avancées (Semaine 3)
- [ ] Historique des exécutions (DB + UI)
- [ ] Comparaison multi-résultats
- [ ] Pipeline de traitements
- [ ] Export de résultats (ZIP)
- [ ] Partage de liens

### Phase 5 : Tests et validation (Semaine 4)
- [ ] Tests unitaires backend (pytest)
- [ ] Tests d'intégration (tous les lots)
- [ ] Tests UI (Cypress ou Playwright)
- [ ] Validation de tous les 91 algorithmes
- [ ] Documentation utilisateur

### Phase 6 : Déploiement (Semaine 4)
- [ ] Dockerfile backend
- [ ] Dockerfile frontend
- [ ] docker-compose.yml
- [ ] Configuration production
- [ ] Guide d'installation pour le professeur

---

## 13. Références et ressources

### 13.1 Documentation officielle

- **React** : https://react.dev/
- **Vite** : https://vitejs.dev/
- **Flask** : https://flask.palletsprojects.com/
- **Pillow** : https://pillow.readthedocs.io/
- **SQLite** : https://www.sqlite.org/docs.html
- **Tailwind CSS** : https://tailwindcss.com/docs

### 13.2 Librairies clés

- **react-compare-image** : https://github.com/junkboy0315/react-compare-image
  - Composant de comparaison avant/après avec slider
  - Licence MIT

- **Sharp** (Node.js) : https://sharp.pixelplumbing.com/
  - Manipulation d'images haute performance
  - Alternative à Pillow pour Node.js

- **imageio** (Python) : https://imageio.readthedocs.io/
  - Lecture/écriture PGM/PPM natif
  - Utilisé par NumPy/SciPy

### 13.3 Tutoriels pertinents

- **Flask + React** : https://blog.miguelgrinberg.com/post/how-to-create-a-react--flask-project
- **File upload React** : https://react.dev/reference/react-dom/components/input#reading-the-uploaded-files
- **subprocess Python** : https://docs.python.org/3/library/subprocess.html
- **Dynamic forms React** : https://www.robinwieruch.de/react-dynamic-form/

### 13.4 Outils de debug

- **Postman** : Tester l'API backend
- **React DevTools** : Inspecter les composants
- **Flask Debug Toolbar** : Debug backend
- **jq** : Parser/formater JSON en ligne de commande

### 13.5 Validation

- **JSON Schema** : https://json-schema.org/
  - Pour valider `manifest.json`
  
- **Exemple de validation manifest** :
```python
import jsonschema

manifest_schema = {
    "type": "object",
    "required": ["schema", "group", "owner", "binary", "language", "algorithms"],
    "properties": {
        "schema": {"const": 1},
        "group": {"pattern": "^M(0[1-9]|1[0-2])$"},
        "algorithms": {
            "type": "array",
            "items": {
                "type": "object",
                "required": ["id", "label", "chapter", "summary", "status", "input", "outputs", "params"]
            }
        }
    }
}

jsonschema.validate(manifest_data, manifest_schema)
```

---

## Annexe A : Exemple de manifest.json complet

```json
{
  "schema": 1,
  "group": "M06",
  "owner": "Prénom Nom",
  "binary": "traitimg-m06",
  "language": "rust",
  "algorithms": [
    {
      "id": "median",
      "label": "Filtre médian",
      "chapter": 3,
      "summary": "Remplace chaque pixel par la médiane de son voisinage N×N. Robuste au bruit poivre et sel.",
      "status": "obligatoire",
      "input": "gray",
      "outputs": [
        {
          "file": "result.pgm",
          "type": "gray",
          "label": "Image filtrée"
        }
      ],
      "params": [
        {
          "name": "ksize",
          "label": "Taille du noyau",
          "type": "int",
          "default": 3,
          "min": 3,
          "max": 15,
          "step": 2
        },
        {
          "name": "border",
          "label": "Mode de bordure",
          "type": "enum",
          "values": ["zero", "replicate", "mirror"],
          "default": "replicate"
        }
      ]
    },
    {
      "id": "noise_gaussian",
      "label": "Bruit gaussien",
      "chapter": 3,
      "summary": "Ajoute un bruit gaussien N(mean, sigma²) avec le générateur imposé.",
      "status": "obligatoire",
      "input": "any",
      "outputs": [
        {
          "file": "result.pgm",
          "type": "gray",
          "label": "Image bruitée"
        }
      ],
      "params": [
        {
          "name": "sigma",
          "label": "Écart-type du bruit",
          "type": "float",
          "default": 20.0,
          "min": 0.0,
          "max": 100.0,
          "step": 1.0
        },
        {
          "name": "mean",
          "label": "Moyenne du bruit",
          "type": "float",
          "default": 0.0,
          "min": -128.0,
          "max": 128.0
        },
        {
          "name": "seed",
          "label": "Graine aléatoire",
          "type": "int",
          "default": 1234,
          "min": 1,
          "max": 999999
        }
      ]
    }
  ]
}
```

---

## Annexe B : Estimation du temps de développement

| Phase | Tâche | Heures estimées |
|-------|-------|-----------------|
| **Setup** | Structure projet, config | 4h |
| **Backend Core** | Routes API, services | 16h |
| **Frontend Core** | Composants de base | 20h |
| **Conversion images** | PGM/PPM ↔ PNG | 6h |
| **Exécution binaires** | Subprocess, timeout, parsing | 8h |
| **Formulaires dynamiques** | Génération depuis manifest | 10h |
| **Visualisation** | Avant/après, grille résultats | 8h |
| **Historique** | DB + UI | 6h |
| **Pipeline** | Builder + exécution séquentielle | 12h |
| **Comparaison** | Multi-résultats | 6h |
| **Tests** | Unitaires + intégration | 12h |
| **Déploiement** | Docker, docs | 6h |
| **Debug/Polish** | Corrections, UX | 10h |
| **TOTAL** | | **~124 heures** |

**Répartition recommandée** : 15-20h/semaine pendant 6-8 semaines

---

## Conclusion

Ce plan couvre tous les aspects de l'application web :

✅ **Architecture claire** (Frontend React + Backend Flask)  
✅ **Génération automatique** des formulaires depuis `manifest.json`  
✅ **Exécution sécurisée** des binaires avec timeout  
✅ **Conversion d'images** PGM/PPM ↔ PNG  
✅ **Historique** et comparaisons  
✅ **Pipeline** de traitements  
✅ **Documentation complète** avec références

**Prochaines étapes** :
1. Créer les dossiers `app/backend/` et `app/frontend/`
2. Mettre à jour `.gitignore`
3. Implémenter les services backend un par un
4. Tester chaque lot individuellement
5. Construire l'interface progressivement

Bonne chance pour le développement ! 🚀
