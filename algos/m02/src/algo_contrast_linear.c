/* algo_contrast_linear.c — Transformation linéaire du contraste
 * (cours, chapitre 2, diapositives 9 à 11).
 *
 * On étire la dynamique [min, max] de l'image sur toute la plage [0, 255] :
 *
 *     out = 255 · (in − min) / (max − min)
 *
 * min et max sont mesurés sur l'image elle-même. Le niveau min devient 0,
 * le niveau max devient 255, et tout ce qui est entre les deux est réparti
 * proportionnellement.
 *
 * Couleur : chaque canal (R, G, B) est étiré avec SES PROPRES min et max
 * (cahier des charges). Cela peut légèrement modifier les teintes.
 *
 * Cas particulier : si max == min (canal uniforme), la formule divise par 0.
 * Il n'y a alors aucune dynamique à étirer : le canal est recopié tel quel.
 *
 * Comme dans le cours, la formule est calculée une fois par niveau (LUT),
 * puis appliquée à chaque pixel.
 */
#include "m02.h"

Image *m02_contrast_linear(const Image *in) {
    Image *out = img_new(in->w, in->h, in->c);
    if (!out) return NULL;

    size_t npx = (size_t)in->w * (size_t)in->h;
    for (int ch = 0; ch < in->c; ch++) {
        /* 1. Dynamique du canal : [min, max] */
        int mn = 255, mx = 0;
        for (size_t i = 0; i < npx; i++) {
            int v = in->px[i * in->c + ch];
            if (v < mn) mn = v;
            if (v > mx) mx = v;
        }

        /* 2. LUT : 255·(v − min)/(max − min), ou identité si max == min */
        unsigned char lut[256];
        for (int v = 0; v < 256; v++) {
            if (mx == mn) {
                lut[v] = (unsigned char)v;
            } else {
                double r = 255.0 * (double)(v - mn) / (double)(mx - mn);
                lut[v] = (unsigned char)img_clampi((int)(r + 0.5), 0, 255);
            }
        }

        /* 3. Application */
        for (size_t i = 0; i < npx; i++)
            out->px[i * in->c + ch] = lut[in->px[i * in->c + ch]];
    }
    return out;
}

static int run_contrast_linear(const Image *in, const Params *p, Ctx *ctx) {
    (void)p; /* aucun paramètre */
    Image *out = m02_contrast_linear(in);
    if (!out) return ctx_fail(ctx, RC_INTERNAL, "out of memory");
    int rc = ctx_write_image(ctx, "result", out);
    img_free(out);
    return rc;
}

const Algo ALGO_CONTRAST_LINEAR = {
    .id       = "contrast_linear",
    .input    = IN_ANY,
    .params   = NULL,
    .n_params = 0,
    .run      = run_contrast_linear,
};
