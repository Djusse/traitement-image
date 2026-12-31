/* algo_hist_match.c — Spécification d'histogramme (histogram matching).
 * Cours, chapitre 2 (« Histogram Specification », diapositive 16) ;
 * généralise l'égalisation : au lieu de viser un histogramme plat, on vise
 * celui d'une image de référence.
 *
 * Pour chaque canal :
 *   1. Cs = histogramme cumulé normalisé de l'image à transformer
 *   2. Cr = histogramme cumulé normalisé de l'image de référence
 *   3. pour chaque niveau v : out(v) = le plus petit z tel que Cr(z) ≥ Cs(v)
 *
 * Intuition : un pixel qui a 30 % de pixels plus sombres que lui dans son
 * image reçoit le niveau qui a 30 % de pixels plus sombres que lui dans
 * l'image de référence. L'ordre des niveaux est conservé (fonction
 * croissante), seule leur répartition change.
 *
 * Les deux images peuvent avoir des tailles différentes (on compare des
 * proportions) mais doivent avoir le même nombre de canaux (sinon code 3).
 *
 * Comparaison EXACTE en entiers : Cr(z) ≥ Cs(v) s'écrit
 *     cum_r(z) / Nr ≥ cum_s(v) / Ns   <=>   cum_r(z) · Ns ≥ cum_s(v) · Nr
 * ce qui évite toute erreur d'arrondi des flottants (résultat déterministe).
 *
 * Sorties : result.pgm (ou .ppm) et histogram.json (histogrammes source,
 * référence et résultat + LUT, pour chaque canal).
 */
#include "m02.h"

#include <stdint.h>
#include <stdlib.h>

static void histogram(const Image *im, int ch, uint64_t h[256]) {
    for (int v = 0; v < 256; v++) h[v] = 0;
    size_t n = (size_t)im->w * (size_t)im->h;
    for (size_t i = 0; i < n; i++) h[im->px[i * im->c + ch]]++;
}

/* Calcule la LUT de spécification d'un canal. */
static void match_lut(const uint64_t hs[256], uint64_t ns,
                      const uint64_t hr[256], uint64_t nr,
                      unsigned char lut[256]) {
    uint64_t cum_r[256], acc = 0;
    for (int z = 0; z < 256; z++) { acc += hr[z]; cum_r[z] = acc; }

    uint64_t cum_s = 0;
    int z = 0;
    for (int v = 0; v < 256; v++) {
        cum_s += hs[v];
        /* Cs croît avec v, donc z ne fait qu'avancer : une seule passe. */
        while (z < 255 && cum_r[z] * ns < cum_s * nr) z++;
        lut[v] = (unsigned char)z;
    }
}

Image *m02_hist_match(const Image *in, const Image *ref) {
    if (in->c != ref->c) return NULL;
    Image *out = img_new(in->w, in->h, in->c);
    if (!out) return NULL;

    uint64_t ns = (uint64_t)in->w * (uint64_t)in->h;
    uint64_t nr = (uint64_t)ref->w * (uint64_t)ref->h;
    size_t npx = (size_t)ns;

    for (int ch = 0; ch < in->c; ch++) {
        uint64_t hs[256], hr[256];
        unsigned char lut[256];
        histogram(in, ch, hs);
        histogram(ref, ch, hr);
        match_lut(hs, ns, hr, nr, lut);
        for (size_t i = 0; i < npx; i++)
            out->px[i * in->c + ch] = lut[in->px[i * in->c + ch]];
    }
    return out;
}

/* ------------------------------------------------------------------ */
/* histogram.json                                                      */
/* ------------------------------------------------------------------ */

static void json_array(FILE *f, const char *key, const uint64_t h[256]) {
    fprintf(f, "      \"%s\": [", key);
    for (int v = 0; v < 256; v++) fprintf(f, "%s%llu", v ? "," : "", (unsigned long long)h[v]);
    fprintf(f, "]");
}

static int write_histogram_json(Ctx *ctx, const Image *in, const Image *ref, const Image *out) {
    static const char *const NAMES_GRAY[] = { "gray" };
    static const char *const NAMES_RGB[]  = { "r", "g", "b" };
    const char *const *names = in->c == 1 ? NAMES_GRAY : NAMES_RGB;

    FILE *f = ctx_open_output(ctx, "histogram.json");
    if (!f) return RC_INTERNAL;

    fprintf(f, "{\n  \"bins\": 256,\n");
    fprintf(f, "  \"source_pixels\": %d,\n  \"reference_pixels\": %d,\n",
            in->w * in->h, ref->w * ref->h);
    fprintf(f, "  \"channels\": [\n");
    for (int ch = 0; ch < in->c; ch++) {
        uint64_t hs[256], hr[256], ho[256], lut[256];
        unsigned char l8[256];
        histogram(in, ch, hs);
        histogram(ref, ch, hr);
        histogram(out, ch, ho);
        /* La LUT appliquée : niveau source v -> niveau de sortie lut[v]. */
        match_lut(hs, (uint64_t)in->w * in->h, hr, (uint64_t)ref->w * ref->h, l8);
        for (int v = 0; v < 256; v++) lut[v] = l8[v];

        fprintf(f, "    {\n      \"channel\": \"%s\",\n", names[ch]);
        json_array(f, "source", hs);    fprintf(f, ",\n");
        json_array(f, "reference", hr); fprintf(f, ",\n");
        json_array(f, "result", ho);    fprintf(f, ",\n");
        json_array(f, "lut", lut);      fprintf(f, "\n");
        fprintf(f, "    }%s\n", ch + 1 < in->c ? "," : "");
    }
    fprintf(f, "  ]\n}\n");
    return ctx_close_output(ctx, f);
}

/* ------------------------------------------------------------------ */

/* Doit correspondre exactement à "params" dans manifest.json. */
static const ParamSpec HIST_MATCH_PARAMS[] = {
    { .name = "ref", .type = PT_IMAGE, .def = NULL },   /* obligatoire */
};

static int run_hist_match(const Image *in, const Params *p, Ctx *ctx) {
    const char *ref_path = params_str(p, "ref");
    Image *ref = img_read(ref_path);
    if (!ref)
        return ctx_fail(ctx, RC_INPUT, "cannot read reference image %s", ref_path);
    if (ref->c != in->c) {
        int c = ref->c;
        img_free(ref);
        return ctx_fail(ctx, RC_INPUT,
                        "reference has %d channel(s) but input has %d: both must be gray or both color",
                        c, in->c);
    }

    Image *out = m02_hist_match(in, ref);
    if (!out) { img_free(ref); return ctx_fail(ctx, RC_INTERNAL, "out of memory"); }

    int rc = ctx_write_image(ctx, "result", out);
    if (rc == RC_OK) rc = write_histogram_json(ctx, in, ref, out);
    img_free(out);
    img_free(ref);
    return rc;
}

const Algo ALGO_HIST_MATCH = {
    .id       = "hist_match",
    .input    = IN_ANY,
    .params   = HIST_MATCH_PARAMS,
    .n_params = 1,
    .run      = run_hist_match,
};
