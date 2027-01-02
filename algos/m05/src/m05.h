/* m05.h — types et fonctions communs à tous les algorithmes du lot M05
 * (convolution et filtres linéaires).
 *
 * Chaque algorithme vit dans son propre fichier src/algo_<id>.c et expose :
 *   - une fonction de calcul « pure » (image en entrée -> image en sortie),
 *     utilisable par le selftest sans rien écrire sur le disque ;
 *   - un descripteur `const Algo ALGO_<ID>` enregistré dans main.c.
 *
 * Le calcul de la convolution elle-même est dans conv.c (moteur commun).
 */
#ifndef M05_H
#define M05_H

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
/* Paramètres (common.c)                                               */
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
 * RC_INTERNAL). Toujours refermer avec ctx_close_output. */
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
/* Moteur de convolution (conv.c)                                      */
/* ------------------------------------------------------------------ */

/* Gestion des bords (§4) : valeur utilisée quand le noyau déborde. */
typedef enum {
    BORDER_ZERO,       /* pixel hors image = 0 */
    BORDER_REPLICATE,  /* on répète le pixel du bord (défaut du projet) */
    BORDER_MIRROR,     /* réflexion sans répéter le bord : I(−1) = I(1) */
    BORDER_PARTIAL     /* on n'utilise que la partie du noyau dans l'image */
} Border;

/* Liste des valeurs pour une ParamSpec PT_ENUM, et conversion texte -> Border. */
#define BORDER_CHOICES "zero,replicate,mirror,partial"
Border border_from_name(const char *name);

/* Plan de calcul en double (un canal), §4 : calcul interne en double,
 * conversion 8 bits uniquement à l'écriture. */
typedef struct {
    int     w, h;
    double *v;      /* v[y * w + x] */
} Plane;

Plane *plane_new(int w, int h);
void   plane_free(Plane *p);
Plane *plane_from_image(const Image *im, int ch);
/* Écrit le plan dans le canal `ch` de `im` (arrondi (int)(v+0.5) + clamp). */
void   plane_to_image(const Plane *p, Image *im, int ch);

/* Corrélation (convention §4, masque NON retourné) :
 *     out(x,y) = Σ_v Σ_u in(x + u − cx, y + v − cy) · k[v·kw + u]
 * avec cx = (kw−1)/2, cy = (kh−1)/2. kw et kh doivent être impairs ; le
 * noyau peut être rectangulaire (1×k ou k×1 pour la séparabilité).
 * Retourne un nouveau plan, NULL si mémoire insuffisante. */
Plane *conv2d(const Plane *in, const double *k, int kw, int kh, Border border);

/* Applique conv2d à chaque canal de `in` et produit l'image 8 bits. */
Image *conv_image(const Image *in, const double *k, int kw, int kh, Border border);

/* ------------------------------------------------------------------ */
/* Algorithmes du lot (un fichier algo_<id>.c chacun)                  */
/* ------------------------------------------------------------------ */

/* algo_convolve.c — m05_parse_kernel : exactement n valeurs décimales
 * séparées par des virgules ; renvoie RC_OK ou RC_ARGS + msg. */
int    m05_parse_kernel(const char *text, double *k, int n, char *msg, size_t msglen);
/* Normalisation §4 : divise par la somme si elle est non nulle. */
void   m05_normalize_kernel(double *k, int n);
extern const Algo ALGO_CONVOLVE;

/* algo_mean.c */
void mean_kernel(double *k, int ksize);   /* k[ksize²] = 1/ksize² */
extern const Algo ALGO_MEAN;

/* algo_gaussian.c */
void gaussian_kernel_2d(double *k, int ksize, double sigma);   /* normalisé, somme 1 */
extern const Algo ALGO_GAUSSIAN;

/* algo_gaussian_separable.c */
void   gaussian_kernel_1d(double *g, int ksize, double sigma);   /* normalisé, somme 1 */
Plane *gaussian_separable_plane(const Plane *in, int ksize, double sigma);  /* sans arrondi */
Image *gaussian_separable_image(const Image *in, int ksize, double sigma);
extern const Algo ALGO_GAUSSIAN_SEPARABLE;

/* algo_sharpen.c */
Image *sharpen_image(const Image *in, double amount, int ksize, double sigma);
extern const Algo ALGO_SHARPEN;

/* algo_emboss.c (bonus) */
extern const double EMBOSS_KERNEL[9];
Image *emboss_image(const Image *in);   /* (Σ I·K) + 128 */
extern const Algo ALGO_EMBOSS;

#endif
