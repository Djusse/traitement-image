/* algo_equalize_local.c — Égalisation d'histogramme locale
 * (cours, chapitre 2, diapositive 24 : « fenêtre de 7x7 autour de chaque
 * pixel »).
 *
 * Même principe que equalize_global, mais l'histogramme est celui de la
 * fenêtre w×w centrée sur le pixel, et on ne transforme QUE ce pixel :
 *
 *     out(x,y) = C_fenêtre( in(x,y) ) × 255
 *              = 255 × (nombre de pixels de la fenêtre ≤ in(x,y)) / w²
 *
 * Chaque pixel est donc comparé à ses voisins et non à toute l'image : les
 * détails faiblement contrastés ressortent partout, même dans les zones
 * très sombres ou très claires (au prix d'un bruit amplifié dans les zones
 * plates).
 *
 * Bords : mode `replicate` (§4) — une coordonnée hors image est ramenée au
 * bord le plus proche. Une fenêtre contient donc toujours exactement w²
 * valeurs, certaines comptées plusieurs fois près des bords.
 *
 * Performance : recalculer l'histogramme de w² pixels pour chaque pixel
 * coûte w² opérations (961 pour w = 31). On utilise un HISTOGRAMME GLISSANT
 * le long de chaque ligne : en passant de x à x+1, on retire la colonne qui
 * sort et on ajoute celle qui entre (2·w opérations), puis on compte les
 * valeurs ≤ in(x,y) dans l'histogramme (au plus 256 opérations).
 */
#include "m02.h"

#include <stdlib.h>
#include <string.h>

/* Fenêtre impaire attendue (contrôlée par run_equalize_local). */
Image *m02_equalize_local(const Image *in, int win) {
    if (in->c != 1 || win < 1 || win % 2 == 0) return NULL;
    Image *out = img_new(in->w, in->h, 1);
    if (!out) return NULL;

    const int w = in->w, h = in->h, r = win / 2;
    const double n_win = (double)win * (double)win;

    /* Indices de ligne déjà « clampés » (replicate) pour la ligne courante. */
    int *rows = (int *)malloc((size_t)win * sizeof *rows);
    if (!rows) { img_free(out); return NULL; }

    for (int y = 0; y < h; y++) {
        for (int k = 0; k < win; k++) rows[k] = img_clampi(y - r + k, 0, h - 1);

        /* Histogramme de la première fenêtre de la ligne (x = 0). */
        int hist[256];
        memset(hist, 0, sizeof hist);
        for (int k = 0; k < win; k++) {
            const unsigned char *row = in->px + (size_t)rows[k] * w;
            for (int dx = -r; dx <= r; dx++) hist[row[img_clampi(dx, 0, w - 1)]]++;
        }

        for (int x = 0; x < w; x++) {
            if (x > 0) {
                /* Glissement : la colonne x−1−r sort, la colonne x+r entre. */
                int x_out = img_clampi(x - 1 - r, 0, w - 1);
                int x_in  = img_clampi(x + r,     0, w - 1);
                for (int k = 0; k < win; k++) {
                    const unsigned char *row = in->px + (size_t)rows[k] * w;
                    hist[row[x_out]]--;
                    hist[row[x_in]]++;
                }
            }
            /* C_fenêtre(v) = (nombre de valeurs ≤ v) / w² */
            int v = in->px[(size_t)y * w + x];
            int count = 0;
            for (int i = 0; i <= v; i++) count += hist[i];
            out->px[(size_t)y * w + x] =
                (unsigned char)img_clampi((int)((double)count / n_win * 255.0 + 0.5), 0, 255);
        }
    }
    free(rows);
    return out;
}

/* Doit correspondre exactement à "params" dans manifest.json. */
static const ParamSpec EQ_LOCAL_PARAMS[] = {
    { .name = "window", .type = PT_INT, .def = "7", .bounded = 1, .min = 3, .max = 31 },
};

static int run_equalize_local(const Image *in, const Params *p, Ctx *ctx) {
    int win = (int)params_num(p, "window");
    if (win % 2 == 0)
        return ctx_fail(ctx, RC_ARGS, "window must be odd (got %d)", win);

    Image *out = m02_equalize_local(in, win);
    if (!out) return ctx_fail(ctx, RC_INTERNAL, "out of memory");
    int rc = ctx_write_image(ctx, "result", out);
    img_free(out);
    return rc;
}

const Algo ALGO_EQUALIZE_LOCAL = {
    .id       = "equalize_local",
    .input    = IN_GRAY,   /* RGB refusé par main.c avec le code 4 */
    .params   = EQ_LOCAL_PARAMS,
    .n_params = 1,
    .run      = run_equalize_local,
};
