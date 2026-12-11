/* Chapitre 6 — seuillage local adaptatif (fenêtre w×w, bordure "replicate"). */
#include "algos.h"
#include <math.h>
#include <stdlib.h>

int algo_threshold_adaptive(Ctx *c, const Image *in, const ParamList *ps) {
    static const char *const known[] = { "method", "window", "offset", "k", "t", NULL };
    static const char *const methods[] = { "mean", "bradley", "niblack", NULL };
    params_warn_unknown(ps, known);

    int method, window, rc;
    double offset, k, t;
    if ((rc = param_enum(ps, "method", methods, 0, &method))) return rc;
    if ((rc = param_int(ps, "window", 15, 3, 101, &window))) return rc;
    if (window % 2 == 0) return fail(2, "parametre 'window' = %d : taille impaire obligatoire", window);
    if ((rc = param_float(ps, "offset", 10.0, -255.0, 255.0, &offset))) return rc;
    if ((rc = param_float(ps, "k", -0.2, -5.0, 5.0, &k))) return rc;
    if ((rc = param_float(ps, "t", 0.15, 0.0, 1.0, &t))) return rc;
    if (!in) return fail(2, "missing --in");

    Image *g = to_gray(in);
    if (!g) return fail(5, "out of memory");
    Image *out = img_new(g->w, g->h, 1);

    /* Images intégrales (somme et somme des carrés) sur l'image étendue par
     * réplication du bord : fenêtre complète en tout pixel, calcul en O(1). */
    int r = window / 2;
    size_t W = (size_t)g->w + 2 * (size_t)r, H = (size_t)g->h + 2 * (size_t)r;
    size_t stride = W + 1;
    unsigned long long *S1 = calloc(stride * (H + 1), sizeof *S1);
    unsigned long long *S2 = calloc(stride * (H + 1), sizeof *S2);
    if (!out || !S1 || !S2) {
        free(S1); free(S2); img_free(g); img_free(out);
        return fail(5, "out of memory");
    }
    for (size_t yy = 0; yy < H; yy++) {
        int sy = img_clampi((int)yy - r, 0, g->h - 1);
        for (size_t xx = 0; xx < W; xx++) {
            int sx = img_clampi((int)xx - r, 0, g->w - 1);
            unsigned long long v = g->px[(size_t)sy * g->w + sx];
            size_t i = (yy + 1) * stride + (xx + 1);
            S1[i] = v     + S1[i - stride] + S1[i - 1] - S1[i - stride - 1];
            S2[i] = v * v + S2[i - stride] + S2[i - 1] - S2[i - stride - 1];
        }
    }

    double n = (double)window * window;
    for (int y = 0; y < g->h; y++) {
        for (int x = 0; x < g->w; x++) {
            size_t x0 = (size_t)x, y0 = (size_t)y;
            size_t x1 = x0 + (size_t)window, y1 = y0 + (size_t)window;
            double sum = (double)(S1[y1 * stride + x1] - S1[y0 * stride + x1]
                                - S1[y1 * stride + x0] + S1[y0 * stride + x0]);
            double sq  = (double)(S2[y1 * stride + x1] - S2[y0 * stride + x1]
                                - S2[y1 * stride + x0] + S2[y0 * stride + x0]);
            double mean = sum / n;
            double T;
            if (method == 0) {                       /* mean : moyenne + offset */
                T = mean + offset;
            } else if (method == 1) {                /* bradley : moyenne * (1 - t) */
                T = mean * (1.0 - t);
            } else {                                 /* niblack : moyenne + k * ecart-type */
                double var = (sq - sum * sum / n) / n;
                if (var < 0) var = 0;
                T = mean + k * sqrt(var);
            }
            out->px[(size_t)y * g->w + x] = (g->px[(size_t)y * g->w + x] >= T) ? 255 : 0;
        }
    }
    free(S1); free(S2); img_free(g);
    rc = ctx_write_image(c, "result.pgm", out);
    img_free(out);
    return rc;
}
