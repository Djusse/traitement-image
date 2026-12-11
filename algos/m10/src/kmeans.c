/* Chapitre 6.2 — k-moyennes sur l'intensité (gris) ou la couleur (RVB). */
#include "algos.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

static double dist2(const unsigned char *p, const double *c, int d) {
    double s = 0;
    for (int i = 0; i < d; i++) { double t = (double)p[i] - c[i]; s += t * t; }
    return s;
}

int kmeans_cluster(const unsigned char *data, size_t n, int d, int k,
                   int max_iter, uint32_t seed,
                   double centers[16][3], int *labels,
                   int *iterations, int *converged) {
    if (n < (size_t)k) return fail(4, "k=%d plus grand que le nombre de pixels (%zu)", k, n);

    double *D2 = malloc(n * sizeof *D2);
    if (!D2) return fail(5, "out of memory");
    memset(centers, 0, 16 * 3 * sizeof(double));

    /* ---- Initialisation k-means++ (RNG xorshift32 imposé) ---- */
    Rng rng; rng_init(&rng, seed);
    size_t idx = (size_t)(rng_double(&rng) * (double)n);
    if (idx >= n) idx = n - 1;
    for (int j = 0; j < d; j++) centers[0][j] = data[idx * d + j];
    for (size_t i = 0; i < n; i++) D2[i] = dist2(data + i * d, centers[0], d);

    for (int c = 1; c < k; c++) {
        double sum = 0;
        for (size_t i = 0; i < n; i++) sum += D2[i];
        if (sum <= 0.0) {                           /* tous les points sont déjà des centres */
            idx = (size_t)(rng_double(&rng) * (double)n);
            if (idx >= n) idx = n - 1;
        } else {
            double target = rng_double(&rng) * sum, cum = 0;
            size_t last_pos = 0;
            idx = n;
            for (size_t i = 0; i < n; i++) {
                if (D2[i] > 0) last_pos = i;
                cum += D2[i];
                if (cum > target && D2[i] > 0) { idx = i; break; }
            }
            if (idx == n) idx = last_pos;           /* arrondi flottant */
        }
        for (int j = 0; j < d; j++) centers[c][j] = data[idx * d + j];
        for (size_t i = 0; i < n; i++) {
            double t = dist2(data + i * d, centers[c], d);
            if (t < D2[i]) D2[i] = t;
        }
    }
    free(D2);

    /* ---- Itérations de Lloyd ---- */
    for (size_t i = 0; i < n; i++) labels[i] = -1;
    int it = 0, conv = 0;
    while (it < max_iter) {
        int changed = 0;
        it++;
        for (size_t i = 0; i < n; i++) {
            const unsigned char *p = data + i * d;
            int best = 0;
            double bd = dist2(p, centers[0], d);
            for (int c = 1; c < k; c++) {
                double t = dist2(p, centers[c], d);
                if (t < bd) { bd = t; best = c; }  /* égalité : plus petit indice */
            }
            if (labels[i] != best) { labels[i] = best; changed = 1; }
        }
        if (!changed) { conv = 1; break; }
        double sums[16][3] = {{0}};
        long long cnt[16] = {0};
        for (size_t i = 0; i < n; i++) {
            int l = labels[i];
            cnt[l]++;
            for (int j = 0; j < d; j++) sums[l][j] += data[i * d + j];
        }
        for (int c = 0; c < k; c++)
            if (cnt[c] > 0)                       /* cluster vide : centre conservé */
                for (int j = 0; j < d; j++) centers[c][j] = sums[c][j] / (double)cnt[c];
    }
    *iterations = it;
    *converged = conv;
    return 0;
}

int algo_kmeans(Ctx *c, const Image *in, const ParamList *ps) {
    static const char *const known[] = { "k", "space", "max_iter", "seed", NULL };
    static const char *const spaces[] = { "gray", "rgb", NULL };
    params_warn_unknown(ps, known);

    int k, space, max_iter, seed, rc;
    if ((rc = param_int(ps, "k", 3, 2, 16, &k))) return rc;
    if ((rc = param_enum(ps, "space", spaces, 0, &space))) return rc;
    if ((rc = param_int(ps, "max_iter", 100, 1, 10000, &max_iter))) return rc;
    if ((rc = param_int(ps, "seed", 1234, 0, 2147483647, &seed))) return rc;
    if (!in) return fail(2, "missing --in");
    if (space == 1 && in->c != 3)
        return fail(4, "space=rgb demande une image couleur (entree en niveaux de gris)");

    Image *g = NULL;
    const unsigned char *data;
    int d;
    if (space == 0) {                    /* intensité : RVB converti en gris */
        g = to_gray(in);
        if (!g) return fail(5, "out of memory");
        data = g->px; d = 1;
    } else {
        data = in->px; d = 3;
    }

    size_t n = (size_t)in->w * in->h;
    int *labels = malloc(n * sizeof *labels);
    if (!labels) { img_free(g); return fail(5, "out of memory"); }
    double centers[16][3];
    int iters, conv;
    rc = kmeans_cluster(data, n, d, k, max_iter, (uint32_t)seed, centers, labels, &iters, &conv);
    img_free(g);
    if (rc) { free(labels); return rc; }

    /* Image segmentée : chaque pixel prend la valeur (couleur) de son centre. */
    Image *out = img_new(in->w, in->h, d);
    if (!out) { free(labels); return fail(5, "out of memory"); }
    long long counts[16] = {0};
    for (size_t i = 0; i < n; i++) {
        int l = labels[i];
        counts[l]++;
        for (int j = 0; j < d; j++) out->px[i * d + j] = (unsigned char)(int)(centers[l][j] + 0.5);
    }
    free(labels);
    rc = ctx_write_image(c, d == 1 ? "result.pgm" : "result.ppm", out);
    img_free(out);
    if (rc) return rc;

    FILE *f = ctx_open_json(c, "centers.json");
    if (!f) return 5;
    fprintf(f, "{\"k\":%d,\"space\":\"%s\",\"centers\":[", k, spaces[space]);
    for (int i = 0; i < k; i++) {
        fprintf(f, "%s[", i ? "," : "");
        for (int j = 0; j < d; j++) fprintf(f, "%s%.2f", j ? "," : "", centers[i][j]);
        fprintf(f, "]");
    }
    fprintf(f, "],\"counts\":[");
    for (int i = 0; i < k; i++) fprintf(f, "%s%lld", i ? "," : "", counts[i]);
    fprintf(f, "],\"iterations\":%d,\"converged\":%s}\n", iters, conv ? "true" : "false");
    return ctx_close_json(f);
}
