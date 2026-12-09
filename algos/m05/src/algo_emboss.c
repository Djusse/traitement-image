/* emboss (bonus) — effet de relief : noyau directionnel
 *   [-2 -1  0]
 *   [-1  1  1]
 *   [ 0  1  2]
 * appliqué sans normalisation, puis décalé de +128 pour que les valeurs
 * négatives (pentes descendantes) restent visibles. Bord : replicate. */
#include <math.h>
#include <string.h>

#include "algos.h"
#include "conv.h"

static const double EMBOSS_K[9] = { -2, -1, 0,
                                    -1,  1, 1,
                                     0,  1, 2 };

int algo_emboss(Params *ps, const Plane *in, Plane **out) {
    (void)ps;
    if (!in) return 0;
    *out = plane_new(in->w, in->h);
    if (!*out) return 5;
    conv2d(in, *out, EMBOSS_K, 3, 3, BORDER_REPLICATE);
    size_t n = (size_t)in->w * (size_t)in->h;
    for (size_t i = 0; i < n; i++) (*out)->d[i] += 128.0;
    return 0;
}

/* ------------------------------------------------------------------ */

int selftest_emboss(void) {
    int f = 0;
    Params ps;
    memset(&ps, 0, sizeof ps);

    /* zone plate de valeur c : somme du noyau = 1 -> c + 128 */
    Plane *in = plane_new(5, 5), *o = NULL;
    for (int i = 0; i < 25; i++) in->d[i] = 40.0;
    f += st_check(algo_emboss(&ps, in, &o) == 0 && fabs(o->d[12] - 168.0) < 1e-12,
                  "emboss: zone plate -> valeur + 128");
    plane_free(o); o = NULL;

    /* rampe horizontale I = x : centre (x=2) = Σ K(u,v)·(1+u) = ΣK + ΣK·u = 1 + 7, + 128 */
    for (int y = 0; y < 5; y++)
        for (int x = 0; x < 5; x++) in->d[y * 5 + x] = x;
    f += st_check(algo_emboss(&ps, in, &o) == 0 && fabs(o->d[12] - 136.0) < 1e-12,
                  "emboss: rampe croissante -> relief clair (136)");
    plane_free(o);
    plane_free(in);
    return f;
}
