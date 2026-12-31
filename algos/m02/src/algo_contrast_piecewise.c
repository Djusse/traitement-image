/* algo_contrast_piecewise.c — Transformation linéaire par morceaux
 * (cours, chapitre 2, diapositives 14 et 15).
 *
 * La courbe de transformation est la ligne brisée qui relie 4 points :
 *
 *     (0, 0) — (p1x, p1y) — (p2x, p2y) — (255, 255)
 *
 * Sur chaque segment [xa, xb], on interpole linéairement :
 *
 *     out = ya + (yb − ya) · (in − xa) / (xb − xa)
 *
 * Exemple (valeurs par défaut 64,32 / 192,224) : les tons sombres (< 64)
 * et clairs (> 192) sont compressés, les tons moyens sont étirés
 * (pente 1.5) -> contraste renforcé au milieu de l'histogramme.
 * Si p1y > p2y, la courbe descend : c'est permis (fonction « ad hoc »).
 *
 * Contrainte : p1x < p2x (sinon erreur, code 2).
 * Cas limites p1x = 0 ou p2x = 255 : le premier ou le dernier segment est
 * vertical (de largeur nulle). On l'ignore ; le point choisi par
 * l'utilisateur l'emporte : avec p1x = 0, le niveau 0 devient p1y.
 *
 * Couleur : la même LUT s'applique à chaque canal.
 */
#include "m02.h"

Image *m02_contrast_piecewise(const Image *in, int p1x, int p1y, int p2x, int p2y) {
    Image *out = img_new(in->w, in->h, in->c);
    if (!out) return NULL;

    const int xs[4] = { 0, p1x, p2x, 255 };
    const int ys[4] = { 0, p1y, p2y, 255 };

    unsigned char lut[256];
    for (int v = 0; v < 256; v++) {
        double r = (double)v;
        for (int s = 0; s < 3; s++) {
            int xa = xs[s], xb = xs[s + 1];
            if (xb == xa) continue;          /* segment vertical : ignoré */
            if (v >= xa && v <= xb) {
                r = ys[s] + (double)(ys[s + 1] - ys[s]) * (v - xa) / (double)(xb - xa);
                break;
            }
        }
        if (r < 0.0)   r = 0.0;
        if (r > 255.0) r = 255.0;
        lut[v] = (unsigned char)(int)(r + 0.5);
    }

    size_t n = (size_t)in->w * (size_t)in->h * (size_t)in->c;
    for (size_t i = 0; i < n; i++) out->px[i] = lut[in->px[i]];
    return out;
}

/* Doit correspondre exactement à "params" dans manifest.json. */
static const ParamSpec PIECEWISE_PARAMS[] = {
    { .name = "p1x", .type = PT_INT, .def = "64",  .bounded = 1, .min = 0, .max = 255 },
    { .name = "p1y", .type = PT_INT, .def = "32",  .bounded = 1, .min = 0, .max = 255 },
    { .name = "p2x", .type = PT_INT, .def = "192", .bounded = 1, .min = 0, .max = 255 },
    { .name = "p2y", .type = PT_INT, .def = "224", .bounded = 1, .min = 0, .max = 255 },
};

static int run_contrast_piecewise(const Image *in, const Params *p, Ctx *ctx) {
    int p1x = (int)params_num(p, "p1x"), p1y = (int)params_num(p, "p1y");
    int p2x = (int)params_num(p, "p2x"), p2y = (int)params_num(p, "p2y");
    if (p1x >= p2x)
        return ctx_fail(ctx, RC_ARGS, "p1x (%d) must be strictly lower than p2x (%d)", p1x, p2x);

    Image *out = m02_contrast_piecewise(in, p1x, p1y, p2x, p2y);
    if (!out) return ctx_fail(ctx, RC_INTERNAL, "out of memory");
    int rc = ctx_write_image(ctx, "result", out);
    img_free(out);
    return rc;
}

const Algo ALGO_CONTRAST_PIECEWISE = {
    .id       = "contrast_piecewise",
    .input    = IN_ANY,
    .params   = PIECEWISE_PARAMS,
    .n_params = 4,
    .run      = run_contrast_piecewise,
};
