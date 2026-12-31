/* Lot M03 — erreurs, paramètres et parcours de pixels. */
#include "m03.h"

#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char last_error[1024] = "";

int fail(int code, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(last_error, sizeof last_error, fmt, ap);
    va_end(ap);
    return code;
}

const char *fail_message(void) { return last_error; }

static int check_bounds(const ParamSpec *spec, double v, const char *text) {
    /* Forme négative : rejette aussi NaN. */
    if (!(v >= spec->min && v <= spec->max))
        return fail(RC_ARG, "paramètre %s=%s hors bornes [%g, %g]",
                    spec->name, text, spec->min, spec->max);
    return RC_OK;
}

int param_parse(const ParamSpec *spec, const char *text, ParamValue *out) {
    char *end = NULL;
    out->num = 0.0;
    out->text = text;

    switch (spec->type) {
    case P_INT: {
        /* strtol tolère des blancs en tête : on les refuse. */
        if (text[0] == '\0' || strspn(text, "+-0123456789") != strlen(text))
            return fail(RC_ARG, "paramètre %s=%s : entier attendu", spec->name, text);
        errno = 0;
        long v = strtol(text, &end, 10);
        if (*end != '\0' || end == text)
            return fail(RC_ARG, "paramètre %s=%s : entier attendu", spec->name, text);
        if (errno == ERANGE || v < INT_MIN || v > INT_MAX)
            return fail(RC_ARG, "paramètre %s=%s hors bornes [%g, %g]",
                        spec->name, text, spec->min, spec->max);
        out->num = (double)v;
        return check_bounds(spec, out->num, text);
    }
    case P_FLOAT:
        /* Décimal avec point : exclut nan, inf, hexadécimal et la virgule. */
        if (text[0] == '\0' || strspn(text, "+-.0123456789eE") != strlen(text))
            return fail(RC_ARG, "paramètre %s=%s : décimal attendu (ex. 0.5)", spec->name, text);
        out->num = strtod(text, &end);
        if (*end != '\0' || end == text)
            return fail(RC_ARG, "paramètre %s=%s : décimal attendu (ex. 0.5)", spec->name, text);
        return check_bounds(spec, out->num, text);
    case P_BOOL:
        if (strcmp(text, "true") == 0) { out->num = 1.0; return RC_OK; }
        if (strcmp(text, "false") == 0) { out->num = 0.0; return RC_OK; }
        return fail(RC_ARG, "paramètre %s=%s : true ou false attendu", spec->name, text);
    case P_IMAGE:
    case P_IMAGE_LIST:
        if (text[0] == '\0')
            return fail(RC_ARG, "paramètre %s vide : chemin d'image attendu", spec->name);
        return RC_OK;
    }
    return fail(RC_INTERNAL, "type de paramètre inconnu pour %s", spec->name);
}

int load_same_size(const char *path, const Image *like, Image **out) {
    Image *im = img_read(path);
    if (!im) return fail(RC_IMAGE, "image de référence illisible : %s", path);
    if (im->w != like->w || im->h != like->h) {
        int rc = fail(RC_IMAGE, "dimensions incohérentes : entrée %dx%d, référence %dx%d (%s)",
                      like->w, like->h, im->w, im->h, path);
        img_free(im);
        return rc;
    }
    if (im->c != like->c) {
        int rc = fail(RC_IMAGE, "canaux incohérents : entrée %s, référence %s (%s)",
                      like->c == 1 ? "grise" : "couleur",
                      im->c == 1 ? "grise" : "couleur", path);
        img_free(im);
        return rc;
    }
    *out = im;
    return RC_OK;
}

int map_pixels(const Ctx *ctx, const Image *b, PixelFn f, Image **out) {
    const Image *a = ctx->in;
    Image *res = img_new(a->w, a->h, a->c);
    if (!res) return fail(RC_INTERNAL, "allocation impossible");
    for (int y = 0; y < a->h; y++)
        for (int x = 0; x < a->w; x++)
            for (int ch = 0; ch < a->c; ch++)
                /* img_set arrondit au plus proche puis sature sur 0..255 */
                img_set(res, x, y, ch,
                        f(img_get(a, x, y, ch), b ? img_get(b, x, y, ch) : 0.0, ctx));
    *out = res;
    return RC_OK;
}

int map_with_ref(const Ctx *ctx, PixelFn f, Image **out) {
    Image *ref = NULL;
    int rc = load_same_size(ctx->v[0].text, ctx->in, &ref);
    if (rc != RC_OK) return rc;
    rc = map_pixels(ctx, ref, f, out);
    img_free(ref);
    return rc;
}

int check_pixel(const char *what, PixelFn f, double a, double b,
                const Ctx *ctx, int expected) {
    /* Passe par img_set pour vérifier aussi l'arrondi et la saturation. */
    Image *px = img_new(1, 1, 1);
    if (!px) return 1;
    img_set(px, 0, 0, 0, f(a, b, ctx));
    int got = px->px[0];
    img_free(px);
    if (got == expected) return 0;
    fprintf(stderr, "  FAIL %s(%g, %g) = %d, attendu %d\n", what, a, b, got, expected);
    return 1;
}
