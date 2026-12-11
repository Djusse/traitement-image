#ifndef M10_UTIL_H
#define M10_UTIL_H

#include <stdint.h>
#include <stdio.h>
#include <stddef.h>
#include "imgio.h"

/* ---------- Paramètres : --param nom=valeur ---------- */
#define MAX_PARAMS 64
typedef struct { char name[64]; char value[1024]; } Param;
typedef struct { Param items[MAX_PARAMS]; int n; } ParamList;

/* Contexte d'exécution : dossier de sortie + liste des fichiers produits. */
typedef struct {
    const char *out_dir;
    char outputs[8][64];
    int n_outputs;
} Ctx;

/* ---------- Erreurs ----------
 * fail() écrit le message sur stderr, le mémorise (pour la ligne JSON de
 * stdout) et retourne le code pour pouvoir écrire : return fail(2, "..."). */
int fail(int code, const char *fmt, ...);
const char *last_error(void);

/* ---------- Lecture stricte des paramètres ----------
 * Valeur absente -> défaut. Valeur invalide ou hors bornes -> code 2. */
const char *param_find(const ParamList *ps, const char *name);
int param_int(const ParamList *ps, const char *name, int def, int lo, int hi, int *out);
int param_float(const ParamList *ps, const char *name, double def, double lo, double hi, double *out);
/* values : tableau terminé par NULL ; *out = indice de la valeur choisie. */
int param_enum(const ParamList *ps, const char *name, const char *const *values, int def, int *out);
/* known : tableau terminé par NULL ; avertit (stderr) pour un nom inconnu. */
void params_warn_unknown(const ParamList *ps, const char *const *known);

/* ---------- RNG imposé (xorshift32) ---------- */
typedef struct { uint32_t s; } Rng;
void     rng_init(Rng *r, uint32_t seed);      /* seed 0 -> 1234 */
uint32_t rng_next(Rng *r);
double   rng_double(Rng *r);                   /* [0,1) */

/* ---------- Images ---------- */
Image *to_gray(const Image *im);               /* BT.601 ; copie si déjà gris */
void   histogram256(const Image *gray, long long h[256]);
Image *binarize(const Image *gray, int t);     /* >= t -> 255, sinon 0 */

/* ---------- Sorties ---------- */
int   ctx_write_image(Ctx *c, const char *name, const Image *im);
FILE *ctx_open_json(Ctx *c, const char *name); /* NULL + message si échec */
int   ctx_close_json(FILE *f);                 /* 0 ou 5 */

#endif
