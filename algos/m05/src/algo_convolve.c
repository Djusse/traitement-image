/* algo_convolve.c — Convolution générique (cours, chapitre 3, diapositives
 * 4 à 14 : « cœur pédagogique du chapitre »).
 *
 * L'utilisateur fournit un noyau ksize × ksize, ligne par ligne :
 *     --param ksize=3 --param kernel=-1,0,1,-2,0,2,-1,0,1      (Sobel x)
 * et le programme calcule, pour chaque pixel, la somme des produits
 * pixel × coefficient sur le voisinage (corrélation, §4 — voir conv.c).
 *
 * normalize=true : on divise d'abord chaque coefficient par leur somme
 * (diapositive 14 : « on divisera le résultat par la somme des
 * coefficients du masque » pour ne pas changer la luminance). Si la somme
 * vaut 0 (noyau dérivateur comme Sobel), on ne normalise pas (§4).
 *
 * Le résultat est arrondi et ramené dans 0..255 : les valeurs négatives
 * d'un noyau dérivateur deviennent 0 (pas de décalage +128 ici, voir
 * emboss pour cette visualisation).
 *
 * Couleur : la même convolution s'applique à chaque canal.
 */
#include "m05.h"

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdlib.h>

int m05_parse_kernel(const char *text, double *k, int n, char *msg, size_t msglen) {
    const char *p = text;
    int count = 0;
    for (;;) {
        while (isspace((unsigned char)*p)) p++;
        char *end;
        errno = 0;
        double v = strtod(p, &end);
        if (end == p || errno == ERANGE || !isfinite(v)) {
            snprintf(msg, msglen, "kernel: value #%d is not a number", count + 1);
            return RC_ARGS;
        }
        if (count == n) {
            snprintf(msg, msglen, "kernel: more than %d values (ksize² expected)", n);
            return RC_ARGS;
        }
        k[count++] = v;
        p = end;
        while (isspace((unsigned char)*p)) p++;
        if (*p == '\0') break;
        if (*p != ',') {
            snprintf(msg, msglen, "kernel: unexpected character '%c' after value #%d", *p, count);
            return RC_ARGS;
        }
        p++;  /* virgule */
    }
    if (count != n) {
        snprintf(msg, msglen, "kernel: expected %d values (ksize²), got %d", n, count);
        return RC_ARGS;
    }
    return RC_OK;
}

void m05_normalize_kernel(double *k, int n) {
    double s = 0.0;
    for (int i = 0; i < n; i++) s += k[i];
    if (s == 0.0) return;          /* §4 : somme nulle -> pas de normalisation */
    for (int i = 0; i < n; i++) k[i] /= s;
}

/* Doit correspondre exactement à "params" dans manifest.json. */
static const ParamSpec CONVOLVE_PARAMS[] = {
    { .name = "ksize",     .type = PT_INT,    .def = "3", .bounded = 1, .min = 1, .max = 15 },
    { .name = "kernel",    .type = PT_STRING, .def = "0,0,0,0,1,0,0,0,0" },
    { .name = "normalize", .type = PT_BOOL,   .def = "false" },
    { .name = "border",    .type = PT_ENUM,   .def = "replicate", .choices = BORDER_CHOICES },
};

static int run_convolve(const Image *in, const Params *p, Ctx *ctx) {
    int ksize = (int)params_num(p, "ksize");
    if (ksize % 2 == 0)
        return ctx_fail(ctx, RC_ARGS, "ksize must be odd (got %d)", ksize);

    int n = ksize * ksize;
    double k[15 * 15];
    char msg[256];
    if (m05_parse_kernel(params_str(p, "kernel"), k, n, msg, sizeof msg) != RC_OK)
        return ctx_fail(ctx, RC_ARGS, "%s", msg);
    if (params_num(p, "normalize") != 0.0) m05_normalize_kernel(k, n);

    Image *out = conv_image(in, k, ksize, ksize, border_from_name(params_str(p, "border")));
    if (!out) return ctx_fail(ctx, RC_INTERNAL, "out of memory");
    int rc = ctx_write_image(ctx, "result", out);
    img_free(out);
    return rc;
}

const Algo ALGO_CONVOLVE = {
    .id       = "convolve",
    .input    = IN_ANY,
    .params   = CONVOLVE_PARAMS,
    .n_params = 4,
    .run      = run_convolve,
};
