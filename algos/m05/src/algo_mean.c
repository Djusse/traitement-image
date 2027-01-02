/* algo_mean.c — filtre moyenneur k×k (chapitre 3, filtrage linéaire).
 *
 * Tous les coefficients valent 1/k² : chaque pixel est remplacé par la
 * moyenne de son voisinage k×k. Lisse l'image, réduit le bruit, mais
 * floute aussi les contours (d'autant plus que k est grand).
 *
 * Bord : replicate (défaut du §4), via le moteur commun conv.c.          */
#include "m05.h"

/* Remplit k (ksize×ksize) avec 1/ksize². */
void mean_kernel(double *k, int ksize) {
    int n = ksize * ksize;
    for (int i = 0; i < n; i++) k[i] = 1.0 / n;
}

static const ParamSpec MEAN_PARAMS[] = {
    { .name = "ksize", .type = PT_INT, .def = "3", .bounded = 1, .min = 3, .max = 15 },
};

static int run_mean(const Image *in, const Params *p, Ctx *ctx) {
    int ksize = (int)params_num(p, "ksize");
    if (ksize % 2 == 0)
        return ctx_fail(ctx, RC_ARGS, "ksize must be odd (got %d)", ksize);

    double k[15 * 15];
    mean_kernel(k, ksize);

    Image *out = conv_image(in, k, ksize, ksize, BORDER_REPLICATE);
    if (!out) return ctx_fail(ctx, RC_INTERNAL, "out of memory");
    int rc = ctx_write_image(ctx, "result", out);
    img_free(out);
    return rc;
}

const Algo ALGO_MEAN = {
    .id       = "mean",
    .input    = IN_ANY,
    .params   = MEAN_PARAMS,
    .n_params = 1,
    .run      = run_mean,
};
