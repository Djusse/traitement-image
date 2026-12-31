#include "fft.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// Trouve la puissance de 2 supérieure ou égale à n
int next_power_of_2(int n) {
    int p = 1;
    while (p < n) p *= 2;
    return p;
}

// Crée une image complexe
ComplexImage *complex_image_new(int w, int h) {
    ComplexImage *ci = (ComplexImage *)malloc(sizeof(ComplexImage));
    if (!ci) return NULL;
    ci->w = w;
    ci->h = h;
    ci->data = (Complex *)calloc(w * h, sizeof(Complex));
    if (!ci->data) {
        free(ci);
        return NULL;
    }
    return ci;
}

void complex_image_free(ComplexImage *ci) {
    if (ci) {
        free(ci->data);
        free(ci);
    }
}

// FFT 1D Cooley-Tukey radix-2
// Si inverse=1, fait l'IFFT
void fft_1d(Complex *data, int n, int inverse) {
    if (n <= 1) return;
    
    // Bit reversal permutation
    int j = 0;
    for (int i = 0; i < n - 1; i++) {
        if (i < j) {
            Complex temp = data[i];
            data[i] = data[j];
            data[j] = temp;
        }
        int k = n / 2;
        while (k <= j) {
            j -= k;
            k /= 2;
        }
        j += k;
    }
    
    // FFT par étapes (Cooley-Tukey)
    for (int step = 2; step <= n; step *= 2) {
        double angle = 2.0 * M_PI / step * (inverse ? 1 : -1);
        Complex wn = {cos(angle), sin(angle)};
        
        for (int k = 0; k < n; k += step) {
            Complex w = {1.0, 0.0};
            for (int j = 0; j < step / 2; j++) {
                Complex t = data[k + j + step / 2];
                Complex temp;
                temp.real = w.real * t.real - w.imag * t.imag;
                temp.imag = w.real * t.imag + w.imag * t.real;
                
                data[k + j + step / 2].real = data[k + j].real - temp.real;
                data[k + j + step / 2].imag = data[k + j].imag - temp.imag;
                
                data[k + j].real += temp.real;
                data[k + j].imag += temp.imag;
                
                // w = w * wn
                double w_real = w.real * wn.real - w.imag * wn.imag;
                double w_imag = w.real * wn.imag + w.imag * wn.real;
                w.real = w_real;
                w.imag = w_imag;
            }
        }
    }
    
    // Normalisation pour IFFT
    if (inverse) {
        for (int i = 0; i < n; i++) {
            data[i].real /= n;
            data[i].imag /= n;
        }
    }
}

// FFT 2D forward (image -> domaine fréquentiel)
ComplexImage *fft_2d_forward(const Image *img) {
    if (!img || img->c != 1) return NULL;
    
    // Zero-padding vers des puissances de 2
    int padded_w = next_power_of_2(img->w);
    int padded_h = next_power_of_2(img->h);
    
    ComplexImage *ci = complex_image_new(padded_w, padded_h);
    if (!ci) return NULL;
    
    // Copier l'image avec zero-padding
    for (int y = 0; y < img->h; y++) {
        for (int x = 0; x < img->w; x++) {
            ci->data[y * padded_w + x].real = img_get(img, x, y, 0);
            ci->data[y * padded_w + x].imag = 0.0;
        }
    }
    
    // FFT sur les lignes
    Complex *row = (Complex *)malloc(padded_w * sizeof(Complex));
    if (!row) {
        complex_image_free(ci);
        return NULL;
    }
    
    for (int y = 0; y < padded_h; y++) {
        memcpy(row, &ci->data[y * padded_w], padded_w * sizeof(Complex));
        fft_1d(row, padded_w, 0);
        memcpy(&ci->data[y * padded_w], row, padded_w * sizeof(Complex));
    }
    free(row);
    
    // FFT sur les colonnes
    Complex *col = (Complex *)malloc(padded_h * sizeof(Complex));
    if (!col) {
        complex_image_free(ci);
        return NULL;
    }
    
    for (int x = 0; x < padded_w; x++) {
        for (int y = 0; y < padded_h; y++) {
            col[y] = ci->data[y * padded_w + x];
        }
        fft_1d(col, padded_h, 0);
        for (int y = 0; y < padded_h; y++) {
            ci->data[y * padded_w + x] = col[y];
        }
    }
    free(col);
    
    return ci;
}

