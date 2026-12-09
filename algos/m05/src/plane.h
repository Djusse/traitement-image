#ifndef M05_PLANE_H
#define M05_PLANE_H

#include "imgio.h"

/* Plan de calcul en double (convention §4 : calcul interne en double,
 * conversion en 8 bits uniquement à l'écriture).
 * index = y * w + x, origine en haut à gauche. */
typedef struct {
    int w, h;
    double *d;
} Plane;

Plane *plane_new(int w, int h);
void   plane_free(Plane *p);
Plane *plane_clone(const Plane *p);

/* Image 8 bits -> plan double. Une image RVB est convertie en gris
 * avec la formule BT.601 (0.299 R + 0.587 G + 0.114 B), sans arrondi. */
Plane *plane_from_image(const Image *im);

/* Plan double -> image grise 8 bits (clamp 0..255 + arrondi (int)(v+0.5)). */
Image *plane_to_image(const Plane *p);

#endif
