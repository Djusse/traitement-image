# Code de référence `imgio`

Ce dossier contient le code de référence pour la lecture/écriture d'images PGM/PPM.

## 📦 Contenu (fourni par M01)

- `imgio.h` / `imgio.c` : version C
- `imgio.rs` : version Rust

## 🔒 Lecture seule

**Ne modifie pas ces fichiers.** Copie-les dans ton dossier `algos/mXX/src/`.

## ✅ Garanties

- Lit PGM P5/P2 (gris) et PPM P6/P3 (couleur)
- Écrit PGM P5 et PPM P6
- Gère les commentaires et espaces multiples
- Conventions identiques C/Rust (mêmes résultats)

## 🐛 Correction à recopier (`imgio.c`)

La première version sautait tous les blancs après l'en-tête et refusait donc une
image P5/P6 valide dont le premier octet vaut 9, 10, 13, 32 ou 35. Le fichier de
ce dossier est corrigé. Si ta copie date d'avant, refais-la :

```bash
cp shared/imgio/imgio.c algos/mXX/src/
```

## 📝 Responsable

**Membre M01** : fournit ces fichiers lors du jalon S1.
