/* gaussian — filtre gaussien 2D.
 * Noyau G(u,v) = exp(−(u²+v²)/(2σ²)) normalisé à 1 : pondère davantage le
 * centre que le moyenneur, d'où un meilleur lissage qui préserve mieux les
 * structures. Paramètres : ksize (impair 3–31, défaut 5), sigma (0.1–10,
 * défaut 1.0). Bord : replicate. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "algos.h"
#include "gauss.h"

int algo_gaussian(Params *ps, const Plane *in, Plane **out) {
    int ksize;
    double sigma;
    if (gauss_params(ps, &ksize, &sigma)) return 2;
    if (!in) return 0;
    *out = gauss_filter_2d(in, ksize, sigma);
    if (!*out) { snprintf(ps->err, sizeof ps->err, "out of memory"); return 5; }
    return 0;
}

/* ------------------------------------------------------------------ */

static int run_gaussian(const Plane *in, const char *a, const char *b, Plane **out) {
    Params ps;
    memset(&ps, 0, sizeof ps);
    if (a) params_add(&ps, a);
    if (b) params_add(&ps, b);
    return algo_gaussian(&ps, in, out);
}

int selftest_gaussian(void) {
    int f = 0;
    double k[25];
    gauss_kernel_2d(k, 5, 1.0);

    double s = 0.0;
    int sym = 1, peak = 1;
    for (int i = 0; i < 25; i++) {
        s += k[i];
        sym &= fabs(k[i] - k[24 - i]) < 1e-15 && fabs(k[i] - k[(i % 5) * 5 + i / 5]) < 1e-15;
        if (i != 12) peak &= k[i] < k[12];
    }
    f += st_check(fabs(s - 1.0) < 1e-12, "gaussian: noyau normalisé (somme = 1)");
    f += st_check(sym, "gaussian: noyau symétrique");
    f += st_check(peak, "gaussian: maximum au centre");
    /* rapport théorique entre centre et voisin direct : exp(1/(2σ²)) */
    f += st_check(fabs(k[12] / k[13] - exp(0.5)) < 1e-12, "gaussian: k(0,0)/k(1,0) = exp(1/2σ²)");

    Plane *in = plane_new(11, 11), *o = NULL;
    for (int i = 0; i < 121; i++) in->d[i] = 123.0;
    int ok = run_gaussian(in, "ksize=7", "sigma=2.5", &o) == 0;
    for (int i = 0; ok && i < 121; i++) ok = fabs(o->d[i] - 123.0) < 1e-9;
    f += st_check(ok, "gaussian: image constante préservée");
    plane_free(o); o = NULL;
    plane_free(in);

    f += st_check(run_gaussian(NULL, "ksize=6", NULL, &o) == 2, "gaussian: rejette une taille paire");
    f += st_check(run_gaussian(NULL, "sigma=0", NULL, &o) == 2, "gaussian: rejette sigma < 0.1");
    f += st_check(run_gaussian(NULL, "sigma=1,5", NULL, &o) == 2, "gaussian: rejette la virgule décimale");
    return f;
}
