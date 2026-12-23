/* algo_equalize_global.c — Égalisation d'histogramme globale
 * (cours, chapitre 2, diapositives 20 à 23).
 *
 * But : aplanir l'histogramme, c'est-à-dire répartir les pixels le plus
 * uniformément possible sur [0, 255]. Les 4 étapes du cours :
 *
 *   1. histogramme          h(i)  = nombre de pixels de niveau i
 *   2. normalisation        hn(i) = h(i) / N            (N = w·h)
 *   3. cumul (CDF)          C(i)  = Σ_{j ≤ i} hn(j)      (C(255) = 1)
 *   4. transformation       f'(x,y) = C(f(x,y)) × 255
 *
 * Intuition : un niveau i est envoyé vers « la proportion de pixels qui
 * sont ≤ i », mise à l'échelle 0..255. Les niveaux très peuplés sont
 * écartés les uns des autres, les niveaux rares sont rapprochés.
 *
 * Remarques :
 *   - le niveau le plus sombre présent devient 255·h(min)/N, pas 0 : c'est
 *     la formule du cours, appliquée telle quelle ;
 *   - une image uniforme devient blanche (C = 1 pour son unique niveau) ;
 *   - entrée en niveaux de gris uniquement (cahier des charges) : une image
 *     couleur est refusée par main.c (code 4), à convertir d'abord en gris
 *     (M01, gray_from_rgb).
 *
 * Le cumul est fait en entiers (exact), la division par N en double.
 */
#include "m02.h"

Image *m02_equalize_global(const Image *in) {
    if (in->c != 1) return NULL;
    Image *out = img_new(in->w, in->h, 1);
    if (!out) return NULL;

    size_t n = (size_t)in->w * (size_t)in->h;

    /* Étape 1 : histogramme */
    size_t hist[256] = { 0 };
    for (size_t i = 0; i < n; i++) hist[in->px[i]]++;

    /* Étapes 2 et 3 : cumul normalisé, puis étape 4 sous forme de LUT */
    unsigned char lut[256];
    size_t cum = 0;
    for (int v = 0; v < 256; v++) {
        cum += hist[v];
        double c = (double)cum / (double)n;      /* C(v) dans [0, 1] */
        lut[v] = (unsigned char)img_clampi((int)(c * 255.0 + 0.5), 0, 255);
    }

    for (size_t i = 0; i < n; i++) out->px[i] = lut[in->px[i]];
    return out;
}

static int run_equalize_global(const Image *in, const Params *p, Ctx *ctx) {
    (void)p; /* aucun paramètre */
    Image *out = m02_equalize_global(in);
    if (!out) return ctx_fail(ctx, RC_INTERNAL, "out of memory");
    int rc = ctx_write_image(ctx, "result", out);
    img_free(out);
    return rc;
}

const Algo ALGO_EQUALIZE_GLOBAL = {
    .id       = "equalize_global",
    .input    = IN_GRAY,   /* RGB refusé par main.c avec le code 4 */
    .params   = NULL,
    .n_params = 0,
    .run      = run_equalize_global,
};
