/* algo_gaussian_separable.c — filtre gaussien en deux passes 1D
 * (chapitre 3, séparabilité).
 *
 * La gaussienne 2D est un produit de deux gaussiennes 1D :
 *     exp(−(u²+v²)/2σ²) = exp(−u²/2σ²) · exp(−v²/2σ²)
 * Le noyau k×k est donc le produit extérieur g·gᵀ d'un vecteur g de
 * taille k. On filtre d'abord chaque ligne avec g (noyau 1×k), puis chaque
 * colonne du résultat avec g (noyau k×1) : 2k multiplications par pixel au
 * lieu de k².
 *
 * Le résultat intermédiaire reste en double (Plane) : on n'arrondit qu'une
 * fois, à la fin, comme gaussian. Avec des bords répliqués (le bord se
 * traite séparément en x et en y), le résultat est mathématiquement égal
 * à gaussian ; seuls les derniers bits des calculs flottants diffèrent. */
#include "m05.h"
#include <math.h>

/* Remplit g (ksize valeurs) avec la gaussienne 1D normalisée (somme 1). */
void gaussian_kernel_1d(double *g, int ksize, double sigma) {
    int c = (ksize - 1) / 2;
    double two_s2 = 2.0 * sigma * sigma, sum = 0.0;
    for (int u = 0; u < ksize; u++) {
        double d = u - c;
        g[u] = exp(-(d * d) / two_s2);
        sum += g[u];
    }
    for (int u = 0; u < ksize; u++) g[u] /= sum;
}

/* Flou gaussien d'un plan en double, sans aucun arrondi : réutilisé par
 * sharpen, qui a besoin du flou exact avant de le soustraire. */
Plane *gaussian_separable_plane(const Plane *in, int ksize, double sigma) {
    double g[15];
    gaussian_kernel_1d(g, ksize, sigma);
    Plane *h = conv2d(in, g, ksize, 1, BORDER_REPLICATE);        /* lignes   */
    Plane *v = h ? conv2d(h, g, 1, ksize, BORDER_REPLICATE) : NULL;   /* colonnes */
    plane_free(h);
    return v;
}

Image *gaussian_separable_image(const Image *in, int ksize, double sigma) {
    Image *out = img_new(in->w, in->h, in->c);
    if (!out) return NULL;
    for (int ch = 0; ch < in->c; ch++) {
        Plane *p = plane_from_image(in, ch);
        Plane *v = p ? gaussian_separable_plane(p, ksize, sigma) : NULL;
        plane_free(p);
        if (!v) { img_free(out); return NULL; }
        plane_to_image(v, out, ch);   /* seul arrondi, à la fin */
        plane_free(v);
    }
    return out;
}

static const ParamSpec GAUSSIAN_SEPARABLE_PARAMS[] = {
    { .name = "ksize", .type = PT_INT,   .def = "5",   .bounded = 1, .min = 3,   .max = 15 },
    { .name = "sigma", .type = PT_FLOAT, .def = "1.0", .bounded = 1, .min = 0.1, .max = 10 },
};

static int run_gaussian_separable(const Image *in, const Params *p, Ctx *ctx) {
    int ksize = (int)params_num(p, "ksize");
    if (ksize % 2 == 0)
        return ctx_fail(ctx, RC_ARGS, "ksize must be odd (got %d)", ksize);

    Image *out = gaussian_separable_image(in, ksize, params_num(p, "sigma"));
    if (!out) return ctx_fail(ctx, RC_INTERNAL, "out of memory");
    int rc = ctx_write_image(ctx, "result", out);
    img_free(out);
    return rc;
}

const Algo ALGO_GAUSSIAN_SEPARABLE = {
    .id       = "gaussian_separable",
    .input    = IN_ANY,
    .params   = GAUSSIAN_SEPARABLE_PARAMS,
    .n_params = 2,
    .run      = run_gaussian_separable,
};
