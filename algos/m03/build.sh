# M03 - Arithm?tique et logique entre images

## Langage
C

## Compilation sous Windows (depuis la racine du d?p?t)

```powershell
gcc -std=c11 -Wall -Wextra -O2 -I .\shared\imgio .\algos\m03\src\main.c .\shared\imgio\imgio.c -lm -o .\algos\m03\bin\traitimg-m03.exe

## 3. Cr?er le script de compilation Linux

```powershell
@'
#!/bin/sh
set -e

mkdir -p bin
gcc -std=c11 -Wall -Wextra -O2 \
  -I ../../shared/imgio \
  src/main.c ../../shared/imgio/imgio.c \
  -lm -o bin/traitimg-m03

echo "Compilation M03 terminee."
