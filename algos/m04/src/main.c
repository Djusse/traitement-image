/* algos/m04/src/main.c
 * Lot M04 — Géométrie et interpolation
 * Algorithmes : resize_nearest, resize_bilinear, resize_bicubic,
 *               flip, rotate90, crop, rotate (bonus)
 *
 * Contrat : une seule ligne JSON sur stdout, tout le reste sur stderr.
 * Codes retour : 0=ok, 2=arg invalide, 3=image illisible, 4=op impossible, 5=erreur I/O
 */

#define _POSIX_C_SOURCE 200809L
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "imgio.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* -------------------------------------------------------------------------
 * Manifest embarqué (identique à manifest.json, pour --list)
 * ------------------------------------------------------------------------- */
static const char *MANIFEST_JSON =
"{"
"\"schema\":1,"
"\"group\":\"M04\","
"\"owner\":\"François-Charles ATANGA\","
"\"binary\":\"traitimg-m04\","
"\"language\":\"c\","
"\"algorithms\":["
"{"
"\"id\":\"resize_nearest\","
"\"label\":\"Redimensionnement plus proche voisin\","
"\"chapter\":2,"
"\"summary\":\"Redimensionne l'image par duplication du pixel le plus proche (effet d'escalier). Rapide mais produit des artefacts en créneau.\","
"\"status\":\"obligatoire\","
"\"input\":\"any\","
"\"geometry\":\"free\","
"\"outputs\":[{\"file\":\"result.pgm\",\"type\":\"gray\",\"label\":\"Image redimensionnée\"}],"
"\"params\":[{\"name\":\"scale\",\"label\":\"Facteur d'échelle\",\"type\":\"float\",\"default\":2.0,\"min\":0.1,\"max\":8.0}]"
"},"
"{"
"\"id\":\"resize_bilinear\","
"\"label\":\"Redimensionnement bilinéaire\","
"\"chapter\":2,"
"\"summary\":\"Interpolation bilinéaire (4 voisins) pour le zoom. Résultat plus lisse que le plus proche voisin.\","
"\"status\":\"obligatoire\","
"\"input\":\"any\","
"\"geometry\":\"free\","
"\"outputs\":[{\"file\":\"result.pgm\",\"type\":\"gray\",\"label\":\"Image redimensionnée\"}],"
"\"params\":[{\"name\":\"scale\",\"label\":\"Facteur d'échelle\",\"type\":\"float\",\"default\":2.0,\"min\":0.1,\"max\":8.0}]"
"},"
"{"
"\"id\":\"resize_bicubic\","
"\"label\":\"Redimensionnement bicubique\","
"\"chapter\":2,"
"\"summary\":\"Interpolation bicubique (16 voisins, noyau cubique). Meilleure qualité que le bilinéaire, préserve mieux les contours.\","
"\"status\":\"obligatoire\","
"\"input\":\"any\","
"\"geometry\":\"free\","
"\"outputs\":[{\"file\":\"result.pgm\",\"type\":\"gray\",\"label\":\"Image redimensionnée\"}],"
"\"params\":[{\"name\":\"scale\",\"label\":\"Facteur d'échelle\",\"type\":\"float\",\"default\":2.0,\"min\":0.1,\"max\":8.0}]"
"},"
"{"
"\"id\":\"flip\","
"\"label\":\"Miroir\","
"\"chapter\":2,"
"\"summary\":\"Applique un miroir horizontal, vertical ou les deux axes simultanément.\","
"\"status\":\"obligatoire\","
"\"input\":\"any\","
"\"outputs\":[{\"file\":\"result.pgm\",\"type\":\"gray\",\"label\":\"Image retournée\"}],"
"\"params\":[{\"name\":\"axis\",\"label\":\"Axe\",\"type\":\"enum\",\"values\":[\"h\",\"v\",\"both\"],\"default\":\"h\"}]"
"},"
"{"
"\"id\":\"rotate90\","
"\"label\":\"Rotation 90°\","
"\"chapter\":2,"
"\"summary\":\"Rotation d'un multiple de 90° dans le sens horaire. quarter=1 → 90°, quarter=2 → 180°, quarter=3 → 270°.\","
"\"status\":\"obligatoire\","
"\"input\":\"any\","
"\"geometry\":\"free\","
"\"outputs\":[{\"file\":\"result.pgm\",\"type\":\"gray\",\"label\":\"Image pivotée\"}],"
"\"params\":[{\"name\":\"quarter\",\"label\":\"Nombre de quarts de tour\",\"type\":\"int\",\"default\":1,\"min\":0,\"max\":3}]"
"},"
"{"
"\"id\":\"crop\","
"\"label\":\"Recadrage\","
"\"chapter\":2,"
"\"summary\":\"Recadre une région rectangulaire de l'image. Rejette si la zone dépasse les dimensions de l'image.\","
"\"status\":\"obligatoire\","
"\"input\":\"any\","
"\"geometry\":\"free\","
"\"outputs\":[{\"file\":\"result.pgm\",\"type\":\"gray\",\"label\":\"Image recadrée\"}],"
"\"params\":["
"{\"name\":\"x\",\"label\":\"Colonne de départ\",\"type\":\"int\",\"default\":0,\"min\":0,\"max\":65535},"
"{\"name\":\"y\",\"label\":\"Ligne de départ\",\"type\":\"int\",\"default\":0,\"min\":0,\"max\":65535},"
"{\"name\":\"width\",\"label\":\"Largeur\",\"type\":\"int\",\"default\":64,\"min\":1,\"max\":65535},"
"{\"name\":\"height\",\"label\":\"Hauteur\",\"type\":\"int\",\"default\":64,\"min\":1,\"max\":65535}"
"]"
"},"
"{"
"\"id\":\"rotate\","
"\"label\":\"Rotation libre\","
"\"chapter\":2,"
"\"summary\":\"Rotation d'un angle quelconque autour du centre, interpolation bilinéaire, pixels hors champ remplis avec la valeur fill.\","
"\"status\":\"bonus\","
"\"input\":\"any\","
"\"geometry\":\"free\","
"\"outputs\":[{\"file\":\"result.pgm\",\"type\":\"gray\",\"label\":\"Image pivotée\"}],"
"\"params\":["
"{\"name\":\"angle\",\"label\":\"Angle (degrés)\",\"type\":\"float\",\"default\":30.0,\"min\":-360.0,\"max\":360.0},"
"{\"name\":\"fill\",\"label\":\"Valeur de remplissage\",\"type\":\"int\",\"default\":0,\"min\":0,\"max\":255}"
"]"
"}"
"]}";

