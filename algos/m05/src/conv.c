/* conv.c — moteur de convolution commun au lot M05 (cours, chapitre 3).
 *
 * Convention du projet (§4) : CORRÉLATION, le masque n'est pas retourné.
 *
 *     R(x,y) = Σ_v Σ_u I(x + u − cx, y + v − cy) · K(u, v)
 *
 * u = colonne du noyau, v = ligne du noyau, (cx, cy) = son centre.
 * Pour un noyau symétrique (moyenneur, gaussien…) c'est identique à la
 * convolution « mathématique » du cours ; pour un noyau non symétrique
 * (Sobel, décalage…) c'est la convention d'OpenCV.
 *
 * Bords (diapositive 12 du chapitre 3 : « que faire avec les bords ? ») :
 *   zero      : pixel hors image = 0 (l'image s'assombrit sur les bords)
 *   replicate : on répète le pixel du bord le plus proche (défaut)
 *   mirror    : réflexion sans répéter le bord, I(−1) = I(1), I(w) = I(w−2)
 *   partial   : « convolution partielle, sur une portion du noyau » : on ne
 *               garde que les coefficients qui tombent dans l'image, et on
 *               remet le résultat à l'échelle de la somme totale du noyau :
 *                   R = (Σ_dans I·K) × (Σ_tout K) / (Σ_dans K)
 *               Un moyenneur fait alors la moyenne des seuls pixels présents.
 *               Si Σ_dans K ou Σ_tout K vaut 0 (noyau dérivateur), pas de
 *               remise à l'échelle : R = Σ_dans I·K.
 */
#include "m05.h"

#include <stdlib.h>
#include <string.h>

Border border_from_name(const char *name) {
    if (strcmp(name, "zero") == 0)    return BORDER_ZERO;
    if (strcmp(name, "mirror") == 0)  return BORDER_MIRROR;
    if (strcmp(name, "partial") == 0) return BORDER_PARTIAL;
    return BORDER_REPLICATE;
}

Plane *plane_new(int w, int h) {
    Plane *p = (Plane *)malloc(sizeof *p);
    if (!p) return NULL;
    p->w = w; p->h = h;
    p->v = (double *)calloc((size_t)w * (size_t)h, sizeof(double));
    if (!p->v) { free(p); return NULL; }
    return p;
}

void plane_free(Plane *p) {
    if (p) { free(p->v); free(p); }
}

Plane *plane_from_image(const Image *im, int ch) {
    Plane *p = plane_new(im->w, im->h);
    if (!p) return NULL;
    size_t n = (size_t)im->w * (size_t)im->h;
    for (size_t i = 0; i < n; i++) p->v[i] = (double)im->px[i * im->c + ch];
    return p;
}

void plane_to_image(const Plane *p, Image *im, int ch) {
    for (int y = 0; y < p->h; y++)
        for (int x = 0; x < p->w; x++)
            img_set(im, x, y, ch, p->v[(size_t)y * p->w + x]);   /* arrondi + clamp */
}

/* Coordonnée « source » pour la position i (éventuellement hors [0, n)).
 * Renvoie −1 si le pixel est hors image et ne doit pas être lu (zero, partial). */
static int map_index(int i, int n, Border b) {
    if (i >= 0 && i < n) return i;
    switch (b) {
    case BORDER_ZERO:
    case BORDER_PARTIAL:
        return -1;
    case BORDER_REPLICATE:
        return i < 0 ? 0 : n - 1;
    case BORDER_MIRROR:
        if (n == 1) return 0;
        /* Même réflexion que img_get_border de imgio, répétée si le noyau
         * est plus grand que l'image. */
        for (int iter = 0; (i < 0 || i >= n) && iter < 100; iter++) {
            if (i < 0)  i = -i;
            if (i >= n) i = 2 * (n - 1) - i;
        }
        return i < 0 ? 0 : (i >= n ? n - 1 : i);
    }
    return -1;
}

Plane *conv2d(const Plane *in, const double *k, int kw, int kh, Border border) {
    const int w = in->w, h = in->h, cx = (kw - 1) / 2, cy = (kh - 1) / 2;
    Plane *out = plane_new(w, h);
    if (!out) return NULL;

    /* Tables d'indices précalculées : xs[x][u] = colonne source pour la
     * sortie x et la colonne u du noyau (idem en y). Évite de refaire le
     * calcul du bord pour chaque pixel et chaque coefficient. */
    int *xs = (int *)malloc((size_t)w * kw * sizeof(int));
    int *ys = (int *)malloc((size_t)h * kh * sizeof(int));
    if (!xs || !ys) { free(xs); free(ys); plane_free(out); return NULL; }
    for (int x = 0; x < w; x++)
        for (int u = 0; u < kw; u++) xs[x * kw + u] = map_index(x + u - cx, w, border);
    for (int y = 0; y < h; y++)
        for (int v = 0; v < kh; v++) ys[y * kh + v] = map_index(y + v - cy, h, border);

    double ksum = 0.0;
    for (int i = 0; i < kw * kh; i++) ksum += k[i];

    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            double acc = 0.0, wsum = 0.0;
            for (int v = 0; v < kh; v++) {
                int sy = ys[y * kh + v];
                if (sy < 0) continue;
                const double *row = in->v + (size_t)sy * w;
                const double *krow = k + (size_t)v * kw;
                for (int u = 0; u < kw; u++) {
                    int sx = xs[x * kw + u];
                    if (sx < 0) continue;
                    acc  += row[sx] * krow[u];
                    wsum += krow[u];
                }
            }
            if (border == BORDER_PARTIAL && wsum != 0.0 && ksum != 0.0)
                acc = acc * ksum / wsum;
            out->v[(size_t)y * w + x] = acc;
        }
    }
    free(xs);
    free(ys);
    return out;
}

Image *conv_image(const Image *in, const double *k, int kw, int kh, Border border) {
    Image *out = img_new(in->w, in->h, in->c);
    if (!out) return NULL;
    for (int ch = 0; ch < in->c; ch++) {
        Plane *p = plane_from_image(in, ch);
        Plane *r = p ? conv2d(p, k, kw, kh, border) : NULL;
        plane_free(p);
        if (!r) { img_free(out); return NULL; }
        plane_to_image(r, out, ch);
        plane_free(r);
    }
    return out;
}
