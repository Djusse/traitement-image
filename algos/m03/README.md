# M03 - Arithmétique et logique entre images

## Langage
C

## Compilation
gcc -std=c11 -Wall -Wextra -O2 -I .\shared\imgio .\algos\m03\src\main.c .\shared\imgio\imgio.c -lm -o .\algos\m03\bin\traitimg-m03.exe

## Utilisation
traitimg-m03 <algo> --in <image> --out <dossier> [--param nom=valeur]

## Algorithmes
- logic_and : ET logique
- logic_or : OU logique
- logic_xor : OU exclusif
- logic_not : complément logique
- add : addition saturée
- sub : soustraction
- mul : multiplication
- blend : combinaison pondérée
- average : moyenne de plusieurs images

## Paramètres
- ref : deuxième image
- refs : liste d'images pour average
- threshold : seuil de binarisation (128 par défaut)
- ratio : coefficient de multiplication (1.5 par défaut)
- alpha : poids de la première image (0.5 par défaut)
- absolute : différence absolue si true

Formats pris en charge : PGM et PPM.
