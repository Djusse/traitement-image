/* Lot M03 — déclarations communes.
 *
 * Chaque algorithme vit dans son fichier src/algo_<id>.c, qui contient :
 *   - une fonction de calcul pure (pixels -> valeur) ;
 *   - ses vérifications internes (appelées par `selftest`) ;
 *   - un descripteur `ALGO_<ID>` référencé dans la table ALGOS de main.c. */
#ifndef M03_H
#define M03_H

#include <stddef.h>

#include "imgio.h"

/* Codes retour du contrat (§3.7) */
enum {
    RC_OK = 0,
    RC_ARG = 2,       /* argument ou paramètre invalide */
    RC_IMAGE = 3,     /* image illisible ou dimensions incohérentes */
    RC_INTERNAL = 5   /* allocation, écriture */
};

typedef enum { P_INT, P_FLOAT, P_BOOL, P_IMAGE, P_IMAGE_LIST } ParamType;

/* Schéma d'un paramètre : doit refléter manifest.json. */
typedef struct {
    const char *name;
    ParamType type;
    double def, min, max;   /* ignorés pour P_IMAGE et P_IMAGE_LIST (obligatoires) */
} ParamSpec;

#define MAX_PARAMS 4

/* Valeur validée ; `text` pour les images, `num` pour le reste. */
typedef struct {
    double num;
    const char *text;
} ParamValue;

/* Contexte d'exécution ; `v[i]` correspond à `params[i]` du descripteur. */
typedef struct {
    const Image *in;
    const char *in_path;
    ParamValue v[MAX_PARAMS];
} Ctx;

typedef struct {
    const char *id;
    int nparams;
    ParamSpec params[MAX_PARAMS];
    /* Calcule l'image résultat dans *out ; retourne un code RC_*. */
    int (*run)(const Ctx *ctx, Image **out);
    /* Vérifications internes ; retourne le nombre d'échecs. */
    int (*selftest)(void);
} Algo;

/* ---- common.c ---- */

/* Mémorise un message d'erreur et retourne `code` (pour `return fail(...)`). */
int fail(int code, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
const char *fail_message(void);

/* Valide `text` selon `spec` (type strict, bornes). */
int param_parse(const ParamSpec *spec, const char *text, ParamValue *out);

/* Lit une image de référence et exige les mêmes dimensions et canaux que `like`. */
int load_same_size(const char *path, const Image *like, Image **out);

/* Opération pixel à pixel, canal par canal. `b` peut être NULL (opération
 * à une seule image) : `f` reçoit alors 0 comme second opérande. */
typedef double (*PixelFn)(double a, double b, const Ctx *ctx);
int map_pixels(const Ctx *ctx, const Image *b, PixelFn f, Image **out);

/* Charge params[0] (image `ref`) puis applique `f`. */
int map_with_ref(const Ctx *ctx, PixelFn f, Image **out);

/* Vérification élémentaire de selftest : 0 si égal, 1 (et trace) sinon. */
int check_pixel(const char *what, PixelFn f, double a, double b,
                const Ctx *ctx, int expected);

#endif
