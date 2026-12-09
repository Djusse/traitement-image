#ifndef M05_CONV_H
#define M05_CONV_H

#include "plane.h"

/* Modes de bordure (§4) — même numérotation que img_get_border pour 0..2. */
enum {
    BORDER_ZERO      = 0,  /* pixels hors image = 0                                */
    BORDER_REPLICATE = 1,  /* on répète le pixel du bord (défaut)                   */
    BORDER_MIRROR    = 2,  /* réflexion sans répéter le bord : f(-x) = f(x)          */
    BORDER_PARTIAL   = 3   /* seule la portion du noyau dans l'image est utilisée,  */
                           /* puis renormalisée (voir conv2d)                       */
};

extern const char *const BORDER_NAMES[4]; /* "zero","replicate","mirror","partial" */

/* Corrélation 2D (convention §4, masque NON retourné) :
 *   R(x,y) = Σ_v Σ_u I(x+u−cx, y+v−cy) · K(u,v),  cx=(kw−1)/2, cy=(kh−1)/2
 * k : kw×kh coefficients ligne par ligne (k[v*kw+u]). kw et kh impairs.
 * Un noyau 1D horizontal s'obtient avec kh=1, vertical avec kw=1.
 *
 * Mode partial : on ne somme que les termes dont le pixel est dans l'image ;
 * si la somme S des coefficients du noyau est non nulle, le résultat est
 * multiplié par S / S_utilisée (la luminance est préservée près des bords).
 * Si S = 0 (noyau dérivateur), aucun ajustement n'est possible : les termes
 * hors image sont simplement ignorés.
 *
 * out doit avoir la même taille que in et être distinct de in. */
void conv2d(const Plane *in, Plane *out, const double *k, int kw, int kh, int border);

/* Somme des coefficients. */
double kernel_sum(const double *k, int n);

#endif
