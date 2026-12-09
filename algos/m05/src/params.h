#ifndef M05_PARAMS_H
#define M05_PARAMS_H

/* Gestion des --param nom=valeur (contrat §3.4).
 * Toute valeur invalide ou hors bornes est rejetée (code 2) : on ne
 * corrige jamais silencieusement. Les paramètres absents prennent la
 * valeur par défaut du manifeste. */

#define PARAMS_MAX 32

typedef struct {
    char name[64];
    char value[4096];
    int  used;
} Param;

typedef struct {
    Param items[PARAMS_MAX];
    int   n;
    char  err[512];   /* message d'erreur du dernier échec */
} Params;

/* Ajoute "nom=valeur". Retourne 0, ou 2 (syntaxe invalide, doublon, trop de paramètres). */
int params_add(Params *ps, const char *arg);

/* Lecteurs typés : retournent 0 si OK, 2 si erreur (message dans ps->err). */
int p_int(Params *ps, const char *name, int def, int min, int max, int odd, int *out);
int p_float(Params *ps, const char *name, double def, double min, double max, double *out);
int p_bool(Params *ps, const char *name, int def, int *out);
int p_enum(Params *ps, const char *name, const char *const *values, int nvalues,
           int def_index, int *out);
int p_string(Params *ps, const char *name, const char *def, const char **out);

/* Rejette (code 2) tout paramètre fourni mais non lu par l'algorithme. */
int p_check_unused(Params *ps);

#endif
