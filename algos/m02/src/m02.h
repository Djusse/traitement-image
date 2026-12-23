/* m02.h — types et fonctions communs à tous les algorithmes du lot M02.
 *
 * Chaque algorithme vit dans son propre fichier src/algo_<id>.c et expose :
 *   - une fonction de calcul « pure » (image en entrée -> image en sortie),
 *     utilisable par le selftest sans rien écrire sur le disque ;
 *   - un descripteur `const Algo ALGO_<ID>` enregistré dans main.c.
 */
#ifndef M02_H
#define M02_H

#include <stddef.h>
#include <stdio.h>
#include "imgio.h"

/* Codes retour imposés par le contrat (§3.7 du cahier des charges). */
enum {
    RC_OK       = 0,
    RC_ARGS     = 2,  /* argument / paramètre invalide, algo inconnu */
    RC_INPUT    = 3,  /* image d'entrée illisible ou incohérente */
    RC_IMPOSS   = 4,  /* opération impossible (ex. RGB refusé) */
    RC_INTERNAL = 5   /* allocation, écriture disque */
};

/* ------------------------------------------------------------------ */
/* Paramètres                                                          */
/* ------------------------------------------------------------------ */

typedef enum { PT_INT, PT_FLOAT, PT_BOOL, PT_ENUM, PT_IMAGE, PT_STRING } ParamType;

/* Description d'un paramètre, en miroir de "params" dans manifest.json. */
typedef struct {
    const char *name;
    ParamType   type;
    const char *def;      /* valeur par défaut (texte) ; NULL = obligatoire */
    int         bounded;  /* 1 si min/max s'appliquent (int, float) */
    double      min, max;
    const char *choices;  /* enum : valeurs permises séparées par des virgules */
} ParamSpec;

#define MAX_PARAMS 16

/* Paramètre tel qu'il arrive sur la ligne de commande (--param nom=valeur). */
typedef struct {
    char        name[64];
    const char *value;    /* pointe dans argv, pas de copie */
} RawParam;

/* Paramètre validé : `num` est rempli pour int/float/bool (bool : 0 ou 1). */
typedef struct {
    const ParamSpec *spec;
    const char      *str;
    double           num;
} ParamValue;

typedef struct {
    int        n;
    ParamValue v[MAX_PARAMS];
} Params;

/* Valide les paramètres bruts contre leur spécification, applique les
 * valeurs par défaut. Retourne RC_OK, ou RC_ARGS avec un message dans msg. */
int params_resolve(const ParamSpec *specs, int nspecs,
                   const RawParam *raw, int nraw,
                   Params *out, char *msg, size_t msglen);

double      params_num(const Params *p, const char *name);
const char *params_str(const Params *p, const char *name);

/* ------------------------------------------------------------------ */
/* Contexte d'exécution : dossier de sortie, fichiers produits, erreur  */
/* ------------------------------------------------------------------ */

#define MAX_OUTPUTS 8

typedef struct {
    const char *out_dir;
    int         n_outputs;
    char        outputs[MAX_OUTPUTS][64];
    char        message[256];
} Ctx;

/* Enregistre un message d'erreur et renvoie `code` (pratique : return ctx_fail(...)). */
int ctx_fail(Ctx *ctx, int code, const char *fmt, ...);

/* Écrit `im` dans out_dir/<basename>.pgm (gris) ou .ppm (couleur), selon
 * le nombre de canaux, et l'ajoute à la liste des sorties. */
int ctx_write_image(Ctx *ctx, const char *basename, const Image *im);

/* Ouvre out_dir/<filename> en écriture (ex. un .json) et l'ajoute à la liste
 * des sorties. NULL en cas d'échec (message déjà rempli : renvoyer
 * RC_INTERNAL). Toujours refermer avec ctx_close_output, qui vérifie que
 * l'écriture a réussi (renvoie RC_OK ou RC_INTERNAL). */
FILE *ctx_open_output(Ctx *ctx, const char *filename);
int   ctx_close_output(Ctx *ctx, FILE *f);

/* ------------------------------------------------------------------ */
/* Descripteur d'algorithme                                            */
/* ------------------------------------------------------------------ */

typedef enum { IN_ANY, IN_GRAY, IN_RGB } InputKind;

typedef struct {
    const char      *id;      /* identique à "id" dans manifest.json */
    InputKind        input;   /* identique à "input" dans manifest.json */
    const ParamSpec *params;
    int              n_params;
    int (*run)(const Image *in, const Params *p, Ctx *ctx);
} Algo;

/* ------------------------------------------------------------------ */
/* Algorithmes du lot (un fichier algo_<id>.c chacun)                  */
/* ------------------------------------------------------------------ */

/* algo_invert.c */
Image *m02_invert(const Image *in);
extern const Algo ALGO_INVERT;

/* algo_gamma.c */
Image *m02_gamma(const Image *in, double gamma);
extern const Algo ALGO_GAMMA;

/* algo_contrast_linear.c */
Image *m02_contrast_linear(const Image *in);
extern const Algo ALGO_CONTRAST_LINEAR;

/* algo_contrast_saturate.c — suppose smin < smax */
Image *m02_contrast_saturate(const Image *in, int smin, int smax);
extern const Algo ALGO_CONTRAST_SATURATE;

/* algo_contrast_piecewise.c — suppose p1x < p2x */
Image *m02_contrast_piecewise(const Image *in, int p1x, int p1y, int p2x, int p2y);
extern const Algo ALGO_CONTRAST_PIECEWISE;

/* algo_equalize_global.c — gris uniquement (NULL si in->c != 1) */
Image *m02_equalize_global(const Image *in);
extern const Algo ALGO_EQUALIZE_GLOBAL;

/* algo_equalize_local.c — gris, fenêtre impaire (NULL sinon) */
Image *m02_equalize_local(const Image *in, int win);
extern const Algo ALGO_EQUALIZE_LOCAL;

/* algo_hist_match.c — même nombre de canaux requis (NULL sinon) */
Image *m02_hist_match(const Image *in, const Image *ref);
extern const Algo ALGO_HIST_MATCH;

/* algo_lut_demo.c (bonus) — m02_parse_lut renvoie RC_OK ou RC_ARGS + msg */
int    m02_parse_lut(const char *text, unsigned char lut[256], char *msg, size_t msglen);
Image *m02_lut_apply(const Image *in, const unsigned char lut[256]);
extern const Algo ALGO_LUT_DEMO;

/* algo_stretch_auto.c (bonus) — percentiles en %, suppose low < high */
Image *m02_stretch_auto(const Image *in, double low, double high);
extern const Algo ALGO_STRETCH_AUTO;

#endif
