/* Chapitre 6 — seuillage global : simple, multi-seuils, Otsu, isodata, optimal. */
#include "algos.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define SQRT2 1.41421356237309504880
#define PI    3.14159265358979323846

/* ------------------------------------------------------------------ */
/* Aides                                                              */
/* ------------------------------------------------------------------ */

/* Gris + histogramme de l'entrée (RVB converti en BT.601). */
static int prepare_gray(const Image *in, Image **gray, long long h[256]) {
    if (!in) return fail(2, "missing --in");
    *gray = to_gray(in);
    if (!*gray) return fail(5, "out of memory");
    histogram256(*gray, h);
    return 0;
}

static const char *const KNOWN_NONE[] = { NULL };

/* ------------------------------------------------------------------ */
/* threshold : g = 255 si f >= T                                      */
/* ------------------------------------------------------------------ */

int algo_threshold(Ctx *c, const Image *in, const ParamList *ps) {
    static const char *const known[] = { "threshold", NULL };
    params_warn_unknown(ps, known);
    int t, rc;
    if ((rc = param_int(ps, "threshold", 128, 0, 255, &t))) return rc;
    if (!in) return fail(2, "missing --in");

    Image *g = to_gray(in);
    if (!g) return fail(5, "out of memory");
    Image *out = binarize(g, t);
    img_free(g);
    if (!out) return fail(5, "out of memory");
    rc = ctx_write_image(c, "result.pgm", out);
    img_free(out);
    return rc;
}

/* ------------------------------------------------------------------ */
/* threshold_multi : n seuils -> n+1 classes étalées sur 0..255        */
/* ------------------------------------------------------------------ */

#define MAX_THRESHOLDS 255

static int parse_thresholds(const char *s, int *t, int *n) {
    *n = 0;
    const char *p = s;
    for (;;) {
        while (*p == ' ') p++;
        if (!(*p >= '0' && *p <= '9'))
            return fail(2, "parametre 'thresholds' : entier attendu dans '%s'", s);
        long v = 0;
        while (*p >= '0' && *p <= '9') {
            v = v * 10 + (*p - '0');
            if (v > 100000) break;
            p++;
        }
        while (*p == ' ') p++;
        if (v < 0 || v > 255)
            return fail(2, "parametre 'thresholds' : seuil hors bornes [0, 255] dans '%s'", s);
        if (*n >= MAX_THRESHOLDS)
            return fail(2, "parametre 'thresholds' : trop de seuils (max %d)", MAX_THRESHOLDS);
        if (*n > 0 && v <= t[*n - 1])
            return fail(2, "parametre 'thresholds' : seuils non strictement croissants dans '%s'", s);
        t[(*n)++] = (int)v;
        if (*p == ',') { p++; continue; }
        if (*p == '\0') break;
        return fail(2, "parametre 'thresholds' : caractere inattendu '%c' dans '%s'", *p, s);
    }
    return 0;
}

int algo_threshold_multi(Ctx *c, const Image *in, const ParamList *ps) {
    static const char *const known[] = { "thresholds", NULL };
    params_warn_unknown(ps, known);
    const char *spec = param_find(ps, "thresholds");
    if (!spec) spec = "85,170";
    int th[MAX_THRESHOLDS], n, rc;
    if ((rc = parse_thresholds(spec, th, &n))) return rc;
    if (!in) return fail(2, "missing --in");

    Image *g = to_gray(in);
    if (!g) return fail(5, "out of memory");
    Image *out = img_new(g->w, g->h, 1);
    if (!out) { img_free(g); return fail(5, "out of memory"); }

    /* table de correspondance 256 entrées : classe = nb de seuils <= v */
    unsigned char lut[256];
    for (int v = 0; v < 256; v++) {
        int cls = 0;
        while (cls < n && v >= th[cls]) cls++;
        lut[v] = (unsigned char)(int)(cls * 255.0 / n + 0.5);
    }
    size_t total = (size_t)g->w * g->h;
    for (size_t i = 0; i < total; i++) out->px[i] = lut[g->px[i]];

    img_free(g);
    rc = ctx_write_image(c, "result.pgm", out);
    img_free(out);
    return rc;
}

/* ------------------------------------------------------------------ */
/* Otsu                                                               */
/* ------------------------------------------------------------------ */

