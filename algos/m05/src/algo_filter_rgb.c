/* filter_rgb (bonus) — filtrage d'une image couleur canal par canal.
 * Le filtre choisi (paramètre `filter`) est appliqué indépendamment sur les
 * canaux R, G et B, puis les trois résultats sont recombinés en une image
 * couleur (result.ppm). Les autres algorithmes du lot convertissent la
 * couleur en gris ; celui-ci conserve les couleurs.
 *
 * Paramètres : filter (enum, défaut gaussian) + l'union des paramètres des
 * filtres. Seuls ceux du filtre choisi sont utilisés ; ksize, sigma, amount,
 * normalize et border sont tout de même validés (type et bornes). */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "algos.h"
#include "conv.h"

typedef struct {
    const char *name;
    AlgoFn      fn;
    const char *const *params;   /* paramètres transmis au filtre */
} SubFilter;

static const char *const P_CONVOLVE[] = { "preset", "ksize", "kernel", "normalize", "border", NULL };
static const char *const P_KSIZE[]    = { "ksize", NULL };
static const char *const P_GAUSS[]    = { "ksize", "sigma", NULL };
static const char *const P_SHARPEN[]  = { "amount", "ksize", "sigma", NULL };
static const char *const P_NONE[]     = { NULL };

static const SubFilter FILTERS[] = {
    { "convolve",           algo_convolve,           P_CONVOLVE },
    { "mean",               algo_mean,               P_KSIZE },
    { "gaussian",           algo_gaussian,           P_GAUSS },
    { "gaussian_separable", algo_gaussian_separable, P_GAUSS },
    { "sharpen",            algo_sharpen,            P_SHARPEN },
    { "emboss",             algo_emboss,             P_NONE },
};
#define NFILTERS ((int)(sizeof FILTERS / sizeof FILTERS[0]))
static const char *const FILTER_NAMES[NFILTERS] = {
    "convolve", "mean", "gaussian", "gaussian_separable", "sharpen", "emboss"
};

/* Valeurs par défaut de filter_rgb (identiques au manifeste). Elles sont
 * transmises explicitement au sous-filtre : sans cela il prendrait SES
 * propres défauts (ex. ksize = 5 pour gaussian) au lieu de ceux annoncés. */
static const char *const DEFAULTS[][2] = {
    { "ksize", "3" }, { "sigma", "1.0" }, { "amount", "1.0" }, { "normalize", "false" },
    { "border", "replicate" }, { "preset", "custom" }, { "kernel", "0,0,0,0,1,0,0,0,0" },
};

/* Construit les paramètres du sous-filtre : uniquement ceux qu'il connaît,
 * valeur de l'utilisateur sinon défaut de filter_rgb. */
static void sub_params(const Params *ps, const SubFilter *sf, Params *sub) {
    memset(sub, 0, sizeof *sub);
    for (const char *const *name = sf->params; *name; name++) {
        const char *value = NULL;
        for (int i = 0; i < ps->n && !value; i++)
            if (strcmp(ps->items[i].name, *name) == 0) value = ps->items[i].value;
        for (size_t d = 0; d < sizeof DEFAULTS / sizeof DEFAULTS[0] && !value; d++)
            if (strcmp(DEFAULTS[d][0], *name) == 0) value = DEFAULTS[d][1];
        Param *q = &sub->items[sub->n++];
        snprintf(q->name, sizeof q->name, "%s", *name);
        snprintf(q->value, sizeof q->value, "%s", value);
    }
}