// FFT 2D inverse (domaine fréquentiel -> image)
Image *fft_2d_inverse(const ComplexImage *ci, int orig_w, int orig_h) {
    if (!ci) return NULL;
    
    // Copier les données complexes
    ComplexImage *temp = complex_image_new(ci->w, ci->h);
    if (!temp) return NULL;
    memcpy(temp->data, ci->data, ci->w * ci->h * sizeof(Complex));
    
    // IFFT sur les colonnes
    Complex *col = (Complex *)malloc(ci->h * sizeof(Complex));
    if (!col) {
        complex_image_free(temp);
        return NULL;
    }
    
    for (int x = 0; x < ci->w; x++) {
        for (int y = 0; y < ci->h; y++) {
            col[y] = temp->data[y * ci->w + x];
        }
        fft_1d(col, ci->h, 1);
        for (int y = 0; y < ci->h; y++) {
            temp->data[y * ci->w + x] = col[y];
        }
    }
    free(col);
    
    // IFFT sur les lignes
    Complex *row = (Complex *)malloc(ci->w * sizeof(Complex));
    if (!row) {
        complex_image_free(temp);
        return NULL;
    }
    
    for (int y = 0; y < ci->h; y++) {
        memcpy(row, &temp->data[y * ci->w], ci->w * sizeof(Complex));
        fft_1d(row, ci->w, 1);
        memcpy(&temp->data[y * ci->w], row, ci->w * sizeof(Complex));
    }
    free(row);
    
    // Créer l'image de sortie (recadrée aux dimensions d'origine)
    Image *result = img_new(orig_w, orig_h, 1);
    if (!result) {
        complex_image_free(temp);
        return NULL;
    }
    
    // Copier et clamper
    for (int y = 0; y < orig_h; y++) {
        for (int x = 0; x < orig_w; x++) {
            double val = temp->data[y * ci->w + x].real;
            img_set(result, x, y, 0, val);
        }
    }
    
    complex_image_free(temp);
    return result;
}

// Génère l'image du spectre : log(1 + |F|) normalisé sur 0-255
void generate_spectrum(const ComplexImage *ci, Image *spectrum) {
    if (!ci || !spectrum) return;
    
    // Calculer le spectre et trouver min/max
    double *magnitudes = (double *)malloc(ci->w * ci->h * sizeof(double));
    if (!magnitudes) return;
    
    double max_mag = 0.0;
    for (int i = 0; i < ci->w * ci->h; i++) {
        double mag = sqrt(ci->data[i].real * ci->data[i].real + 
                         ci->data[i].imag * ci->data[i].imag);
        magnitudes[i] = log(1.0 + mag);
        if (magnitudes[i] > max_mag) max_mag = magnitudes[i];
    }
    
    // Normaliser sur 0-255
    if (max_mag > 0.0) {
        for (int y = 0; y < spectrum->h; y++) {
            for (int x = 0; x < spectrum->w; x++) {
                double val = (magnitudes[y * ci->w + x] / max_mag) * 255.0;
                img_set(spectrum, x, y, 0, val);
            }
        }
    }
    
    free(magnitudes);
}

// Génère l'image de phase : atan2(imag, real) remappée sur 0-255
void generate_phase(const ComplexImage *ci, Image *phase) {
    if (!ci || !phase) return;
    
    for (int y = 0; y < phase->h; y++) {
        for (int x = 0; x < phase->w; x++) {
            Complex c = ci->data[y * ci->w + x];
            double angle = atan2(c.imag, c.real);  // [-π, π]
            // Remapper vers [0, 255]
            double val = (angle / (2.0 * M_PI) + 0.5) * 255.0;
            img_set(phase, x, y, 0, val);
        }
    }
}

