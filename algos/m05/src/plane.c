#include "plane.h"

#include <stdlib.h>
#include <string.h>

Plane *plane_new(int w, int h) {
    if (w <= 0 || h <= 0) return NULL;
    Plane *p = (Plane *)malloc(sizeof(Plane));
    if (!p) return NULL;
    p->w = w;
    p->h = h;
    p->d = (double *)calloc((size_t)w * (size_t)h, sizeof(double));
    if (!p->d) { free(p); return NULL; }
    return p;
}

void plane_free(Plane *p) {
    if (p) { free(p->d); free(p); }
}

Plane *plane_clone(const Plane *p) {
    Plane *q = plane_new(p->w, p->h);
    if (!q) return NULL;
    memcpy(q->d, p->d, (size_t)p->w * (size_t)p->h * sizeof(double));
    return q;
}

Plane *plane_from_image(const Image *im) {
    Plane *p = plane_new(im->w, im->h);
    if (!p) return NULL;
    size_t n = (size_t)im->w * (size_t)im->h;
    for (size_t i = 0; i < n; i++) {
        if (im->c == 1) {
            p->d[i] = (double)im->px[i];
        } else {
            const unsigned char *rgb = im->px + i * 3;
            p->d[i] = 0.299 * rgb[0] + 0.587 * rgb[1] + 0.114 * rgb[2];
        }
    }
    return p;
}

Image *plane_to_image(const Plane *p) {
    Image *im = img_new(p->w, p->h, 1);
    if (!im) return NULL;
    for (int y = 0; y < p->h; y++)
        for (int x = 0; x < p->w; x++)
            img_set(im, x, y, 0, p->d[(size_t)y * p->w + x]);
    return im;
}
