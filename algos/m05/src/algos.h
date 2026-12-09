#ifndef M05_ALGOS_H
#define M05_ALGOS_H

#include "params.h"
#include "plane.h"

/* Signature commune des algorithmes du lot.
 * - Lit et valide ses paramètres (retourne 2 si invalide, message dans ps->err).
 * - Si in == NULL : validation seule, sans calcul (permet de rejeter un
 *   paramètre invalide avant même de lire l'image).
 * - Sinon alloue *out (même taille que in) et retourne 0, ou 5 si erreur mémoire. */
typedef int (*AlgoFn)(Params *ps, const Plane *in, Plane **out);

/* Variante couleur : image RVB -> image RVB (in == NULL : validation seule). */
typedef int (*RgbFn)(Params *ps, const Image *in, Image **out);

/* Auto-test d'un algorithme : retourne le nombre d'échecs. */
typedef int (*SelftestFn)(void);

/* Outil commun des auto-tests (défini dans main.c) : affiche sur stderr,
 * retourne 0 si cond est vraie, 1 sinon. */
int st_check(int cond, const char *what);

/* Algorithmes du lot (un fichier src/algo_<id>.c chacun) */
int algo_convolve(Params *ps, const Plane *in, Plane **out);
int selftest_convolve(void);
int algo_mean(Params *ps, const Plane *in, Plane **out);
int selftest_mean(void);
int algo_gaussian(Params *ps, const Plane *in, Plane **out);
int selftest_gaussian(void);
int algo_gaussian_separable(Params *ps, const Plane *in, Plane **out);
int selftest_gaussian_separable(void);
int algo_sharpen(Params *ps, const Plane *in, Plane **out);
int selftest_sharpen(void);
int algo_emboss(Params *ps, const Plane *in, Plane **out);
int selftest_emboss(void);
int algo_filter_rgb(Params *ps, const Image *in, Image **out);
int selftest_filter_rgb(void);

#endif
