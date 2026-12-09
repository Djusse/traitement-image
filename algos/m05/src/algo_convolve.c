/* convolve — convolution générique avec un noyau fourni par l'utilisateur.
 * Paramètres : preset (noyau prédéfini, défaut custom), ksize (impair 3–15,
 * défaut 3), kernel (ksize² flottants CSV, ligne par ligne), normalize (bool,
 * défaut false), border (défaut replicate).
 * Si preset != custom, ksize et kernel sont ignorés (le noyau est imposé). */
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "algos.h"
#include "conv.h"

#define CONVOLVE_KMAX 15

/* Noyaux prédéfinis (cours, chapitres 3 et 5), ligne par ligne. */
typedef struct {
    const char *name;
    int ksize;
    double div;            /* diviseur appliqué à tous les coefficients */
    double k[25];
} Preset;

static const Preset PRESETS[] = {
    { "identity",   3, 1.0,        { 0, 0, 0,  0, 1, 0,  0, 0, 0 } },
    { "box3",       3, 9.0,        { 1, 1, 1,  1, 1, 1,  1, 1, 1 } },
    { "gauss3",     3, 16.0,       { 1, 2, 1,  2, 4, 2,  1, 2, 1 } },
    { "gauss5",     5, 98.0,       { 1, 2, 3, 2, 1,
                                     2, 6, 8, 6, 2,
                                     3, 8,10, 8, 3,
                                     2, 6, 8, 6, 2,
                                     1, 2, 3, 2, 1 } },               /* masque du cours */
    { "sobel_x",    3, 1.0,        { -1, 0, 1,  -2, 0, 2,  -1, 0, 1 } },
    { "sobel_y",    3, 1.0,        { -1,-2,-1,   0, 0, 0,   1, 2, 1 } },
    { "prewitt_x",  3, 1.0,        { -1, 0, 1,  -1, 0, 1,  -1, 0, 1 } },
    { "prewitt_y",  3, 1.0,        { -1,-1,-1,   0, 0, 0,   1, 1, 1 } },
    { "laplacian4", 3, 1.0,        {  0, 1, 0,   1,-4, 1,   0, 1, 0 } },
    { "laplacian8", 3, 1.0,        {  1, 1, 1,   1,-8, 1,   1, 1, 1 } },
    { "sharpen3",   3, 1.0,        {  0,-1, 0,  -1, 5,-1,   0,-1, 0 } },
};
#define NPRESETS ((int)(sizeof PRESETS / sizeof PRESETS[0]))

/* "custom" + noms des presets, dans l'ordre du manifeste */
static const char *const PRESET_NAMES[NPRESETS + 1] = {
    "custom", "identity", "box3", "gauss3", "gauss5", "sobel_x", "sobel_y",
    "prewitt_x", "prewitt_y", "laplacian4", "laplacian8", "sharpen3"
};

/* Lit "a,b,c,..." : exactement n flottants finis. Retourne 0 ou 2. */
static int parse_kernel(Params *ps, const char *s, double *k, int n) {
    int count = 0;
    const char *p = s;
    for (;;) {
        while (isspace((unsigned char)*p)) p++;
        char *end;
        errno = 0;
        double v = strtod(p, &end);
        if (end == p || errno == ERANGE || !isfinite(v)) {
            snprintf(ps->err, sizeof ps->err,
                     "parameter 'kernel': value #%d is not a number", count + 1);
            return 2;
        }
        if (count < n) k[count] = v;
        count++;
        p = end;
        while (isspace((unsigned char)*p)) p++;
        if (*p == '\0') break;
        if (*p != ',') {
            snprintf(ps->err, sizeof ps->err,
                     "parameter 'kernel': unexpected character '%c' (use ',' between values and '.' for decimals)", *p);
            return 2;
        }
        p++;
    }
    if (count != n) {
        snprintf(ps->err, sizeof ps->err,
                 "parameter 'kernel': %d values given, ksize*ksize = %d expected", count, n);
        return 2;
    }
    return 0;
}

int algo_convolve(Params *ps, const Plane *in, Plane **out) {
    int preset, ksize, normalize, border;
    const char *kstr;
    double k[CONVOLVE_KMAX * CONVOLVE_KMAX];

    if (p_enum(ps, "preset", PRESET_NAMES, NPRESETS + 1, 0, &preset)) return 2;
    if (p_int(ps, "ksize", 3, 3, CONVOLVE_KMAX, 1, &ksize)) return 2;
    p_string(ps, "kernel", "0,0,0,0,1,0,0,0,0", &kstr);
    if (p_bool(ps, "normalize", 0, &normalize)) return 2;
    if (p_enum(ps, "border", BORDER_NAMES, 4, BORDER_REPLICATE, &border)) return 2;
    if (preset == 0) {
        if (parse_kernel(ps, kstr, k, ksize * ksize)) return 2;
    } else {
        const Preset *pr = &PRESETS[preset - 1];
        ksize = pr->ksize;
        for (int i = 0; i < ksize * ksize; i++) k[i] = pr->k[i] / pr->div;
    }
    if (!in) return 0;

    /* normalisation AVANT application ; ignorée si la somme est nulle (§4) */
    double s = kernel_sum(k, ksize * ksize);
    if (normalize && fabs(s) > 1e-12)
        for (int i = 0; i < ksize * ksize; i++) k[i] /= s;

    *out = plane_new(in->w, in->h);
    if (!*out) { snprintf(ps->err, sizeof ps->err, "out of memory"); return 5; }
    conv2d(in, *out, k, ksize, ksize, border);
    return 0;
}

/* ------------------------------------------------------------------ */

