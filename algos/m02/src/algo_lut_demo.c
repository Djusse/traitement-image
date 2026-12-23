/* algo_lut_demo.c — Démonstration de LUT (Look Up Table), bonus.
 * Cours, chapitre 2, diapositive 11 : « Utilisation d'une LUT ».
 *
 * Toutes les transformations ponctuelles du lot (invert, gamma, contrastes,
 * égalisation…) se ramènent à une table de 256 entrées :
 *
 *     out(x, y) = LUT[ in(x, y) ]
 *
 * Ici, c'est l'utilisateur qui fournit la table directement, sous forme de
 * 256 entiers 0..255 séparés par des virgules (des espaces autour sont
 * tolérés). La i-ème valeur est le niveau de sortie du niveau d'entrée i.
 * Exemples : la table « 255,254,…,0 » redonne invert ; une table en
 * escalier fait une postérisation ; une table 0…0,255…255 fait un seuillage.
 *
 * Validation stricte (code 2) : exactement 256 valeurs, toutes entières et
 * comprises entre 0 et 255. Rien n'est complété ni tronqué en silence.
 *
 * Couleur : la même table s'applique à chaque canal.
 */
#include "m02.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

int m02_parse_lut(const char *text, unsigned char lut[256], char *msg, size_t msglen) {
    const char *p = text;
    int count = 0;
    for (;;) {
        while (isspace((unsigned char)*p)) p++;
        char *end;
        errno = 0;
        long v = strtol(p, &end, 10);
        if (end == p || errno == ERANGE) {
            snprintf(msg, msglen, "table: value #%d is not an integer", count + 1);
            return RC_ARGS;
        }
        if (v < 0 || v > 255) {
            snprintf(msg, msglen, "table: value #%d (%ld) out of range [0, 255]", count + 1, v);
            return RC_ARGS;
        }
        if (count == 256) {
            snprintf(msg, msglen, "table: more than 256 values");
            return RC_ARGS;
        }
        lut[count++] = (unsigned char)v;
        p = end;
        while (isspace((unsigned char)*p)) p++;
        if (*p == '\0') break;
        if (*p != ',') {
            snprintf(msg, msglen, "table: unexpected character '%c' after value #%d", *p, count);
            return RC_ARGS;
        }
        p++;  /* virgule */
    }
    if (count != 256) {
        snprintf(msg, msglen, "table: expected 256 values, got %d", count);
        return RC_ARGS;
    }
    return RC_OK;
}

Image *m02_lut_apply(const Image *in, const unsigned char lut[256]) {
    Image *out = img_new(in->w, in->h, in->c);
    if (!out) return NULL;
    size_t n = (size_t)in->w * (size_t)in->h * (size_t)in->c;
    for (size_t i = 0; i < n; i++) out->px[i] = lut[in->px[i]];
    return out;
}

/* Valeur par défaut : la table identité 0,1,…,255 (aucun changement).
 * Elle doit être IDENTIQUE au "default" du manifeste. */
#define IDENTITY_TABLE \
    "0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15," \
    "16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31," \
    "32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47," \
    "48,49,50,51,52,53,54,55,56,57,58,59,60,61,62,63," \
    "64,65,66,67,68,69,70,71,72,73,74,75,76,77,78,79," \
    "80,81,82,83,84,85,86,87,88,89,90,91,92,93,94,95," \
    "96,97,98,99,100,101,102,103,104,105,106,107,108,109,110,111," \
    "112,113,114,115,116,117,118,119,120,121,122,123,124,125,126,127," \
    "128,129,130,131,132,133,134,135,136,137,138,139,140,141,142,143," \
    "144,145,146,147,148,149,150,151,152,153,154,155,156,157,158,159," \
    "160,161,162,163,164,165,166,167,168,169,170,171,172,173,174,175," \
    "176,177,178,179,180,181,182,183,184,185,186,187,188,189,190,191," \
    "192,193,194,195,196,197,198,199,200,201,202,203,204,205,206,207," \
    "208,209,210,211,212,213,214,215,216,217,218,219,220,221,222,223," \
    "224,225,226,227,228,229,230,231,232,233,234,235,236,237,238,239," \
    "240,241,242,243,244,245,246,247,248,249,250,251,252,253,254,255"

/* Doit correspondre exactement à "params" dans manifest.json. */
static const ParamSpec LUT_PARAMS[] = {
    { .name = "table", .type = PT_STRING, .def = IDENTITY_TABLE },
};

static int run_lut_demo(const Image *in, const Params *p, Ctx *ctx) {
    char msg[256];
    unsigned char lut[256];
    int rc = m02_parse_lut(params_str(p, "table"), lut, msg, sizeof msg);
    if (rc != RC_OK) return ctx_fail(ctx, rc, "%s", msg);

    Image *out = m02_lut_apply(in, lut);
    if (!out) return ctx_fail(ctx, RC_INTERNAL, "out of memory");
    rc = ctx_write_image(ctx, "result", out);
    img_free(out);
    return rc;
}

const Algo ALGO_LUT_DEMO = {
    .id       = "lut_demo",
    .input    = IN_ANY,
    .params   = LUT_PARAMS,
    .n_params = 1,
    .run      = run_lut_demo,
};
