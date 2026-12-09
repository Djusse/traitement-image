/* sharpen — accentuation par masque flou (unsharp mask) :
 *   out = in + amount · (in − gauss(in))
 * (in − gauss(in)) est la composante passe-haut (détails, contours) ; on la
 * rajoute à l'image pour la rendre plus nette. Le calcul est fait en double,
 * le clamp 0..255 n'a lieu qu'à l'écriture.
 * Paramètres : amount (0–5, défaut 1.0), ksize (impair 3–31, défaut 5),
 * sigma (0.1–10, défaut 1.0). Bord du flou : replicate. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "algos.h"
#include "gauss.h"

int algo_sharpen(Params *ps, const Plane *in, Plane **out) {
    double amount, sigma;
    int ksize;
    if (p_float(ps, "amount", 1.0, 0.0, 5.0, &amount)) return 2;
    if (gauss_params(ps, &ksize, &sigma)) return 2;
    if (!in) return 0;

    Plane *blur = gauss_filter_2d(in, ksize, sigma);
    if (!blur) { snprintf(ps->err, sizeof ps->err, "out of memory"); return 5; }
    size_t n = (size_t)in->w * (size_t)in->h;
    for (size_t i = 0; i < n; i++)
        blur->d[i] = in->d[i] + amount * (in->d[i] - blur->d[i]);
    *out = blur;
    return 0;
}

/* ------------------------------------------------------------------ */

static int run_sharpen(const Plane *in, const char *a, Plane **out) {
    Params ps;
    memset(&ps, 0, sizeof ps);
    if (a) params_add(&ps, a);
    return algo_sharpen(&ps, in, out);
}

int selftest_sharpen(void) {
    int f = 0;
    /* marche : 50 à gauche, 200 à droite */
    Plane *in = plane_new(12, 5), *o = NULL;
    for (int y = 0; y < 5; y++)
        for (int x = 0; x < 12; x++) in->d[y * 12 + x] = x < 6 ? 50.0 : 200.0;

    f += st_check(run_sharpen(in, "amount=0", &o) == 0 &&
                  memcmp(o->d, in->d, 60 * sizeof(double)) == 0,
                  "sharpen: amount = 0 -> image inchangée");
    plane_free(o); o = NULL;

    int rc = run_sharpen(in, NULL, &o);
    Plane *g = gauss_filter_2d(in, 5, 1.0);
    double want = in->d[2 * 12 + 6] + (in->d[2 * 12 + 6] - g->d[2 * 12 + 6]);
    f += st_check(rc == 0 && fabs(o->d[2 * 12 + 6] - want) < 1e-12,
                  "sharpen: out = in + amount·(in − gauss(in))");
    /* le contraste du contour augmente (dépassement de part et d'autre) */
    f += st_check(rc == 0 && o->d[2 * 12 + 6] > 200.0 && o->d[2 * 12 + 5] < 50.0,
                  "sharpen: contour accentué (dépassement des deux côtés)");
    /* loin du contour, zone plate inchangée */
    f += st_check(rc == 0 && fabs(o->d[2 * 12 + 0] - 50.0) < 1e-9 && fabs(o->d[2 * 12 + 11] - 200.0) < 1e-9,
                  "sharpen: zones uniformes inchangées");
    plane_free(o);
    plane_free(g);
    plane_free(in);

    f += st_check(run_sharpen(NULL, "amount=5.5", &o) == 2, "sharpen: rejette amount > 5");
    f += st_check(run_sharpen(NULL, "amount=-1", &o) == 2, "sharpen: rejette amount < 0");
    return f;
}
