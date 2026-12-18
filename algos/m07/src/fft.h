#ifndef FFT_H
#define FFT_H

#include "imgio.h"

// Structure pour stocker les nombres complexes
typedef struct {
    double real;
    double imag;
} Complex;

// Structure pour stocker une image complexe (après FFT)
typedef struct {
    int w, h;           // dimensions (paddées à des puissances de 2)
    Complex *data;      // données complexes (w * h éléments)
} ComplexImage;

// Utilitaires
int next_power_of_2(int n);
ComplexImage *complex_image_new(int w, int h);
void complex_image_free(ComplexImage *ci);

// FFT 1D (Cooley-Tukey radix-2)
void fft_1d(Complex *data, int n, int inverse);

// FFT 2D forward et inverse
ComplexImage *fft_2d_forward(const Image *img);
Image *fft_2d_inverse(const ComplexImage *ci, int orig_w, int orig_h);

// Génération des images de sortie pour la FFT
void generate_spectrum(const ComplexImage *ci, Image *spectrum);
void generate_phase(const ComplexImage *ci, Image *phase);
void generate_real_imag(const ComplexImage *ci, Image *real_img, Image *imag_img);

// Décalage FFT (swap quadrants)
void fft_shift(Image *img);

// === Filtres spectraux ===

typedef enum {
    FILTER_IDEAL,
    FILTER_GAUSSIAN,
    FILTER_BUTTERWORTH
} FilterType;

// Crée un masque de filtre passe-bas
Image *create_lowpass_mask(int w, int h, double cutoff, FilterType type, int order);

// Crée un masque de filtre passe-haut
Image *create_highpass_mask(int w, int h, double cutoff, FilterType type, int order);

// Applique un masque à une image complexe
void apply_mask_to_complex(ComplexImage *ci, const Image *mask);

#endif
