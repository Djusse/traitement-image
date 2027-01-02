/* algo_gaussian.c — filtre gaussien 2D (chapitre 3, filtrage linéaire).
 *
 * Noyau calculé depuis sigma :
 *     G(u,v) = exp(−(u² + v²) / (2σ²))      u, v ∈ [−c, c], c = (k−1)/2
 * puis normalisé pour que la somme fasse 1 (luminosité conservée).
 *
 * Contrairement au moyenneur, les voisins proches pèsent plus que les
 * lointains : le lissage est plus doux et floute moins les contours.
 * Bord : replicate (défaut du §4), via le moteur commun conv.c.          */
#include "m05.h"
#include <math.h>

/* Remplit k (ksize×ksize, ligne par ligne) avec la gaussienne normalisée. */
void gaussian_kernel_2d(double *k, int ksize, double sigma) {
    int c = (ksize - 1) / 2;
    double two_s2 = 2.0 * sigma * sigma, sum = 0.0;
    for (int v = 0; v < ksize; v++)
        for (int u = 0; u < ksize; u++) {
            double dx = u - c, dy = v - c;
            double g = exp(-(dx * dx + dy * dy) / two_s2);
            k[v * ksize + u] = g;
            sum += g;
        }
    for (int i = 0; i < ksize * ksize; i++) k[i] /= sum;
}

static const ParamSpec GAUSSIAN_PARAMS[] = {
    { .name = "ksize", .type = PT_INT,   .def = "5",   .bounded = 1, .min = 3,   .max = 15 },
    { .name = "sigma", .type = PT_FLOAT, .def = "1.0", .bounded = 1, .min = 0.1, .max = 10 },
};

static int run_gaussian(const Image *in, const Params *p, Ctx *ctx) {
    int ksize = (int)params_num(p, "ksize");
    if (ksize % 2 == 0)
        return ctx_fail(ctx, RC_ARGS, "ksize must be odd (got %d)", ksize);
    double sigma = params_num(p, "sigma");

    double k[15 * 15];
    gaussian_kernel_2d(k, ksize, sigma);

    Image *out = conv_image(in, k, ksize, ksize, BORDER_REPLICATE);
    if (!out) return ctx_fail(ctx, RC_INTERNAL, "out of memory");
    int rc = ctx_write_image(ctx, "result", out);
    img_free(out);
    return rc;
}

const Algo ALGO_GAUSSIAN = {
    .id       = "gaussian",
    .input    = IN_ANY,
    .params   = GAUSSIAN_PARAMS,
    .n_params = 2,
    .run      = run_gaussian,
};
