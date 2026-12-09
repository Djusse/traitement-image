#include "params.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int params_add(Params *ps, const char *arg) {
    const char *eq = strchr(arg, '=');
    if (!eq || eq == arg) {
        snprintf(ps->err, sizeof ps->err, "invalid --param '%s' (expected name=value)", arg);
        return 2;
    }
    size_t nlen = (size_t)(eq - arg);
    if (nlen >= sizeof ps->items[0].name || strlen(eq + 1) >= sizeof ps->items[0].value) {
        snprintf(ps->err, sizeof ps->err, "--param too long");
        return 2;
    }
    if (ps->n >= PARAMS_MAX) {
        snprintf(ps->err, sizeof ps->err, "too many --param (max %d)", PARAMS_MAX);
        return 2;
    }
    Param *p = &ps->items[ps->n];
    memcpy(p->name, arg, nlen);
    p->name[nlen] = '\0';
    for (int i = 0; i < ps->n; i++) {
        if (strcmp(ps->items[i].name, p->name) == 0) {
            snprintf(ps->err, sizeof ps->err, "parameter '%s' given twice", p->name);
            return 2;
        }
    }
    strcpy(p->value, eq + 1);
    p->used = 0;
    ps->n++;
    return 0;
}

static const char *lookup(Params *ps, const char *name) {
    for (int i = 0; i < ps->n; i++) {
        if (strcmp(ps->items[i].name, name) == 0) {
            ps->items[i].used = 1;
            return ps->items[i].value;
        }
    }
    return NULL;
}

int p_int(Params *ps, const char *name, int def, int min, int max, int odd, int *out) {
    const char *v = lookup(ps, name);
    long val = def;
    if (v) {
        char *end;
        errno = 0;
        val = strtol(v, &end, 10);
        if (end == v || *end != '\0' || errno == ERANGE) {
            snprintf(ps->err, sizeof ps->err, "parameter '%s': '%s' is not an integer", name, v);
            return 2;
        }
    }
    if (val < min || val > max) {
        snprintf(ps->err, sizeof ps->err, "parameter '%s' = %ld out of range [%d, %d]",
                 name, val, min, max);
        return 2;
    }
    if (odd && val % 2 == 0) {
        snprintf(ps->err, sizeof ps->err, "parameter '%s' = %ld must be odd", name, val);
        return 2;
    }
    *out = (int)val;
    return 0;
}

int p_float(Params *ps, const char *name, double def, double min, double max, double *out) {
    const char *v = lookup(ps, name);
    double val = def;
    if (v) {
        char *end;
        errno = 0;
        val = strtod(v, &end);
        if (end == v || *end != '\0' || errno == ERANGE || !isfinite(val) || strchr(v, ',')) {
            snprintf(ps->err, sizeof ps->err, "parameter '%s': '%s' is not a number", name, v);
            return 2;
        }
    }
    if (val < min || val > max) {
        snprintf(ps->err, sizeof ps->err, "parameter '%s' = %g out of range [%g, %g]",
                 name, val, min, max);
        return 2;
    }
    *out = val;
    return 0;
}

int p_bool(Params *ps, const char *name, int def, int *out) {
    const char *v = lookup(ps, name);
    if (!v) { *out = def; return 0; }
    if (strcmp(v, "true") == 0)  { *out = 1; return 0; }
    if (strcmp(v, "false") == 0) { *out = 0; return 0; }
    snprintf(ps->err, sizeof ps->err, "parameter '%s': '%s' is not true/false", name, v);
    return 2;
}

int p_enum(Params *ps, const char *name, const char *const *values, int nvalues,
           int def_index, int *out) {
    const char *v = lookup(ps, name);
    if (!v) { *out = def_index; return 0; }
    for (int i = 0; i < nvalues; i++) {
        if (strcmp(v, values[i]) == 0) { *out = i; return 0; }
    }
    snprintf(ps->err, sizeof ps->err, "parameter '%s': invalid value '%s'", name, v);
    return 2;
}

int p_string(Params *ps, const char *name, const char *def, const char **out) {
    const char *v = lookup(ps, name);
    *out = v ? v : def;
    return 0;
}

int p_check_unused(Params *ps) {
    for (int i = 0; i < ps->n; i++) {
        if (!ps->items[i].used) {
            snprintf(ps->err, sizeof ps->err, "unknown parameter '%s'", ps->items[i].name);
            return 2;
        }
    }
    return 0;
}