int otsu_threshold(const long long h[256], double *sigma_w) {
    double N = 0, S = 0, Q = 0;
    for (int v = 0; v < 256; v++) {
        N += (double)h[v];
        S += (double)h[v] * v;
        Q += (double)h[v] * v * v;
    }
    int best_t = 0, found = 0;
    double best = 0.0;
    double n1 = 0, s1 = 0, q1 = 0;
    for (int t = 1; t < 256; t++) {
        /* ajoute la valeur t-1 à la classe 1 */
        n1 += (double)h[t - 1];
        s1 += (double)h[t - 1] * (t - 1);
        q1 += (double)h[t - 1] * (t - 1) * (t - 1);
        double n2 = N - n1;
        if (n1 <= 0 || n2 <= 0) continue;
        double s2 = S - s1, q2 = Q - q1;
        double sw = ((q1 - s1 * s1 / n1) + (q2 - s2 * s2 / n2)) / N;
        if (sw < 0) sw = 0;
        if (!found || sw < best - 1e-9) { best = sw; best_t = t; found = 1; }   /* égalité : plus petit T */
    }
    if (!found) {                        /* image constante */
        best = (N > 0) ? (Q - S * S / N) / N : 0.0;
        best_t = 0;
    }
    if (sigma_w) *sigma_w = best;
    return best_t;
}

int algo_otsu(Ctx *c, const Image *in, const ParamList *ps) {
    params_warn_unknown(ps, KNOWN_NONE);
    Image *g; long long h[256];
    int rc = prepare_gray(in, &g, h);
    if (rc) return rc;

    double sw;
    int t = otsu_threshold(h, &sw);
    Image *out = binarize(g, t);
    img_free(g);
    if (!out) return fail(5, "out of memory");
    rc = ctx_write_image(c, "result.pgm", out);
    img_free(out);
    if (rc) return rc;

    FILE *f = ctx_open_json(c, "threshold.json");
    if (!f) return 5;
    fprintf(f, "{\"threshold\":%d,\"sigma_within\":%.4f}\n", t, sw);
    return ctx_close_json(f);
}

/* ------------------------------------------------------------------ */
/* Isodata                                                            */
/* ------------------------------------------------------------------ */

double isodata_threshold(const long long h[256], int max_iter, int *iterations) {
    double N = 0, S = 0;
    for (int v = 0; v < 256; v++) { N += (double)h[v]; S += (double)h[v] * v; }
    double T = N > 0 ? S / N : 0.0;
    int it = 0;
    while (it < max_iter) {
        double n1 = 0, s1 = 0, n2 = 0, s2 = 0;
        for (int v = 0; v < 256; v++) {
            if ((double)v < T) { n1 += (double)h[v]; s1 += (double)h[v] * v; }
            else               { n2 += (double)h[v]; s2 += (double)h[v] * v; }
        }
        if (n1 <= 0 || n2 <= 0) break;            /* classe vide : on garde T */
        double Tn = (s1 / n1 + s2 / n2) / 2.0;
        it++;
        double d = fabs(Tn - T);
        T = Tn;
        if (d < 1.0) break;
    }
    if (iterations) *iterations = it;
    return T;
}

int algo_isodata(Ctx *c, const Image *in, const ParamList *ps) {
    static const char *const known[] = { "max_iter", NULL };
    params_warn_unknown(ps, known);
    int max_iter, rc;
    if ((rc = param_int(ps, "max_iter", 100, 1, 10000, &max_iter))) return rc;
    Image *g; long long h[256];
    if ((rc = prepare_gray(in, &g, h))) return rc;

    int iters;
    double T = isodata_threshold(h, max_iter, &iters);
    int t = (int)(T + 0.5);
    if (t < 0) t = 0;
    if (t > 255) t = 255;

    Image *out = binarize(g, t);
    img_free(g);
    if (!out) return fail(5, "out of memory");
    rc = ctx_write_image(c, "result.pgm", out);
    img_free(out);
    if (rc) return rc;

    FILE *f = ctx_open_json(c, "threshold.json");
    if (!f) return 5;
    fprintf(f, "{\"threshold\":%d,\"threshold_exact\":%.4f,\"iterations\":%d}\n", t, T, iters);
    return ctx_close_json(f);
}

/* ------------------------------------------------------------------ */
/* Seuillage optimal (deux gaussiennes, minimisation de l'erreur)      */
/* ------------------------------------------------------------------ */

static double gauss_pdf(double v, double mu, double var) {
    double d = v - mu;
    return exp(-d * d / (2.0 * var)) / sqrt(2.0 * PI * var);
}

static double norm_cdf(double z) { return 0.5 * erfc(-z / SQRT2); }

