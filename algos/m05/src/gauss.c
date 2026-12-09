#include "gauss.h"

#include <math.h>

#include "conv.h"

int gauss_params(Params *ps, int *ksize, double *sigma) {
    if (p_int(ps, "ksize", 5, 3, GAUSS_KMAX, 1, ksize)) return 2;
    if (p_float(ps, "sigma", 1.0, 0.1, 10.0, sigma)) return 2;
    return 0;
}

void gauss_kernel_2d(double *k, int ksize, double sigma) {
    const int c = (ksize - 1) / 2;
    double sum = 0.0;
    for (int v = -c; v <= c; v++)
        for (int u = -c; u <= c; u++) {
            double g = exp(-(double)(u * u + v * v) / (2.0 * sigma * sigma));
            k[(v + c) * ksize + (u + c)] = g;
            sum += g;
        }
    for (int i = 0; i < ksize * ksize; i++) k[i] /= sum;
}

void gauss_kernel_1d(double *k, int ksize, double sigma) {
    const int c = (ksize - 1) / 2;
    double sum = 0.0;
    for (int u = -c; u <= c; u++) {
        k[u + c] = exp(-(double)(u * u) / (2.0 * sigma * sigma));
        sum += k[u + c];
    }
    for (int i = 0; i < ksize; i++) k[i] /= sum;
}

Plane *gauss_filter_2d(const Plane *in, int ksize, double sigma) {
    double k[GAUSS_KMAX * GAUSS_KMAX];
    gauss_kernel_2d(k, ksize, sigma);
    Plane *out = plane_new(in->w, in->h);
    if (out) conv2d(in, out, k, ksize, ksize, BORDER_REPLICATE);
    return out;
}
