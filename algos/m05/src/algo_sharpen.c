/* algo_sharpen.c — accentuation par masque flou, « unsharp mask »
 * (chapitre 3, filtre passe-haut spatial).
 *
 *     out = in + amount · (in − gauss(in))
 *
 * in − gauss(in) ne garde que les détails (hautes fréquences : contours,
 * texture) ; on les rajoute à l'image, multipliés par amount. Les zones
 * uniformes ne changent pas (in = gauss(in)), les contours sont renforcés.
 *
 * Tout est calculé en double : le flou n'est jamais arrondi avant la
 * soustraction. Seul le résultat final est ramené à 0..255 et arrondi.
 * Le flou est le gaussien séparable (identique au 2D, voir
 * algo_gaussian_separable.c), bords répliqués.                            */
#include "m05.h"

Image *sharpen_image(const Image *in, double amount, int ksize, double sigma) {
    Image *out = img_new(in->w, in->h, in->c);
    if (!out) return NULL;
    for (int ch = 0; ch < in->c; ch++) {
        Plane *p = plane_from_image(in, ch);
        Plane *b = p ? gaussian_separable_plane(p, ksize, sigma) : NULL;
        if (!b) { plane_free(p); img_free(out); return NULL; }
        size_t n = (size_t)p->w * p->h;
        for (size_t i = 0; i < n; i++)
            b->v[i] = p->v[i] + amount * (p->v[i] - b->v[i]);
        plane_to_image(b, out, ch);   /* clamp 0..255 + arrondi, une seule fois */
        plane_free(b);
        plane_free(p);
    }
    return out;
}

static const ParamSpec SHARPEN_PARAMS[] = {
    { .name = "amount", .type = PT_FLOAT, .def = "1.0", .bounded = 1, .min = 0,   .max = 5 },
    { .name = "ksize",  .type = PT_INT,   .def = "5",   .bounded = 1, .min = 3,   .max = 15 },
    { .name = "sigma",  .type = PT_FLOAT, .def = "1.0", .bounded = 1, .min = 0.1, .max = 10 },
};

static int run_sharpen(const Image *in, const Params *p, Ctx *ctx) {
    int ksize = (int)params_num(p, "ksize");
    if (ksize % 2 == 0)
        return ctx_fail(ctx, RC_ARGS, "ksize must be odd (got %d)", ksize);

    Image *out = sharpen_image(in, params_num(p, "amount"), ksize, params_num(p, "sigma"));
    if (!out) return ctx_fail(ctx, RC_INTERNAL, "out of memory");
    int rc = ctx_write_image(ctx, "result", out);
    img_free(out);
    return rc;
}

const Algo ALGO_SHARPEN = {
    .id       = "sharpen",
    .input    = IN_ANY,
    .params   = SHARPEN_PARAMS,
    .n_params = 3,
    .run      = run_sharpen,
};
