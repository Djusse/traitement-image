# M07 — Transformée de Fourier et filtrage spectral

**Responsable** : Emmanuella Mbiake  
**Langage** : C  
**Chapitre du cours** : 4

## Algorithmes implémentés

### Obligatoires
- `fft` : Transformée de Fourier 2D (FFT radix-2 avec zero-padding)
- `ifft` : Transformée inverse
- `fft_shift` : Décalage des quadrants (fréquence nulle au centre)
- `spectral_lowpass` : Filtre passe-bas (ideal/gaussian/butterworth)
- `spectral_highpass` : Filtre passe-haut
- `spectral_notch` : Filtre coupe-bande

### Bonus
- `spectral_boost` : Rehaussement par passe-haut
- `fft_roundtrip` : Test de validation FFT/IFFT

## Contraintes
- Taille maximale : 1024×1024
- FFT radix-2 avec zero-padding vers puissance de 2
- Temps d'exécution cible : < 5s sur 512×512

## Exemples d'utilisation

```bash
# FFT
./bin/traitimg-m07 fft --in tests/images/test_gray.pgm --out /tmp/out

# IFFT
./bin/traitimg-m07 ifft --in /tmp/out/fft_real.pgm --out /tmp/out2 \
    --param imag=/tmp/out/fft_imag.pgm

# Filtre passe-bas gaussien
./bin/traitimg-m07 spectral_lowpass --in tests/images/test_gray.pgm --out /tmp/out \
    --param cutoff=0.2 --param type=gaussian

# Filtre passe-haut Butterworth ordre 2
./bin/traitimg-m07 spectral_highpass --in tests/images/test_gray.pgm --out /tmp/out \
    --param cutoff=0.15 --param type=butterworth --param order=2
```

## Build

```bash
./build.sh
```

## Tests

```bash
./tests/run_tests.sh
./bin/traitimg-m07 selftest
```

## Notes d'implémentation

- **Padding** : zero-padding vers puissance de 2 supérieure (largeur et hauteur indépendamment)
- **Phase** : remappée de [-π,π] vers [0,255] avec `(phase/(2π)+0.5)×255`
- **Parties réelle/imaginaire** : décalées de +128 pour affichage
- **FFT** : algorithme Cooley-Tukey radix-2
- **Déterminisme** : garanti (pas d'aléatoire)

## Limitations connues

- Images uniquement en niveaux de gris
- Dimensions limitées à 1024×1024
- FFT radix-2 uniquement (dimensions paddées à des puissances de 2)