int optimal_threshold(const long long h[256], OptimalFit *f) {
    memset(f, 0, sizeof *f);
    double N = 0;
    for (int v = 0; v < 256; v++) N += (double)h[v];
    if (N <= 0) return fail(3, "empty histogram");

    /* Initialisation : partition isodata. */
    int dummy;
    double T0 = isodata_threshold(h, 100, &dummy);
    double n1 = 0, s1 = 0, q1 = 0, n2 = 0, s2 = 0, q2 = 0;
    for (int v = 0; v < 256; v++) {
        double hv = (double)h[v];
        if ((double)v < T0) { n1 += hv; s1 += hv * v; q1 += hv * v * v; }
        else                { n2 += hv; s2 += hv * v; q2 += hv * v * v; }
    }
    if (n1 <= 0 || n2 <= 0) {            /* image constante : rien à séparer */
        f->degenerate = 1;
        f->T = 0;
        f->p1 = 1.0; f->mu1 = n2 > 0 ? s2 / n2 : s1 / n1; f->sigma1 = 0.0;
        return 0;
    }
    const double VAR_MIN = 1.0;          /* sigma >= 1 niveau (discrétisation) */
    double p1 = n1 / N, mu1 = s1 / n1, var1 = q1 / n1 - mu1 * mu1;
    double p2 = n2 / N, mu2 = s2 / n2, var2 = q2 / n2 - mu2 * mu2;
    if (var1 < VAR_MIN) var1 = VAR_MIN;
    if (var2 < VAR_MIN) var2 = VAR_MIN;

    /* Algorithme EM sur l'histogramme (déterministe). */
    int it;
    for (it = 0; it < 200; it++) {
        double w1 = 0, m1 = 0, w2 = 0, m2 = 0;
        double g1[256];
        for (int v = 0; v < 256; v++) {
            g1[v] = 0.0;
            if (h[v] == 0) continue;
            double a = p1 * gauss_pdf(v, mu1, var1);
            double b = p2 * gauss_pdf(v, mu2, var2);
            double s = a + b;
            double r = (s < 1e-300) ? (fabs(v - mu1) <= fabs(v - mu2) ? 1.0 : 0.0) : a / s;
            g1[v] = r;
            w1 += h[v] * r;         m1 += h[v] * r * v;
            w2 += h[v] * (1.0 - r); m2 += h[v] * (1.0 - r) * v;
        }
        if (w1 < 1e-9 || w2 < 1e-9) break;
        double nm1 = m1 / w1, nm2 = m2 / w2;
        double v1 = 0, v2 = 0;
        for (int v = 0; v < 256; v++) {
            if (h[v] == 0) continue;
            v1 += h[v] * g1[v] * (v - nm1) * (v - nm1);
            v2 += h[v] * (1.0 - g1[v]) * (v - nm2) * (v - nm2);
        }
        v1 /= w1; v2 /= w2;
        if (v1 < VAR_MIN) v1 = VAR_MIN;
        if (v2 < VAR_MIN) v2 = VAR_MIN;
        double change = fmax(fabs(nm1 - mu1), fabs(nm2 - mu2));
        p1 = w1 / N; p2 = w2 / N;
        mu1 = nm1; mu2 = nm2; var1 = v1; var2 = v2;
        if (change < 1e-6) { it++; break; }
    }
    if (mu1 > mu2) {                     /* composante 1 = la plus sombre */
        double tmp;
        tmp = p1; p1 = p2; p2 = tmp;
        tmp = mu1; mu1 = mu2; mu2 = tmp;
        tmp = var1; var1 = var2; var2 = tmp;
    }
    double sd1 = sqrt(var1), sd2 = sqrt(var2);

    /* P(err)(T) : fond (classe 1) classé objet si v >= T, objet classé fond si v < T. */
    int best_t = 1;
    double best = 1e300;
    for (int t = 1; t < 256; t++) {
        double e1 = 1.0 - norm_cdf((t - 0.5 - mu1) / sd1);
        double e2 = norm_cdf((t - 0.5 - mu2) / sd2);
        double perr = p1 * e1 + p2 * e2;
        if (perr < best - 1e-12) { best = perr; best_t = t; }   /* égalité : plus petit T */
    }
    f->T = best_t; f->p_error = best;
    f->p1 = p1; f->mu1 = mu1; f->sigma1 = sd1;
    f->p2 = p2; f->mu2 = mu2; f->sigma2 = sd2;
    f->em_iterations = it;
    return 0;
}

int algo_threshold_optimal(Ctx *c, const Image *in, const ParamList *ps) {
    params_warn_unknown(ps, KNOWN_NONE);
    Image *g; long long h[256];
    int rc = prepare_gray(in, &g, h);
    if (rc) return rc;

    OptimalFit fit;
    rc = optimal_threshold(h, &fit);
    if (rc) { img_free(g); return rc; }
    Image *out = binarize(g, fit.T);
    img_free(g);
    if (!out) return fail(5, "out of memory");
    rc = ctx_write_image(c, "result.pgm", out);
    img_free(out);
    if (rc) return rc;

    FILE *f = ctx_open_json(c, "threshold.json");
    if (!f) return 5;
    fprintf(f, "{\"threshold\":%d,\"p_error\":%.6f,"
               "\"background\":{\"weight\":%.4f,\"mean\":%.4f,\"sigma\":%.4f},"
               "\"object\":{\"weight\":%.4f,\"mean\":%.4f,\"sigma\":%.4f},"
               "\"iterations\":%d}\n",
            fit.T, fit.p_error,
            fit.p1, fit.mu1, fit.sigma1,
            fit.p2, fit.mu2, fit.sigma2,
            fit.em_iterations);
    return ctx_close_json(f);
}