/* -------------------------------------------------------------------------
 * Gestion des paramètres
 * ------------------------------------------------------------------------- */
#define MAX_PARAMS 32

typedef struct {
    char name[64];
    char value[512];
} Param;

static const char *param_get(Param *ps, int n, const char *name, const char *def) {
    for (int i = 0; i < n; i++)
        if (strcmp(ps[i].name, name) == 0) return ps[i].value;
    return def;
}

static int param_int(Param *ps, int n, const char *name, int def, int *err) {
    const char *v = param_get(ps, n, name, NULL);
    if (!v) return def;
    char *end;
    long val = strtol(v, &end, 10);
    if (*end != '\0' || end == v) { *err = 1; return 0; }
    return (int)val;
}

static double param_float(Param *ps, int n, const char *name, double def, int *err) {
    const char *v = param_get(ps, n, name, NULL);
    if (!v) return def;
    char *end;
    double val = strtod(v, &end);
    if (*end != '\0' || end == v) { *err = 1; return 0.0; }
    return val;
}

/* -------------------------------------------------------------------------
 * Utilitaires
 * ------------------------------------------------------------------------- */
static int new_dim(int d, double scale) {
    int nd = (int)(d * scale + 0.5);
    return nd < 1 ? 1 : nd;
}

/* Noyau cubique de Keys (a = -0.5, convention cours) */
static double cubic_kernel(double t) {
    double a = -0.5;
    t = fabs(t);
    if (t < 1.0) return (a + 2.0) * t * t * t - (a + 3.0) * t * t + 1.0;
    if (t < 2.0) return a * t * t * t - 5.0 * a * t * t + 8.0 * a * t - 4.0 * a;
    return 0.0;
}

/* -------------------------------------------------------------------------
 * Algorithmes
 * ------------------------------------------------------------------------- */

