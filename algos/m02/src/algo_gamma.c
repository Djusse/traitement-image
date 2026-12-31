/* algo_gamma.c — Correction gamma (cours, chapitre 2, « transformation
 * non linéaire »).
 *
 *     out = 255 · (in / 255)^γ
 *
 *   γ < 1 : éclaircit (les tons sombres sont étirés)
 *   γ = 1 : identité
 *   γ > 1 : assombrit (les tons clairs sont étirés)
 *
 * Le cours part de la réponse d'un écran I = k·n^γ et corrige avec
 * n' = n^(1/γ) ; le cahier des charges impose la forme directe ci-dessus :
 * pour compenser un écran de gamma 2.2, on passe donc γ = 1/2.2 ≈ 0.45.
 *
 * Transformation ponctuelle -> LUT de 256 entrées. Calcul en double,
 * arrondi (int)(v + 0.5) et clamp 0..255 uniquement à la fin (§4).
 * Sur une image couleur, la même LUT s'applique à chaque canal.
 */
#include "m02.h"

#include <math.h>

Image *m02_gamma(const Image *in, double gamma) {
    Image *out = img_new(in->w, in->h, in->c);
    if (!out) return NULL;

    unsigned char lut[256];
    for (int v = 0; v < 256; v++) {
        double r = 255.0 * pow(v / 255.0, gamma);
        int iv = (int)(r + 0.5);
        lut[v] = (unsigned char)img_clampi(iv, 0, 255);
    }

    size_t n = (size_t)in->w * (size_t)in->h * (size_t)in->c;
    for (size_t i = 0; i < n; i++) out->px[i] = lut[in->px[i]];
    return out;
}

/* Doit correspondre exactement à "params" dans manifest.json. */
static const ParamSpec GAMMA_PARAMS[] = {
    { .name = "gamma", .type = PT_FLOAT, .def = "1.0", .bounded = 1, .min = 0.1, .max = 5.0 },
};

static int run_gamma(const Image *in, const Params *p, Ctx *ctx) {
    Image *out = m02_gamma(in, params_num(p, "gamma"));
    if (!out) return ctx_fail(ctx, RC_INTERNAL, "out of memory");
    int rc = ctx_write_image(ctx, "result", out);
    img_free(out);
    return rc;
}

const Algo ALGO_GAMMA = {
    .id       = "gamma",
    .input    = IN_ANY,
    .params   = GAMMA_PARAMS,
    .n_params = 1,
    .run      = run_gamma,
};