int algo_filter_rgb(Params *ps, const Image *in, Image **out) {
    int filter, ksize, normalize, border;
    double sigma, amount;
    const char *ignored;

    /* validation de tous les paramètres déclarés (bornes les plus larges) */
    if (p_enum(ps, "filter", FILTER_NAMES, NFILTERS, 2, &filter)) return 2;
    if (p_int(ps, "ksize", 3, 3, 31, 1, &ksize)) return 2;
    if (p_float(ps, "sigma", 1.0, 0.1, 10.0, &sigma)) return 2;
    if (p_float(ps, "amount", 1.0, 0.0, 5.0, &amount)) return 2;
    if (p_bool(ps, "normalize", 0, &normalize)) return 2;
    if (p_enum(ps, "border", BORDER_NAMES, 4, BORDER_REPLICATE, &border)) return 2;
    p_string(ps, "preset", "custom", &ignored);
    p_string(ps, "kernel", "", &ignored);
    /* un paramètre inconnu est rejeté ensuite par main (p_check_unused) */

    /* validation spécifique au filtre choisi (ex. ksize ≤ 15 pour mean) */
    const SubFilter *sf = &FILTERS[filter];
    Params sub;
    sub_params(ps, sf, &sub);
    if (sf->fn(&sub, NULL, NULL) != 0) {
        snprintf(ps->err, sizeof ps->err, "filter %s: %.400s", sf->name, sub.err);
        return 2;
    }
    if (!in) return 0;

    /* filtrage indépendant de chaque canal */
    *out = img_new(in->w, in->h, 3);
    if (!*out) { snprintf(ps->err, sizeof ps->err, "out of memory"); return 5; }
    for (int ch = 0; ch < 3; ch++) {
        Plane *p = plane_new(in->w, in->h), *r = NULL;
        if (!p) { img_free(*out); *out = NULL; return 5; }
        for (int y = 0; y < in->h; y++)
            for (int x = 0; x < in->w; x++) p->d[(size_t)y * in->w + x] = img_get(in, x, y, ch);
        sub_params(ps, sf, &sub);
        int rc = sf->fn(&sub, p, &r);
        plane_free(p);
        if (rc != 0) {
            snprintf(ps->err, sizeof ps->err, "%s", sub.err);
            img_free(*out);
            *out = NULL;
            return rc;
        }
        for (int y = 0; y < in->h; y++)
            for (int x = 0; x < in->w; x++) img_set(*out, x, y, ch, r->d[(size_t)y * in->w + x]);
        plane_free(r);
    }
    return 0;
}

/* ------------------------------------------------------------------ */

static int run_rgb(const Image *in, const char *a, const char *b, Image **out) {
    Params ps;
    memset(&ps, 0, sizeof ps);
    if (a) params_add(&ps, a);
    if (b) params_add(&ps, b);
    return algo_filter_rgb(&ps, in, out);
}

int selftest_filter_rgb(void) {
    int f = 0;
    const int w = 9, h = 7;
    Image *im = img_new(w, h, 3), *o = NULL;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            im->px[(y * w + x) * 3 + 0] = (unsigned char)(x * 25);      /* R : rampe  */
            im->px[(y * w + x) * 3 + 1] = (unsigned char)(y * 30);      /* G : rampe  */
            im->px[(y * w + x) * 3 + 2] = (unsigned char)(x == 4 ? 255 : 0); /* B : ligne */
        }

    /* chaque canal = filtre appliqué au canal seul */
    int ok = run_rgb(im, "filter=mean", NULL, &o) == 0;
    for (int ch = 0; ok && ch < 3; ch++) {
        Plane *p = plane_new(w, h), *r = NULL;
        for (int i = 0; i < w * h; i++) p->d[i] = im->px[i * 3 + ch];
        Params ps;
        memset(&ps, 0, sizeof ps);
        algo_mean(&ps, p, &r);
        for (int i = 0; ok && i < w * h; i++)
            ok = o->px[i * 3 + ch] == (unsigned char)(int)(fmin(255, fmax(0, r->d[i])) + 0.5);
        plane_free(p);
        plane_free(r);
    }
    f += st_check(ok, "filter_rgb: chaque canal filtré indépendamment (mean)");
    img_free(o); o = NULL;

    /* canal bleu : la ligne verticale est étalée sur 3 colonnes, R et G inchangés en x/y */
    ok = run_rgb(im, "filter=mean", NULL, &o) == 0 && o->px[(3 * w + 3) * 3 + 2] == 85 &&
         o->px[(3 * w + 1) * 3 + 2] == 0;
    f += st_check(ok, "filter_rgb: les canaux ne se mélangent pas");
    img_free(o); o = NULL;

    /* défaut ksize = 3 (manifeste de filter_rgb), pas celui de gaussian (5) */
    Image *a = NULL, *b = NULL;
    ok = run_rgb(im, NULL, NULL, &a) == 0 && run_rgb(im, "filter=gaussian", "ksize=3", &b) == 0 &&
         memcmp(a->px, b->px, (size_t)w * h * 3) == 0;
    f += st_check(ok, "filter_rgb: défauts du manifeste transmis au filtre (ksize = 3)");
    img_free(a);
    img_free(b);

    f += st_check(run_rgb(NULL, "filter=median", NULL, &o) == 2, "filter_rgb: rejette un filtre inconnu");
    f += st_check(run_rgb(NULL, "filter=mean", "ksize=21", &o) == 2,
                  "filter_rgb: applique les bornes du filtre choisi (mean : ksize ≤ 15)");
    f += st_check(run_rgb(NULL, "filter=gaussian", "sigma=50", &o) == 2, "filter_rgb: rejette sigma hors bornes");
    img_free(im);
    return f;
}
