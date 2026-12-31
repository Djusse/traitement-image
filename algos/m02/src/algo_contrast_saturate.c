/* algo_contrast_saturate.c — Transformation linéaire avec saturation
 * (cours, chapitre 2, diapositives 12 et 13).
 *
 * Même formule que contrast_linear, mais les bornes sont CHOISIES par
 * l'utilisateur (smin, smax) au lieu d'être mesurées sur l'image :
 *
 *     out = 255 · (in − smin) / (smax − smin)
 *     out ≤ 0   -> 0     (tout ce qui est sous smin devient noir)
 *     out ≥ 255 -> 255   (tout ce qui est au-dessus de smax devient blanc)
 *
 * On sacrifie les extrêmes (saturés) pour étirer davantage la zone utile
 * [smin, smax]. Contrainte : smin < smax, sinon erreur (code 2).
 *
 * Le cours ajoute min(I) ≤ smin < smax ≤ max(I) : c'est le cas où la
 * saturation a un intérêt, mais ce n'est pas une obligation. Sortir de
 * cet intervalle donne simplement une image moins contrastée ; on ne le
 * refuse donc pas.
 *
 * Couleur : la même LUT s'applique à chaque canal.
 */
#include "m02.h"

Image *m02_contrast_saturate(const Image *in, int smin, int smax) {
    Image *out = img_new(in->w, in->h, in->c);
    if (!out) return NULL;

    unsigned char lut[256];
    for (int v = 0; v < 256; v++) {
        double r = 255.0 * (double)(v - smin) / (double)(smax - smin);
        /* Saturation (clamp) PUIS arrondi, dans cet ordre (§4). */
        if (r < 0.0)   r = 0.0;
        if (r > 255.0) r = 255.0;
        lut[v] = (unsigned char)(int)(r + 0.5);
    }

    size_t n = (size_t)in->w * (size_t)in->h * (size_t)in->c;
    for (size_t i = 0; i < n; i++) out->px[i] = lut[in->px[i]];
    return out;
}

/* Doit correspondre exactement à "params" dans manifest.json. */
static const ParamSpec SATURATE_PARAMS[] = {
    { .name = "smin", .type = PT_INT, .def = "50",  .bounded = 1, .min = 0, .max = 255 },
    { .name = "smax", .type = PT_INT, .def = "200", .bounded = 1, .min = 0, .max = 255 },
};

static int run_contrast_saturate(const Image *in, const Params *p, Ctx *ctx) {
    int smin = (int)params_num(p, "smin");
    int smax = (int)params_num(p, "smax");
    /* Contrainte entre deux paramètres : common.c ne peut pas la voir. */
    if (smin >= smax)
        return ctx_fail(ctx, RC_ARGS, "smin (%d) must be strictly lower than smax (%d)", smin, smax);

    Image *out = m02_contrast_saturate(in, smin, smax);
    if (!out) return ctx_fail(ctx, RC_INTERNAL, "out of memory");
    int rc = ctx_write_image(ctx, "result", out);
    img_free(out);
    return rc;
}

const Algo ALGO_CONTRAST_SATURATE = {
    .id       = "contrast_saturate",
    .input    = IN_ANY,
    .params   = SATURATE_PARAMS,
    .n_params = 2,
    .run      = run_contrast_saturate,
};
