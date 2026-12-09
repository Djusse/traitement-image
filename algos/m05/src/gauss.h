#ifndef M05_GAUSS_H
#define M05_GAUSS_H

#include "params.h"
#include "plane.h"

#define GAUSS_KMAX 31

/* Lit et valide ksize (impair 3–31, défaut 5) et sigma (0.1–10, défaut 1.0). */
int gauss_params(Params *ps, int *ksize, double *sigma);

/* Noyau 2D ksize×ksize : G(u,v) = exp(−(u²+v²)/(2σ²)), normalisé à 1.
 * k doit contenir ksize² valeurs. */
void gauss_kernel_2d(double *k, int ksize, double sigma);

/* Noyau 1D de taille ksize : g(u) = exp(−u²/(2σ²)), normalisé à 1.
 * Le noyau 2D est le produit g(u)·g(v) : la gaussienne est séparable. */
void gauss_kernel_1d(double *k, int ksize, double sigma);

/* Filtre gaussien 2D (bord replicate). Retourne NULL si erreur mémoire. */
Plane *gauss_filter_2d(const Plane *in, int ksize, double sigma);

#endif
