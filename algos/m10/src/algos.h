#ifndef M10_ALGOS_H
#define M10_ALGOS_H

#include "util.h"

/* ---- Algorithmes (un par id du manifeste). Retournent 0 ou un code d'erreur. ---- */
int algo_threshold(Ctx *c, const Image *in, const ParamList *ps);
int algo_threshold_multi(Ctx *c, const Image *in, const ParamList *ps);
int algo_otsu(Ctx *c, const Image *in, const ParamList *ps);
int algo_isodata(Ctx *c, const Image *in, const ParamList *ps);
int algo_threshold_optimal(Ctx *c, const Image *in, const ParamList *ps);
int algo_threshold_adaptive(Ctx *c, const Image *in, const ParamList *ps);
int algo_kmeans(Ctx *c, const Image *in, const ParamList *ps);

/* ---- Noyaux de calcul purs (réutilisés par le selftest) ---- */

/* Otsu : balaie T = 1..255 (classe 1 = [0,T-1], classe 2 = [T,255]) et
 * minimise sigma_w^2 = P1*s1^2 + P2*s2^2. Égalité -> plus petit T.
 * Image constante (aucune coupure valide) : retourne 0. */
int otsu_threshold(const long long h[256], double *sigma_w);

/* Isodata : T0 = moyenne, T <- (mu1+mu2)/2 jusqu'à |dT| < 1 ou max_iter. */
double isodata_threshold(const long long h[256], int max_iter, int *iterations);

/* Seuillage optimal : mélange de deux gaussiennes ajusté sur l'histogramme (EM),
 * puis T minimisant P(err) = P1*E1 + P2*E2. */
typedef struct {
    int T;
    double p1, mu1, sigma1;
    double p2, mu2, sigma2;
    double p_error;
    int em_iterations;
    int degenerate;            /* 1 si l'histogramme n'a qu'une seule valeur */
} OptimalFit;
int optimal_threshold(const long long h[256], OptimalFit *fit);

/* k-moyennes sur n points de dimension d (1 ou 3), données 8 bits entrelacées.
 * Initialisation k-means++ avec le RNG imposé.
 * centers : [k][3] ; labels : n entiers. Retourne 0 ou un code d'erreur. */
int kmeans_cluster(const unsigned char *data, size_t n, int d, int k,
                   int max_iter, uint32_t seed,
                   double centers[16][3], int *labels,
                   int *iterations, int *converged);

#endif
