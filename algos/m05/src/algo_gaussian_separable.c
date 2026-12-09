/* gaussian_separable — même filtre gaussien que `gaussian`, calculé en deux
 * passes 1D (séparabilité) : d'abord horizontale (noyau 1×k), puis verticale
 * (noyau k×1). Coût O(2k) au lieu de O(k²) multiplications par pixel.
 * Le bord replicate est lui-même séparable, donc le résultat est identique
 * à la version 2D aux erreurs d'arrondi flottant près (cahier : ±1 niveau).
 * Paramètres : ksize (impair 3–31, défaut 5), sigma (0.1–10, défaut 1.0). */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "algos.h"
#include "conv.h"
#include "gauss.h"

int algo_gaussian_separable(Params *ps, const Plane *in, Plane **out) {
    int ksize;
    double sigma;
    if (gauss_params(ps, &ksize, &sigma)) return 2;
    if (!in) return 0;

    double k[GAUSS_KMAX];
    gauss_kernel_1d(k, ksize, sigma);

    Plane *tmp = plane_new(in->w, in->h);
    *out = plane_new(in->w, in->h);
    if (!tmp || !*out) {
        plane_free(tmp);
        plane_free(*out);
        *out = NULL;
        snprintf(ps->err, sizeof ps->err, "out of memory");
        return 5;
    }
    conv2d(in, tmp, k, ksize, 1, BORDER_REPLICATE);   /* passe horizontale */
    conv2d(tmp, *out, k, 1, ksize, BORDER_REPLICATE); /* passe verticale   */
    plane_free(tmp);
    return 0;
}

/* ------------------------------------------------------------------ */

int selftest_gaussian_separable(void) {
    int f = 0;

    /* le produit extérieur des noyaux 1D redonne le noyau 2D */
    double k1[9], k2[81];
    gauss_kernel_1d(k1, 9, 1.7);
    gauss_kernel_2d(k2, 9, 1.7);
    double err = 0.0;
    for (int v = 0; v < 9; v++)
        for (int u = 0; u < 9; u++) err = fmax(err, fabs(k1[v] * k1[u] - k2[v * 9 + u]));
    f += st_check(err < 1e-15, "gaussian_separable: g(u)·g(v) = G(u,v)");

    /* même résultat que la version 2D sur une image texturée, bords compris */
    Plane *in = plane_new(23, 17);
    for (int i = 0; i < 23 * 17; i++) in->d[i] = (double)((i * 97 + (i / 23) * 31) % 256);
    Params ps;
    memset(&ps, 0, sizeof ps);
    params_add(&ps, "ksize=7");
    params_add(&ps, "sigma=1.5");
    Plane *sep = NULL;
    int rc = algo_gaussian_separable(&ps, in, &sep);
    Plane *full = gauss_filter_2d(in, 7, 1.5);
    double d = 0.0;
    for (int i = 0; rc == 0 && i < 23 * 17; i++) d = fmax(d, fabs(sep->d[i] - full->d[i]));
    f += st_check(rc == 0 && d < 1e-9, "gaussian_separable: identique à gaussian 2D (écart < 1e-9)");
    plane_free(sep);
    plane_free(full);
    plane_free(in);

    memset(&ps, 0, sizeof ps);
    params_add(&ps, "ksize=33");
    f += st_check(algo_gaussian_separable(&ps, NULL, NULL) == 2, "gaussian_separable: rejette ksize > 31");
    return f;
}