/* resize_nearest : plus proche voisin */
static int algo_resize_nearest(const Image *in, const char *out_dir,
                                Param *ps, int np) {
    int err = 0;
    double scale = param_float(ps, np, "scale", 2.0, &err);
    if (err || scale < 0.1 || scale > 8.0) {
        fprintf(stderr, "scale doit être un flottant dans [0.1, 8.0]\n");
        return 2;
    }

    int nw = new_dim(in->w, scale);
    int nh = new_dim(in->h, scale);
    Image *out = img_new(nw, nh, in->c);
    if (!out) return 5;

    for (int y = 0; y < nh; y++) {
        int sy = (int)(y / scale);
        if (sy >= in->h) sy = in->h - 1;
        for (int x = 0; x < nw; x++) {
            int sx = (int)(x / scale);
            if (sx >= in->w) sx = in->w - 1;
            for (int ch = 0; ch < in->c; ch++)
                img_set(out, x, y, ch, img_get(in, sx, sy, ch));
        }
    }

    char path[1024];
    snprintf(path, sizeof path, "%s/result.pgm", out_dir);
    int ok = img_write(path, out);
    img_free(out);
    if (!ok) { fprintf(stderr, "écriture échouée : %s\n", path); return 5; }
    return 0;
}

/* resize_bilinear : interpolation bilinéaire */
static int algo_resize_bilinear(const Image *in, const char *out_dir,
                                 Param *ps, int np) {
    int err = 0;
    double scale = param_float(ps, np, "scale", 2.0, &err);
    if (err || scale < 0.1 || scale > 8.0) {
        fprintf(stderr, "scale doit être un flottant dans [0.1, 8.0]\n");
        return 2;
    }

    int nw = new_dim(in->w, scale);
    int nh = new_dim(in->h, scale);
    Image *out = img_new(nw, nh, in->c);
    if (!out) return 5;

    for (int y = 0; y < nh; y++) {
        double fy = y / scale;
        int y0 = (int)fy;
        int y1 = y0 + 1;
        double dy = fy - y0;
        if (y1 >= in->h) y1 = in->h - 1;
        if (y0 >= in->h) y0 = in->h - 1;

        for (int x = 0; x < nw; x++) {
            double fx = x / scale;
            int x0 = (int)fx;
            int x1 = x0 + 1;
            double dx = fx - x0;
            if (x1 >= in->w) x1 = in->w - 1;
            if (x0 >= in->w) x0 = in->w - 1;

            for (int ch = 0; ch < in->c; ch++) {
                double v00 = img_get(in, x0, y0, ch);
                double v10 = img_get(in, x1, y0, ch);
                double v01 = img_get(in, x0, y1, ch);
                double v11 = img_get(in, x1, y1, ch);
                double val = (1.0 - dx) * (1.0 - dy) * v00
                           + dx        * (1.0 - dy) * v10
                           + (1.0 - dx) * dy        * v01
                           + dx        * dy        * v11;
                img_set(out, x, y, ch, val);
            }
        }
    }

    char path[1024];
    snprintf(path, sizeof path, "%s/result.pgm", out_dir);
    int ok = img_write(path, out);
    img_free(out);
    if (!ok) { fprintf(stderr, "écriture échouée : %s\n", path); return 5; }
    return 0;
}

/* resize_bicubic : interpolation bicubique (noyau de Keys) */
static int algo_resize_bicubic(const Image *in, const char *out_dir,
                                Param *ps, int np) {
    int err = 0;
    double scale = param_float(ps, np, "scale", 2.0, &err);
    if (err || scale < 0.1 || scale > 8.0) {
        fprintf(stderr, "scale doit être un flottant dans [0.1, 8.0]\n");
        return 2;
    }

    int nw = new_dim(in->w, scale);
    int nh = new_dim(in->h, scale);
    Image *out = img_new(nw, nh, in->c);
    if (!out) return 5;

    for (int y = 0; y < nh; y++) {
        double fy = y / scale;
        int yi = (int)fy;
        double dy = fy - yi;

        for (int x = 0; x < nw; x++) {
            double fx = x / scale;
            int xi = (int)fx;
            double dx = fx - xi;

            for (int ch = 0; ch < in->c; ch++) {
                double val = 0.0;
                for (int m = -1; m <= 2; m++) {
                    double wy = cubic_kernel(m - dy);
                    for (int k = -1; k <= 2; k++) {
                        double wx = cubic_kernel(k - dx);
                        /* bordure replicate */
                        int sx = img_clampi(xi + k, 0, in->w - 1);
                        int sy = img_clampi(yi + m, 0, in->h - 1);
                        val += wx * wy * img_get(in, sx, sy, ch);
                    }
                }
                img_set(out, x, y, ch, val);
            }
        }
    }

    char path[1024];
    snprintf(path, sizeof path, "%s/result.pgm", out_dir);
    int ok = img_write(path, out);
    img_free(out);
    if (!ok) { fprintf(stderr, "écriture échouée : %s\n", path); return 5; }
    return 0;
}

