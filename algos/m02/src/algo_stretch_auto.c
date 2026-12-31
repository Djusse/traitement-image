/* algo_stretch_auto.c — Étirement robuste par percentiles (bonus).
 *
 * contrast_linear étire [min, max] sur [0, 255]. Mais un seul pixel très
 * noir ou très blanc (bruit, reflet) suffit à fixer min ou max et rend
 * l'étirement presque inutile. Ici on ignore une petite proportion de
 * pixels extrêmes :
 *
 *   lo = percentile `low`  de l'histogramme  (ex. 1 %  : 1 % des pixels sont plus sombres)
 *   hi = percentile `high` de l'histogramme  (ex. 99 % : 1 % des pixels sont plus clairs)
 *   out = 255 · (in − lo) / (hi − lo), saturé à 0 et 255
 *
 * C'est contrast_saturate avec des bornes CALCULÉES automatiquement.
 *
 * Définition exacte des percentiles (N pixels, cum(v) = nb de pixels ≤ v) :
 *   lo = plus petit v tel que cum(v) > low  % · N   -> low  = 0   donne le min
 *   hi = plus petit v tel que cum(v) ≥ high % · N   -> high = 100 donne le max
 * Avec low = 0 et high = 100, on retrouve exactement contrast_linear.
 *
 * Si hi ≤ lo (image uniforme ou presque), il n'y a rien à étirer : le
 * canal est recopié tel quel.
 * Couleur : percentiles calculés canal par canal (comme contrast_linear).
 */
#include "m02.h"

Image *m02_stretch_auto(const Image *in, double low, double high) {
    Image *out = img_new(in->w, in->h, in->c);
    if (!out) return NULL;

    size_t npx = (size_t)in->w * (size_t)in->h;
    const double n = (double)npx;

    for (int ch = 0; ch < in->c; ch++) {
        size_t hist[256] = { 0 };
        for (size_t i = 0; i < npx; i++) hist[in->px[i * in->c + ch]]++;

        /* Percentiles : premier niveau où le cumul dépasse le seuil. */
        int lo = 255, hi = 255;
        size_t cum = 0;
        int lo_found = 0, hi_found = 0;
        for (int v = 0; v < 256; v++) {
            cum += hist[v];
            if (!lo_found && (double)cum * 100.0 >  low  * n) { lo = v; lo_found = 1; }
            if (!hi_found && (double)cum * 100.0 >= high * n) { hi = v; hi_found = 1; }
        }

        unsigned char lut[256];
        for (int v = 0; v < 256; v++) {
            if (hi <= lo) { lut[v] = (unsigned char)v; continue; }
            double r = 255.0 * (double)(v - lo) / (double)(hi - lo);
            if (r < 0.0)   r = 0.0;
            if (r > 255.0) r = 255.0;
            lut[v] = (unsigned char)(int)(r + 0.5);
        }
        for (size_t i = 0; i < npx; i++)
            out->px[i * in->c + ch] = lut[in->px[i * in->c + ch]];
    }
    return out;
}

/* Doit correspondre exactement à "params" dans manifest.json. */
static const ParamSpec STRETCH_PARAMS[] = {
    { .name = "low",  .type = PT_FLOAT, .def = "1.0",  .bounded = 1, .min = 0.0, .max = 100.0 },
    { .name = "high", .type = PT_FLOAT, .def = "99.0", .bounded = 1, .min = 0.0, .max = 100.0 },
};

static int run_stretch_auto(const Image *in, const Params *p, Ctx *ctx) {
    double low = params_num(p, "low"), high = params_num(p, "high");
    if (low >= high)
        return ctx_fail(ctx, RC_ARGS, "low (%g) must be strictly lower than high (%g)", low, high);

    Image *out = m02_stretch_auto(in, low, high);
    if (!out) return ctx_fail(ctx, RC_INTERNAL, "out of memory");
    int rc = ctx_write_image(ctx, "result", out);
    img_free(out);
    return rc;
}

const Algo ALGO_STRETCH_AUTO = {
    .id       = "stretch_auto",
    .input    = IN_ANY,
    .params   = STRETCH_PARAMS,
    .n_params = 2,
    .run      = run_stretch_auto,
};
