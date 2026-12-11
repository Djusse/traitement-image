#include "util.h"
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <math.h>

/* ==================== Erreurs ==================== */

static char g_msg[512] = "";

int fail(int code, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_msg, sizeof g_msg, fmt, ap);
    va_end(ap);
    fprintf(stderr, "%s\n", g_msg);
    return code;
}

const char *last_error(void) { return g_msg; }

/* ==================== Paramètres ==================== */

const char *param_find(const ParamList *ps, const char *name) {
    /* la dernière occurrence l'emporte */
    for (int i = ps->n - 1; i >= 0; i--)
        if (strcmp(ps->items[i].name, name) == 0) return ps->items[i].value;
    return NULL;
}

int param_int(const ParamList *ps, const char *name, int def, int lo, int hi, int *out) {
    const char *v = param_find(ps, name);
    if (!v) { *out = def; return 0; }
    if (*v == '\0' || strspn(v, "+-0123456789") != strlen(v))
        return fail(2, "parametre '%s' : entier attendu, recu '%s'", name, v);
    char *end;
    errno = 0;
    long x = strtol(v, &end, 10);
    if (*end != '\0' || end == v || errno == ERANGE || x < -2147483647L || x > 2147483647L)
        return fail(2, "parametre '%s' : entier invalide '%s'", name, v);
    if (x < lo || x > hi)
        return fail(2, "parametre '%s' = %ld hors bornes [%d, %d]", name, x, lo, hi);
    *out = (int)x;
    return 0;
}

int param_float(const ParamList *ps, const char *name, double def, double lo, double hi, double *out) {
    const char *v = param_find(ps, name);
    if (!v) { *out = def; return 0; }
    if (*v == '\0' || strspn(v, "+-.0123456789eE") != strlen(v))
        return fail(2, "parametre '%s' : decimal attendu (point, sans virgule), recu '%s'", name, v);
    char *end;
    errno = 0;
    double x = strtod(v, &end);
    if (*end != '\0' || end == v || errno == ERANGE || !isfinite(x))
        return fail(2, "parametre '%s' : decimal invalide '%s'", name, v);
    if (x < lo || x > hi)
        return fail(2, "parametre '%s' = %g hors bornes [%g, %g]", name, x, lo, hi);
    *out = x;
    return 0;
}

int param_enum(const ParamList *ps, const char *name, const char *const *values, int def, int *out) {
    const char *v = param_find(ps, name);
    if (!v) { *out = def; return 0; }
    for (int i = 0; values[i]; i++)
        if (strcmp(v, values[i]) == 0) { *out = i; return 0; }
    char list[256] = "";
    for (int i = 0; values[i]; i++) {
        if (i) strncat(list, ", ", sizeof list - strlen(list) - 1);
        strncat(list, values[i], sizeof list - strlen(list) - 1);
    }
    return fail(2, "parametre '%s' : valeur '%s' inconnue (attendu : %s)", name, v, list);
}

void params_warn_unknown(const ParamList *ps, const char *const *known) {
    for (int i = 0; i < ps->n; i++) {
        int ok = 0;
        for (int j = 0; known[j]; j++)
            if (strcmp(ps->items[i].name, known[j]) == 0) { ok = 1; break; }
        if (!ok) fprintf(stderr, "avertissement : parametre '%s' ignore\n", ps->items[i].name);
    }
}

/* ==================== RNG xorshift32 ==================== */

void rng_init(Rng *r, uint32_t seed) { r->s = seed ? seed : 1234u; }

uint32_t rng_next(Rng *r) {
    uint32_t x = r->s;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return r->s = x;
}

double rng_double(Rng *r) { return (double)rng_next(r) / 4294967296.0; }

/* ==================== Images ==================== */

Image *to_gray(const Image *im) {
    Image *g = img_new(im->w, im->h, 1);
    if (!g) return NULL;
    if (im->c == 1) {
        memcpy(g->px, im->px, (size_t)im->w * im->h);
        return g;
    }
    for (int y = 0; y < im->h; y++)
        for (int x = 0; x < im->w; x++) {
            double v = 0.299 * img_get(im, x, y, 0)
                     + 0.587 * img_get(im, x, y, 1)
                     + 0.114 * img_get(im, x, y, 2);
            img_set(g, x, y, 0, v);
        }
    return g;
}

void histogram256(const Image *gray, long long h[256]) {
    memset(h, 0, 256 * sizeof(long long));
    size_t n = (size_t)gray->w * gray->h;
    for (size_t i = 0; i < n; i++) h[gray->px[i]]++;
}

Image *binarize(const Image *gray, int t) {
    Image *o = img_new(gray->w, gray->h, 1);
    if (!o) return NULL;
    size_t n = (size_t)gray->w * gray->h;
    for (size_t i = 0; i < n; i++) o->px[i] = gray->px[i] >= t ? 255 : 0;
    return o;
}

/* ==================== Sorties ==================== */

static void ctx_register(Ctx *c, const char *name) {
    if (c->n_outputs < 8) {
        snprintf(c->outputs[c->n_outputs], sizeof c->outputs[0], "%s", name);
        c->n_outputs++;
    }
}

int ctx_write_image(Ctx *c, const char *name, const Image *im) {
    char path[1400];
    snprintf(path, sizeof path, "%s/%s", c->out_dir, name);
    if (!img_write(path, im)) return fail(5, "cannot write %s", path);
    ctx_register(c, name);
    return 0;
}

FILE *ctx_open_json(Ctx *c, const char *name) {
    char path[1400];
    snprintf(path, sizeof path, "%s/%s", c->out_dir, name);
    FILE *f = fopen(path, "w");
    if (!f) { fail(5, "cannot write %s", path); return NULL; }
    ctx_register(c, name);
    return f;
}

int ctx_close_json(FILE *f) {
    int bad = ferror(f);
    if (fclose(f) != 0) bad = 1;
    return bad ? fail(5, "write error on JSON output") : 0;
}