/* flip : miroir horizontal, vertical ou les deux */
static int algo_flip(const Image *in, const char *out_dir,
                     Param *ps, int np) {
    const char *axis = param_get(ps, np, "axis", "h");
    if (strcmp(axis, "h") != 0 && strcmp(axis, "v") != 0 &&
        strcmp(axis, "both") != 0) {
        fprintf(stderr, "axis doit être 'h', 'v' ou 'both'\n");
        return 2;
    }

    int flip_h = (strcmp(axis, "h") == 0 || strcmp(axis, "both") == 0);
    int flip_v = (strcmp(axis, "v") == 0 || strcmp(axis, "both") == 0);

    Image *out = img_new(in->w, in->h, in->c);
    if (!out) return 5;

    for (int y = 0; y < in->h; y++) {
        int sy = flip_v ? (in->h - 1 - y) : y;
        for (int x = 0; x < in->w; x++) {
            int sx = flip_h ? (in->w - 1 - x) : x;
            for (int ch = 0; ch < in->c; ch++)
                img_set(out, x, y, ch, img_get(in, sx, sy, ch));
        }
    }

    char path[1024];
    snprintf(path, sizeof path, "%s/result.pgm", out_dir);
    int ok = img_write(path, out);
    img_free(out);
    if (!ok) { fprintf(stderr, "écriture échouée : %s\n", path); return 5; }
    return 0;
}

/* rotate90 : rotation de quarter quarts de tour (sens horaire) */
static int algo_rotate90(const Image *in, const char *out_dir,
                          Param *ps, int np) {
    int err = 0;
    int quarter = param_int(ps, np, "quarter", 1, &err);
    if (err || quarter < 0 || quarter > 3) {
        fprintf(stderr, "quarter doit être un entier dans [0, 3]\n");
        return 2;
    }
    quarter = ((quarter % 4) + 4) % 4;

    int nw, nh;
    if (quarter == 1 || quarter == 3) { nw = in->h; nh = in->w; }
    else                              { nw = in->w; nh = in->h; }

    Image *out = img_new(nw, nh, in->c);
    if (!out) return 5;

    for (int y = 0; y < in->h; y++) {
        for (int x = 0; x < in->w; x++) {
            int ox, oy;
            switch (quarter) {
                case 0: ox = x;              oy = y;              break;
                case 1: ox = in->h - 1 - y;  oy = x;              break;
                case 2: ox = in->w - 1 - x;  oy = in->h - 1 - y;  break;
                case 3: ox = y;              oy = in->w - 1 - x;  break;
                default: ox = x; oy = y; break;
            }
            for (int ch = 0; ch < in->c; ch++)
                img_set(out, ox, oy, ch, img_get(in, x, y, ch));
        }
    }

    char path[1024];
    snprintf(path, sizeof path, "%s/result.pgm", out_dir);
    int ok = img_write(path, out);
    img_free(out);
    if (!ok) { fprintf(stderr, "écriture échouée : %s\n", path); return 5; }
    return 0;
}

/* crop : recadrage rectangulaire */
static int algo_crop(const Image *in, const char *out_dir,
                     Param *ps, int np) {
    int err = 0;
    int cx     = param_int(ps, np, "x",      0,  &err);
    int cy     = param_int(ps, np, "y",      0,  &err);
    int cwidth  = param_int(ps, np, "width",  64, &err);
    int cheight = param_int(ps, np, "height", 64, &err);
    if (err) { fprintf(stderr, "paramètre invalide (attendu entier)\n"); return 2; }
    if (cx < 0 || cy < 0 || cwidth < 1 || cheight < 1) {
        fprintf(stderr, "x, y ≥ 0 et width, height ≥ 1\n"); return 2;
    }
    if (cx + cwidth > in->w || cy + cheight > in->h) {
        fprintf(stderr, "zone de recadrage hors de l'image (%dx%d, demandé x=%d y=%d w=%d h=%d)\n",
                in->w, in->h, cx, cy, cwidth, cheight);
        return 2;
    }

    Image *out = img_new(cwidth, cheight, in->c);
    if (!out) return 5;

    for (int y = 0; y < cheight; y++)
        for (int x = 0; x < cwidth; x++)
            for (int ch = 0; ch < in->c; ch++)
                img_set(out, x, y, ch, img_get(in, cx + x, cy + y, ch));

    char path[1024];
    snprintf(path, sizeof path, "%s/result.pgm", out_dir);
    int ok = img_write(path, out);
    img_free(out);
    if (!ok) { fprintf(stderr, "écriture échouée : %s\n", path); return 5; }
    return 0;
}

