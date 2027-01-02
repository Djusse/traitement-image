#include "imgio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Image *img_new(int w, int h, int c) {
    if (w <= 0 || h <= 0 || (c != 1 && c != 3)) return NULL;
    Image *im = (Image *)malloc(sizeof(Image));
    if (!im) return NULL;
    im->w = w; im->h = h; im->c = c;
    im->px = (unsigned char *)calloc((size_t)w * (size_t)h * (size_t)c, 1);
    if (!im->px) { free(im); return NULL; }
    return im;
}

void img_free(Image *im) {
    if (im) { free(im->px); free(im); }
}

int img_clampi(int v, int lo, int hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

double img_get(const Image *im, int x, int y, int ch) {
    return (double)im->px[((size_t)y * im->w + x) * im->c + ch];
}

void img_set(Image *im, int x, int y, int ch, double v) {
    if (!im || x < 0 || y < 0 || x >= im->w || y >= im->h || ch < 0 || ch >= im->c) return;
    int iv = (int)(v + 0.5);
    if (iv < 0) iv = 0;
    if (iv > 255) iv = 255;
    im->px[((size_t)y * im->w + x) * im->c + ch] = (unsigned char)iv;
}

double img_get_border(const Image *im, int x, int y, int ch, int mode) {
    if (x >= 0 && y >= 0 && x < im->w && y < im->h) return img_get(im, x, y, ch);
    if (mode == 0) return 0.0;
    if (mode == 1) {
        if (x < 0) x = 0; if (x >= im->w) x = im->w - 1;
        if (y < 0) y = 0; if (y >= im->h) y = im->h - 1;
        return img_get(im, x, y, ch);
    }
    /* mirror (réflexion sans répéter le bord) */
    int w = im->w, h = im->h;
    int iter = 0;
    while ((x < 0 || x >= w || y < 0 || y >= h) && iter < 100) {
        if (x < 0) x = -x;
        if (x >= w) x = 2 * (w - 1) - x;
        if (y < 0) y = -y;
        if (y >= h) y = 2 * (h - 1) - y;
        iter++;
    }
    /* si toujours hors bornes après 100 itérations (cas dégénéré w=1 ou h=1), replicate */
    if (x < 0) x = 0; if (x >= w) x = w - 1;
    if (y < 0) y = 0; if (y >= h) y = h - 1;
    return img_get(im, x, y, ch);
}

static int skip_space_comments(FILE *f) {
    int ch;
    for (;;) {
        ch = fgetc(f);
        if (ch == '#') {
            while ((ch = fgetc(f)) != '\n' && ch != EOF) { /* ignore */ }
        } else if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
            continue;
        } else {
            if (ch != EOF) ungetc(ch, f);
            return ch;
        }
    }
}

static int read_int_token(FILE *f) {
    if (skip_space_comments(f) == EOF) return -1;
    int v;
    if (fscanf(f, "%d", &v) != 1) return -1;
    return v;
}

Image *img_read(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;

    int m1 = fgetc(f), m2 = fgetc(f);
    if (m1 != 'P' || (m2 != '5' && m2 != '6' && m2 != '2' && m2 != '3')) {
        fclose(f); return NULL;
    }
    int c = (m2 == '5' || m2 == '2') ? 1 : 3;

    int w = read_int_token(f);
    int h = read_int_token(f);
    int maxv = read_int_token(f);
    if (w <= 0 || h <= 0 || maxv <= 0 || maxv > 255) { fclose(f); return NULL; }

    Image *im = img_new(w, h, c);
    if (!im) { fclose(f); return NULL; }

    if (m2 == '5' || m2 == '6') {
        /* Un seul blanc sépare maxval des données (norme Netpbm) : en sauter
         * davantage avalerait un premier pixel valant 9, 10, 13, 32 ou 35. */
        fgetc(f);
        size_t n = (size_t)w * (size_t)h * (size_t)c;
        if (fread(im->px, 1, n, f) != n) { img_free(im); fclose(f); return NULL; }
    } else {
        size_t n = (size_t)w * (size_t)h * (size_t)c;
        for (size_t i = 0; i < n; i++) {
            int v = read_int_token(f);
            if (v < 0) { img_free(im); fclose(f); return NULL; }
            im->px[i] = (unsigned char)img_clampi(v, 0, 255);
        }
    }
    fclose(f);
    return im;
}

int img_write(const char *path, const Image *im) {
    if (!im) return 0;
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    fprintf(f, "%s\n%d %d\n255\n", im->c == 1 ? "P5" : "P6", im->w, im->h);
    size_t n = (size_t)im->w * (size_t)im->h * (size_t)im->c;
    size_t written = fwrite(im->px, 1, n, f);
    fclose(f);
    return written == n;
}