// Génère les images réelle et imaginaire avec décalage +128
void generate_real_imag(const ComplexImage *ci, Image *real_img, Image *imag_img) {
    if (!ci || !real_img || !imag_img) return;
    
    for (int y = 0; y < ci->h; y++) {
        for (int x = 0; x < ci->w; x++) {
            Complex c = ci->data[y * ci->w + x];
            img_set(real_img, x, y, 0, c.real + 128.0);
            img_set(imag_img, x, y, 0, c.imag + 128.0);
        }
    }
}

// Décalage FFT : inverse les 4 quadrants
void fft_shift(Image *img) {
    if (!img) return;
    
    int hw = img->w / 2;
    int hh = img->h / 2;
    
    // Swap quadrants: Q1 <-> Q3, Q2 <-> Q4
    for (int y = 0; y < hh; y++) {
        for (int x = 0; x < hw; x++) {
            for (int c = 0; c < img->c; c++) {
                // Q1 (haut-gauche) <-> Q3 (bas-droite)
                double tmp = img_get(img, x, y, c);
                double val = img_get(img, x + hw, y + hh, c);
                img_set(img, x, y, c, val);
                img_set(img, x + hw, y + hh, c, tmp);
                
                // Q2 (haut-droite) <-> Q4 (bas-gauche)
                tmp = img_get(img, x + hw, y, c);
                val = img_get(img, x, y + hh, c);
                img_set(img, x + hw, y, c, val);
                img_set(img, x, y + hh, c, tmp);
            }
        }
    }
}

// === Filtres spectraux ===

// Crée un masque de filtre passe-bas
Image *create_lowpass_mask(int w, int h, double cutoff, FilterType type, int order) {
    Image *mask = img_new(w, h, 1);
    if (!mask) return NULL;
    
    // Centre du spectre
    double cx = w / 2.0;
    double cy = h / 2.0;
    
    // Fréquence de Nyquist (distance maximale du centre)
    double max_freq = sqrt(cx * cx + cy * cy);
    double cutoff_freq = cutoff * max_freq;
    
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            // Distance au centre
            double dx = x - cx;
            double dy = y - cy;
            double dist = sqrt(dx * dx + dy * dy);
            
            double value = 0.0;
            
            switch (type) {
                case FILTER_IDEAL:
                    // Disque dur : 1 si dist <= cutoff, 0 sinon
                    value = (dist <= cutoff_freq) ? 255.0 : 0.0;
                    break;
                    
                case FILTER_GAUSSIAN:
                    // Gaussien : exp(-dist²/(2σ²))
                    // σ = cutoff_freq pour avoir 50% à la fréquence de coupure
                    value = 255.0 * exp(-(dist * dist) / (2.0 * cutoff_freq * cutoff_freq));
                    break;
                    
                case FILTER_BUTTERWORTH:
                    // Butterworth : 1 / (1 + (dist/cutoff)^(2n))
                    if (cutoff_freq > 0.0) {
                        double ratio = dist / cutoff_freq;
                        value = 255.0 / (1.0 + pow(ratio, 2.0 * order));
                    } else {
                        value = 255.0;
                    }
                    break;
            }
            
            img_set(mask, x, y, 0, value);
        }
    }
    
    return mask;
}

// Crée un masque de filtre passe-haut (inverse du passe-bas)
Image *create_highpass_mask(int w, int h, double cutoff, FilterType type, int order) {
    // Créer le masque passe-bas
    Image *lowpass = create_lowpass_mask(w, h, cutoff, type, order);
    if (!lowpass) return NULL;
    
    // Inverser : passe-haut = 1 - passe-bas
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            double val = img_get(lowpass, x, y, 0);
            img_set(lowpass, x, y, 0, 255.0 - val);
        }
    }
    
    return lowpass; // Réutilise la même image
}

// Applique un masque à une image complexe (multiplication point par point)
void apply_mask_to_complex(ComplexImage *ci, const Image *mask) {
    if (!ci || !mask) return;
    if (mask->w != ci->w || mask->h != ci->h) return;
    
    for (int y = 0; y < ci->h; y++) {
        for (int x = 0; x < ci->w; x++) {
            // Facteur de multiplication (0-1)
            double factor = img_get(mask, x, y, 0) / 255.0;
            
            ci->data[y * ci->w + x].real *= factor;
            ci->data[y * ci->w + x].imag *= factor;
        }
    }
}