/* rotate : rotation libre autour du centre, interpolation bilinéaire (bonus) */
static int algo_rotate(const Image *in, const char *out_dir,
                       Param *ps, int np) {
    int err = 0;
    double angle = param_float(ps, np, "angle", 30.0, &err);
    int fill    = param_int  (ps, np, "fill",  0,    &err);
    if (err) { fprintf(stderr, "paramètre invalide\n"); return 2; }
    if (angle < -360.0 || angle > 360.0) {
        fprintf(stderr, "angle doit être dans [-360, 360]\n"); return 2;
    }
    if (fill < 0 || fill > 255) {
        fprintf(stderr, "fill doit être dans [0, 255]\n"); return 2;
    }

    double rad = angle * M_PI / 180.0;
    double cos_a = cos(rad);
    double sin_a = sin(rad);

    double cx_in  = (in->w - 1) / 2.0;
    double cy_in  = (in->h - 1) / 2.0;

    /* Dimensions de sortie identiques à l'entrée */
    int nw = in->w, nh = in->h;
    double cx_out = (nw - 1) / 2.0;
    double cy_out = (nh - 1) / 2.0;

    Image *out = img_new(nw, nh, in->c);
    if (!out) return 5;

    for (int y = 0; y < nh; y++) {
        double dy = y - cy_out;
        for (int x = 0; x < nw; x++) {
            double dx = x - cx_out;
            /* coordonnée source (rotation inverse) */
            double sx = cos_a * dx + sin_a * dy + cx_in;
            double sy = -sin_a * dx + cos_a * dy + cy_in;

            if (sx < 0.0 || sx > in->w - 1 || sy < 0.0 || sy > in->h - 1) {
                for (int ch = 0; ch < in->c; ch++)
                    img_set(out, x, y, ch, (double)fill);
                continue;
            }

            /* interpolation bilinéaire */
            int x0 = (int)sx, x1 = x0 + 1;
            int y0 = (int)sy, y1 = y0 + 1;
            double ddx = sx - x0, ddy = sy - y0;
            if (x1 >= in->w) x1 = in->w - 1;
            if (y1 >= in->h) y1 = in->h - 1;

            for (int ch = 0; ch < in->c; ch++) {
                double v = (1.0 - ddx) * (1.0 - ddy) * img_get(in, x0, y0, ch)
                         + ddx        * (1.0 - ddy) * img_get(in, x1, y0, ch)
                         + (1.0 - ddx) * ddy        * img_get(in, x0, y1, ch)
                         + ddx        * ddy        * img_get(in, x1, y1, ch);
                img_set(out, x, y, ch, v);
            }
        }
    }

    char path[1024];
    snprintf(path, sizeof path, "%s/result.pgm", out_dir);
    int ok = img_write(path, out);
    img_free(out);
    if (!ok) { fprintf(stderr, "écriture échouée : %s\n", path); return 5; }
    return 0;
}

/* -------------------------------------------------------------------------
 * Selftest
 * ------------------------------------------------------------------------- */
static int run_selftest(void) {
    fprintf(stderr, "selftest: création d'une image synthétique 8x8...\n");
    Image *im = img_new(8, 8, 1);
    if (!im) { fprintf(stderr, "selftest FAIL: img_new\n"); return 1; }
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++)
            img_set(im, x, y, 0, (double)(y * 8 + x) * 255.0 / 63.0);

    /* Test round-trip lecture/écriture */
    const char *tmp = "/tmp/traitimg_m04_selftest.pgm";
    if (!img_write(tmp, im)) {
        fprintf(stderr, "selftest FAIL: img_write\n"); img_free(im); return 1;
    }
    Image *im2 = img_read(tmp);
    if (!im2) {
        fprintf(stderr, "selftest FAIL: img_read\n"); img_free(im); return 1;
    }
    int ok = 1;
    for (int i = 0; i < 8 * 8; i++)
        if (im->px[i] != im2->px[i]) { ok = 0; break; }
    img_free(im); img_free(im2);
    if (!ok) { fprintf(stderr, "selftest FAIL: round-trip PGM différent\n"); return 1; }

    fprintf(stderr, "selftest OK\n");
    return 0;
}

/* -------------------------------------------------------------------------
 * Dispatch et main
 * ------------------------------------------------------------------------- */
