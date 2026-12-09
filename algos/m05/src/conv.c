#include "conv.h"

#include <math.h>
#include <stddef.h>

const char *const BORDER_NAMES[4] = { "zero", "replicate", "mirror", "partial" };

double kernel_sum(const double *k, int n) {
    double s = 0.0;
    for (int i = 0; i < n; i++) s += k[i];
    return s;
}

/* Ramène un indice dans [0, n) selon le mode (replicate ou mirror).
 * Le mirror suit le code de référence imgio : -1 -> 1, n -> n-2. */
static int fold(int i, int n, int border) {
    if (i >= 0 && i < n) return i;
    if (border == BORDER_MIRROR && n > 1) {
        while (i < 0 || i >= n) {
            if (i < 0) i = -i;
            if (i >= n) i = 2 * (n - 1) - i;
        }
        return i;
    }
    return i < 0 ? 0 : n - 1;   /* replicate (et mirror dégénéré n == 1) */
}

void conv2d(const Plane *in, Plane *out, const double *k, int kw, int kh, int border) {
    const int w = in->w, h = in->h;
    const int cx = (kw - 1) / 2, cy = (kh - 1) / 2;
    const double ksum = kernel_sum(k, kw * kh);
    const int can_renorm = fabs(ksum) > 1e-12;

    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            double acc = 0.0;
            const int inside = x - cx >= 0 && x + cx < w && y - cy >= 0 && y + cy < h;

            if (inside) {
                /* chemin rapide : le noyau est entièrement dans l'image */
                for (int v = 0; v < kh; v++) {
                    const double *row = in->d + (size_t)(y + v - cy) * w + (x - cx);
                    const double *kr = k + v * kw;
                    for (int u = 0; u < kw; u++) acc += row[u] * kr[u];
                }
            } else if (border == BORDER_PARTIAL) {
                double used = 0.0;
                for (int v = 0; v < kh; v++) {
                    int yy = y + v - cy;
                    if (yy < 0 || yy >= h) continue;
                    for (int u = 0; u < kw; u++) {
                        int xx = x + u - cx;
                        if (xx < 0 || xx >= w) continue;
                        acc += in->d[(size_t)yy * w + xx] * k[v * kw + u];
                        used += k[v * kw + u];
                    }
                }
                if (can_renorm && fabs(used) > 1e-12) acc *= ksum / used;
            } else {
                for (int v = 0; v < kh; v++) {
                    int yy = y + v - cy;
                    for (int u = 0; u < kw; u++) {
                        int xx = x + u - cx;
                        double val;
                        if (xx >= 0 && xx < w && yy >= 0 && yy < h)
                            val = in->d[(size_t)yy * w + xx];
                        else if (border == BORDER_ZERO)
                            val = 0.0;
                        else
                            val = in->d[(size_t)fold(yy, h, border) * w + fold(xx, w, border)];
                        acc += val * k[v * kw + u];
                    }
                }
            }
            out->d[(size_t)y * w + x] = acc;
        }
    }
}
