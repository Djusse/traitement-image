/* mean — filtre moyenneur k×k : tous les coefficients valent 1/k².
 * Lisse l'image et réduit le bruit, mais floute les contours.
 * Paramètre : ksize (impair 3–15, défaut 3). Bord : replicate (défaut §4). */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "algos.h"
#include "conv.h"

#define MEAN_KMAX 15

int algo_mean(Params *ps, const Plane *in, Plane **out) {
    int ksize;
    if (p_int(ps, "ksize", 3, 3, MEAN_KMAX, 1, &ksize)) return 2;
    if (!in) return 0;

    double k[MEAN_KMAX * MEAN_KMAX];
    for (int i = 0; i < ksize * ksize; i++) k[i] = 1.0 / (ksize * ksize);

    *out = plane_new(in->w, in->h);
    if (!*out) { snprintf(ps->err, sizeof ps->err, "out of memory"); return 5; }
    conv2d(in, *out, k, ksize, ksize, BORDER_REPLICATE);
    return 0;
}

/* ------------------------------------------------------------------ */

static int run_mean(const Plane *in, const char *kv, Plane **out) {
    Params ps;
    memset(&ps, 0, sizeof ps);
    if (kv) params_add(&ps, kv);
    return algo_mean(&ps, in, out);
}

int selftest_mean(void) {
    int f = 0;
    Plane *in = plane_new(9, 9), *o = NULL;

    /* image constante -> inchangée (le noyau somme à 1, bord replicate) */
    for (int i = 0; i < 81; i++) in->d[i] = 77.0;
    int ok = run_mean(in, "ksize=5", &o) == 0;
    for (int i = 0; ok && i < 81; i++) ok = fabs(o->d[i] - 77.0) < 1e-9;
    f += st_check(ok, "mean: image constante préservée (luminance conservée)");
    plane_free(o); o = NULL;

    /* exemple du cours : un pixel aberrant 250 dans un fond à 10 -> centre = (8·10+250)/9 */
    for (int i = 0; i < 81; i++) in->d[i] = 10.0;
    in->d[4 * 9 + 4] = 250.0;
    f += st_check(run_mean(in, NULL, &o) == 0 && fabs(o->d[4 * 9 + 4] - 330.0 / 9) < 1e-9 &&
                  fabs(o->d[3 * 9 + 3] - 330.0 / 9) < 1e-9 && fabs(o->d[0] - 10.0) < 1e-9,
                  "mean: le pixel aberrant est étalé sur le voisinage 3x3");
    plane_free(o); o = NULL;

    f += st_check(run_mean(NULL, "ksize=4", &o) == 2, "mean: rejette une taille paire");
    f += st_check(run_mean(NULL, "ksize=17", &o) == 2, "mean: rejette ksize > 15");
    f += st_check(run_mean(NULL, "ksize=1", &o) == 2, "mean: rejette ksize < 3");
    plane_free(in);
    return f;
}