static int dispatch(const char *algo, const Image *in,
                    const char *out_dir, Param *ps, int np) {
    if (strcmp(algo, "resize_nearest")  == 0) return algo_resize_nearest (in, out_dir, ps, np);
    if (strcmp(algo, "resize_bilinear") == 0) return algo_resize_bilinear(in, out_dir, ps, np);
    if (strcmp(algo, "resize_bicubic")  == 0) return algo_resize_bicubic (in, out_dir, ps, np);
    if (strcmp(algo, "flip")            == 0) return algo_flip           (in, out_dir, ps, np);
    if (strcmp(algo, "rotate90")        == 0) return algo_rotate90       (in, out_dir, ps, np);
    if (strcmp(algo, "crop")            == 0) return algo_crop           (in, out_dir, ps, np);
    if (strcmp(algo, "rotate")          == 0) return algo_rotate         (in, out_dir, ps, np);
    fprintf(stderr, "algorithme inconnu : %s\n", algo);
    return 2;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <algo> --in <file> --out <dir> [--param k=v]...\n", argv[0]);
        fprintf(stderr, "       %s --list\n", argv[0]);
        fprintf(stderr, "       %s --help\n", argv[0]);
        fprintf(stderr, "       %s selftest\n", argv[0]);
        return 2;
    }

    if (strcmp(argv[1], "--list") == 0) {
        fputs(MANIFEST_JSON, stdout);
        fputc('\n', stdout);
        return 0;
    }
    if (strcmp(argv[1], "--help") == 0) {
        printf("traitimg-m04 — Géométrie et interpolation\n");
        printf("Algorithmes : resize_nearest, resize_bilinear, resize_bicubic,\n");
        printf("              flip, rotate90, crop, rotate (bonus)\n");
        printf("Voir manifest.json ou --list pour le détail des paramètres.\n");
        return 0;
    }
    if (strcmp(argv[1], "selftest") == 0) {
        return run_selftest();
    }

    const char *algo     = argv[1];
    const char *in_path  = NULL;
    const char *out_dir  = NULL;
    Param ps[MAX_PARAMS];
    int np = 0;

    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--in") == 0 && i + 1 < argc) {
            in_path = argv[++i];
        } else if (strcmp(argv[i], "--out") == 0 && i + 1 < argc) {
            out_dir = argv[++i];
        } else if (strcmp(argv[i], "--param") == 0 && i + 1 < argc) {
            char *kv = argv[++i];
            char *eq = strchr(kv, '=');
            if (!eq || np >= MAX_PARAMS) {
                fprintf(stderr, "paramètre malformé : %s\n", kv);
                return 2;
            }
            size_t klen = (size_t)(eq - kv);
            if (klen >= sizeof(ps[0].name)) {
                fprintf(stderr, "nom de paramètre trop long\n");
                return 2;
            }
            memcpy(ps[np].name, kv, klen);
            ps[np].name[klen] = '\0';
            snprintf(ps[np].value, sizeof(ps[0].value), "%s", eq + 1);
            np++;
        } else {
            fprintf(stderr, "argument inconnu : %s\n", argv[i]);
            return 2;
        }
    }

    if (!out_dir) {
        fprintf(stderr, "argument --out manquant\n");
        return 2;
    }

    /* Créer le dossier de sortie si nécessaire */
    char mkdir_cmd[1024];
    snprintf(mkdir_cmd, sizeof mkdir_cmd, "mkdir -p \"%s\"", out_dir);
    system(mkdir_cmd);

    Image *in = NULL;
    if (in_path) {
        in = img_read(in_path);
        if (!in) {
            fprintf(stderr, "impossible de lire l'image : %s\n", in_path);
            printf("{\"status\":\"error\",\"code\":3,\"message\":\"cannot read %s\"}\n", in_path);
            return 3;
        }
    } else {
        fprintf(stderr, "argument --in manquant\n");
        printf("{\"status\":\"error\",\"code\":2,\"message\":\"missing --in\"}\n");
        return 2;
    }

    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);

    int rc = dispatch(algo, in, out_dir, ps, np);
    img_free(in);

    clock_gettime(CLOCK_MONOTONIC, &t1);
    double ms = (t1.tv_sec - t0.tv_sec) * 1000.0
              + (t1.tv_nsec - t0.tv_nsec) / 1e6;

    if (rc == 0) {
        printf("{\"status\":\"ok\",\"outputs\":[\"result.pgm\"],\"ms\":%.1f}\n", ms);
    } else {
        printf("{\"status\":\"error\",\"code\":%d,\"message\":\"see stderr\"}\n", rc);
    }
    return rc;
}
