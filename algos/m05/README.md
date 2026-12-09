# M05 — Convolution et filtres linéaires

**Responsable :** Darelle Hapket · **Langage :** C (C11, aucune dépendance) · **Chapitre du cours :** 3

## Compilation et tests

```bash
cd algos/m05
./build.sh                 # produit bin/traitimg-m05
bin/traitimg-m05 --list    # manifeste JSON
bin/traitimg-m05 selftest  # auto-tests (résumé sur stderr)
tests/run_tests.sh         # cas de tests/cases.json + cas d'erreur du contrat
```

## Algorithmes

| id | Statut | Description | Paramètres |
|---|---|---|---|

## Conventions appliquées

- Calcul interne en `double`, conversion 8 bits uniquement à l'écriture (clamp 0–255, arrondi `(int)(v+0.5)`).
- Entrée `any` : une image RVB est convertie en gris (BT.601 `0.299R + 0.587G + 0.114B`) avant filtrage ; la sortie est toujours `result.pgm`.
- Tout paramètre invalide, hors bornes ou inconnu est rejeté avec le code `2` (jamais corrigé silencieusement).

## Organisation

```
src/main.c      contrat CLI (--list, --help, selftest, codes retour, stdout JSON)
src/params.c    lecture/validation des --param
src/plane.c     plan de calcul en double, conversions image <-> plan
src/imgio.c     copie du code de référence shared/imgio (non modifiée)
tests/          images, cas de test, sorties attendues, run_tests.sh
```