static Plane *ramp3x3(void) {           /* 1 2 3 / 4 5 6 / 7 8 9 */
    Plane *p = plane_new(3, 3);
    for (int i = 0; i < 9; i++) p->d[i] = i + 1;
    return p;
}

static int run_conv(const Plane *in, const char *const *kv, Plane **out) {
    Params ps;
    memset(&ps, 0, sizeof ps);
    for (; *kv; kv++) params_add(&ps, *kv);
    return algo_convolve(&ps, in, out);
}

int selftest_convolve(void) {
    int f = 0;
    Plane *in = ramp3x3(), *o = NULL;

    /* noyau identité par défaut */
    const char *id[] = { NULL };
    f += st_check(run_conv(in, id, &o) == 0 && memcmp(o->d, in->d, 9 * sizeof(double)) == 0,
                  "convolve: noyau identité par défaut -> image inchangée");
    plane_free(o); o = NULL;

    /* corrélation (masque non retourné) : coefficient à droite -> R(x,y)=I(x+1,y) */
    const char *right[] = { "kernel=0,0,0,0,0,1,0,0,0", "border=zero", NULL };
    f += st_check(run_conv(in, right, &o) == 0 && o->d[4] == 6.0 && o->d[2] == 0.0,
                  "convolve: corrélation, masque non retourné (centre=6, bord zero=0)");
    plane_free(o); o = NULL;

    /* replicate : coin haut-gauche d'une boîte 3x3 non normalisée
     * voisinage répliqué = 1 1 2 / 1 1 2 / 4 4 5 -> 21 */
    const char *box[] = { "kernel=1,1,1,1,1,1,1,1,1", NULL };
    f += st_check(run_conv(in, box, &o) == 0 && o->d[0] == 21.0,
                  "convolve: bord replicate (coin = 21)");
    plane_free(o); o = NULL;

    /* zero : coin = 1+2+4+5 = 12 */
    const char *boxz[] = { "kernel=1,1,1,1,1,1,1,1,1", "border=zero", NULL };
    f += st_check(run_conv(in, boxz, &o) == 0 && o->d[0] == 12.0,
                  "convolve: bord zero (coin = 12)");
    plane_free(o); o = NULL;

    /* mirror : voisinage du coin = 5 4 5 / 2 1 2 / 5 4 5 -> 33 */
    const char *boxm[] = { "kernel=1,1,1,1,1,1,1,1,1", "border=mirror", NULL };
    f += st_check(run_conv(in, boxm, &o) == 0 && o->d[0] == 33.0,
                  "convolve: bord mirror (coin = 33)");
    plane_free(o); o = NULL;

    /* partial + normalize : moyenne des seuls pixels présents, coin = 12/4 = 3 */
    const char *boxp[] = { "kernel=1,1,1,1,1,1,1,1,1", "border=partial", "normalize=true", NULL };
    f += st_check(run_conv(in, boxp, &o) == 0 && fabs(o->d[0] - 3.0) < 1e-12 &&
                  fabs(o->d[4] - 5.0) < 1e-12,
                  "convolve: bord partial + normalize (coin = 3, centre = 5)");
    plane_free(o); o = NULL;

    /* normalize sur un noyau de somme nulle : pas de normalisation */
    const char *sob[] = { "kernel=-1,0,1,-2,0,2,-1,0,1", "normalize=true", NULL };
    f += st_check(run_conv(in, sob, &o) == 0 && o->d[4] == 8.0,
                  "convolve: somme nulle -> normalize ignoré (Sobel centre = 8)");
    plane_free(o); o = NULL;

    /* validations : nombre de valeurs, taille paire, virgule décimale */
    const char *bad1[] = { "kernel=1,1,1", NULL };
    const char *bad2[] = { "ksize=4", NULL };
    const char *bad3[] = { "kernel=0,0,0,0,1;5,0,0,0,0", NULL };
    const char *bad4[] = { "border=wrap", NULL };
    f += st_check(run_conv(NULL, bad1, &o) == 2, "convolve: rejette ksize² != nombre de valeurs");
    f += st_check(run_conv(NULL, bad2, &o) == 2, "convolve: rejette une taille paire");
    f += st_check(run_conv(NULL, bad3, &o) == 2, "convolve: rejette un séparateur invalide");
    f += st_check(run_conv(NULL, bad4, &o) == 2, "convolve: rejette un mode de bord inconnu");

    /* presets */
    const char *pid[] = { "preset=identity", "kernel=1,2", NULL };
    f += st_check(run_conv(in, pid, &o) == 0 && memcmp(o->d, in->d, 9 * sizeof(double)) == 0,
                  "convolve: preset identity (kernel ignoré)");
    plane_free(o); o = NULL;
    const char *psx[] = { "preset=sobel_x", NULL };
    f += st_check(run_conv(in, psx, &o) == 0 && o->d[4] == 8.0,
                  "convolve: preset sobel_x = noyau saisi à la main (centre = 8)");
    plane_free(o); o = NULL;
    const char *pg5[] = { "preset=gauss5", NULL };
    int ok = run_conv(in, pg5, &o) == 0;
    f += st_check(ok && fabs(o->d[4] - 5.0) < 1e-12 && fabs(kernel_sum(PRESETS[3].k, 25) - 98) < 1e-12,
                  "convolve: preset gauss5 du cours (somme 98, normalisé)");
    plane_free(o); o = NULL;
    const char *pbad[] = { "preset=roberts", NULL };
    f += st_check(run_conv(NULL, pbad, &o) == 2, "convolve: rejette un preset inconnu");

    plane_free(in);
    return f;
}
