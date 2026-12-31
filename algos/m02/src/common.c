/* common.c — validation des paramètres et écriture des sorties.
 * Code partagé par tous les algorithmes du lot M02. */
#include "m02.h"

#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Paramètres                                                          */
/* ------------------------------------------------------------------ */

/* Vrai si `value` figure dans la liste "a,b,c". */
static int enum_contains(const char *choices, const char *value) {
    size_t len = strlen(value);
    const char *p = choices;
    while (*p) {
        const char *comma = strchr(p, ',');
        size_t n = comma ? (size_t)(comma - p) : strlen(p);
        if (n == len && strncmp(p, value, n) == 0) return 1;
        if (!comma) break;
        p = comma + 1;
    }
    return 0;
}

/* Convertit et contrôle une valeur selon son type. 0 si valide. */
static int parse_value(const ParamSpec *s, const char *str, double *num,
                       char *msg, size_t msglen) {
    char *end;
    switch (s->type) {
    case PT_INT: {
        errno = 0;
        long v = strtol(str, &end, 10);
        if (end == str || *end != '\0' || errno == ERANGE) {
            snprintf(msg, msglen, "parameter '%s': '%s' is not an integer", s->name, str);
            return -1;
        }
        *num = (double)v;
        break;
    }
    case PT_FLOAT: {
        errno = 0;
        double v = strtod(str, &end);
        if (end == str || *end != '\0' || errno == ERANGE || !isfinite(v)
            || strchr(str, ',') != NULL) {
            snprintf(msg, msglen, "parameter '%s': '%s' is not a number (use a dot)", s->name, str);
            return -1;
        }
        *num = v;
        break;
    }
    case PT_BOOL:
        if (strcmp(str, "true") == 0)       *num = 1.0;
        else if (strcmp(str, "false") == 0) *num = 0.0;
        else {
            snprintf(msg, msglen, "parameter '%s': '%s' must be true or false", s->name, str);
            return -1;
        }
        break;
    case PT_ENUM:
        if (!enum_contains(s->choices, str)) {
            snprintf(msg, msglen, "parameter '%s': '%s' not in {%s}", s->name, str, s->choices);
            return -1;
        }
        *num = 0.0;
        break;
    case PT_IMAGE:
        if (str[0] == '\0') {
            snprintf(msg, msglen, "parameter '%s': empty image path", s->name);
            return -1;
        }
        *num = 0.0;
        break;
    case PT_STRING:
        *num = 0.0;
        break;
    }
    if (s->bounded && (s->type == PT_INT || s->type == PT_FLOAT)
        && (*num < s->min || *num > s->max)) {
        snprintf(msg, msglen, "parameter '%s': %s out of range [%g, %g]",
                 s->name, str, s->min, s->max);
        return -1;
    }
    return 0;
}

int params_resolve(const ParamSpec *specs, int nspecs,
                   const RawParam *raw, int nraw,
                   Params *out, char *msg, size_t msglen) {
    /* 1. Aucun paramètre inconnu : une faute de frappe doit se voir. */
    for (int i = 0; i < nraw; i++) {
        int known = 0;
        for (int k = 0; k < nspecs; k++)
            if (strcmp(raw[i].name, specs[k].name) == 0) { known = 1; break; }
        if (!known) {
            snprintf(msg, msglen, "unknown parameter '%s'", raw[i].name);
            return RC_ARGS;
        }
    }
    /* 2. Chaque paramètre déclaré : valeur fournie (la dernière gagne),
     *    sinon valeur par défaut, sinon erreur. */
    out->n = 0;
    for (int k = 0; k < nspecs && k < MAX_PARAMS; k++) {
        const ParamSpec *s = &specs[k];
        const char *str = s->def;
        for (int i = 0; i < nraw; i++)
            if (strcmp(raw[i].name, s->name) == 0) str = raw[i].value;
        if (!str) {
            snprintf(msg, msglen, "missing required parameter '%s'", s->name);
            return RC_ARGS;
        }
        double num = 0.0;
        if (parse_value(s, str, &num, msg, msglen) != 0) return RC_ARGS;
        out->v[out->n].spec = s;
        out->v[out->n].str  = str;
        out->v[out->n].num  = num;
        out->n++;
    }
    return RC_OK;
}

static const ParamValue *params_find(const Params *p, const char *name) {
    for (int i = 0; i < p->n; i++)
        if (strcmp(p->v[i].spec->name, name) == 0) return &p->v[i];
    /* Erreur de programmation : le nom n'est pas dans la ParamSpec. */
    fprintf(stderr, "internal error: parameter '%s' not declared\n", name);
    abort();
}

double params_num(const Params *p, const char *name)      { return params_find(p, name)->num; }
const char *params_str(const Params *p, const char *name) { return params_find(p, name)->str; }

/* ------------------------------------------------------------------ */
/* Contexte                                                            */
/* ------------------------------------------------------------------ */

int ctx_fail(Ctx *ctx, int code, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(ctx->message, sizeof ctx->message, fmt, ap);
    va_end(ap);
    return code;
}

int ctx_write_image(Ctx *ctx, const char *basename, const Image *im) {
    if (ctx->n_outputs >= MAX_OUTPUTS)
        return ctx_fail(ctx, RC_INTERNAL, "too many outputs");
    char *name = ctx->outputs[ctx->n_outputs];
    snprintf(name, sizeof ctx->outputs[0], "%s.%s", basename, im->c == 1 ? "pgm" : "ppm");

    char path[4096];
    int n = snprintf(path, sizeof path, "%s/%s", ctx->out_dir, name);
    if (n < 0 || (size_t)n >= sizeof path)
        return ctx_fail(ctx, RC_INTERNAL, "output path too long");
    if (!img_write(path, im))
        return ctx_fail(ctx, RC_INTERNAL, "cannot write %s", path);
    ctx->n_outputs++;
    return RC_OK;
}

FILE *ctx_open_output(Ctx *ctx, const char *filename) {
    if (ctx->n_outputs >= MAX_OUTPUTS) {
        ctx_fail(ctx, RC_INTERNAL, "too many outputs");
        return NULL;
    }
    char path[4096];
    int n = snprintf(path, sizeof path, "%s/%s", ctx->out_dir, filename);
    if (n < 0 || (size_t)n >= sizeof path) {
        ctx_fail(ctx, RC_INTERNAL, "output path too long");
        return NULL;
    }
    FILE *f = fopen(path, "wb");
    if (!f) {
        ctx_fail(ctx, RC_INTERNAL, "cannot write %s", path);
        return NULL;
    }
    snprintf(ctx->outputs[ctx->n_outputs], sizeof ctx->outputs[0], "%s", filename);
    ctx->n_outputs++;
    return f;
}

int ctx_close_output(Ctx *ctx, FILE *f) {
    int bad = ferror(f);
    if (fclose(f) != 0) bad = 1;
    return bad ? ctx_fail(ctx, RC_INTERNAL, "error while writing an output file") : RC_OK;
}
