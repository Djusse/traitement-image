/* algo_emboss.c — effet de relief, bonus (chapitre 3).
 *
 * Noyau imposé par le cahier :
 *         -2 -1  0
 *         -1  1  1
 *          0  1  2
 * C'est une dérivée dans la diagonale haut-gauche -> bas-droite (les
 * coefficients s'opposent de part et d'autre du centre) plus le pixel
 * lui-même (centre 1). La somme vaut 1 : le noyau n'est PAS normalisé à 0,
 * il garde l'image et lui ajoute le relief.
 *
 *     out = (Σ I·K) + 128
 *
 * Le décalage +128 rend visibles les réponses négatives (les bords
 * « dans l'ombre ») qui seraient sinon écrêtées à 0. Comme la somme du
 * noyau vaut 1, une zone uniforme de valeur v devient v + 128 : toutes les
 * zones plus claires que 127 saturent à 255. C'est l'effet du noyau non
 * normalisé que l'algorithme sert à montrer (voir README).
 *
 * Calcul en double, décalage ajouté avant l'unique arrondi ; bords
 * répliqués.                                                              */
#include "m05.h"

const double EMBOSS_KERNEL[9] = {
    -2, -1, 0,
    -1,  1, 1,
     0,  1, 2,
};

Image *emboss_image(const Image *in) {
    Image *out = img_new(in->w, in->h, in->c);
    if (!out) return NULL;
    for (int ch = 0; ch < in->c; ch++) {
        Plane *p = plane_from_image(in, ch);
        Plane *r = p ? conv2d(p, EMBOSS_KERNEL, 3, 3, BORDER_REPLICATE) : NULL;
        plane_free(p);
        if (!r) { img_free(out); return NULL; }
        for (size_t i = 0; i < (size_t)r->w * r->h; i++) r->v[i] += 128.0;
        plane_to_image(r, out, ch);   /* clamp 0..255 + arrondi */
        plane_free(r);
    }
    return out;
}

static int run_emboss(const Image *in, const Params *p, Ctx *ctx) {
    (void)p;   /* aucun paramètre */
    Image *out = emboss_image(in);
    if (!out) return ctx_fail(ctx, RC_INTERNAL, "out of memory");
    int rc = ctx_write_image(ctx, "result", out);
    img_free(out);
    return rc;
}

const Algo ALGO_EMBOSS = {
    .id       = "emboss",
    .input    = IN_ANY,
    .params   = NULL,
    .n_params = 0,
    .run      = run_emboss,
};
