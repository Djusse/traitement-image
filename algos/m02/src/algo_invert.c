/* algo_invert.c — Négatif d'une image (cours, chapitre 2).
 *
 *     out(x, y) = 255 − in(x, y)
 *
 * Transformation ponctuelle : chaque pixel ne dépend que de lui-même.
 * On passe par une LUT (Look Up Table) de 256 entrées, comme le recommande
 * le cours : la formule est calculée 256 fois au lieu de w·h·c fois.
 * Sur une image couleur, chaque canal est inversé indépendamment.
 */
#include "m02.h"

Image *m02_invert(const Image *in) {
    Image *out = img_new(in->w, in->h, in->c);
    if (!out) return NULL;

    unsigned char lut[256];
    for (int v = 0; v < 256; v++) lut[v] = (unsigned char)(255 - v);

    size_t n = (size_t)in->w * (size_t)in->h * (size_t)in->c;
    for (size_t i = 0; i < n; i++) out->px[i] = lut[in->px[i]];
    return out;
}

static int run_invert(const Image *in, const Params *p, Ctx *ctx) {
    (void)p; /* aucun paramètre */
    Image *out = m02_invert(in);
    if (!out) return ctx_fail(ctx, RC_INTERNAL, "out of memory");
    int rc = ctx_write_image(ctx, "result", out);
    img_free(out);
    return rc;
}

const Algo ALGO_INVERT = {
    .id       = "invert",
    .input    = IN_ANY,
    .params   = NULL,
    .n_params = 0,
    .run      = run_invert,
};
