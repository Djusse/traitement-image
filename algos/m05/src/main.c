/* traitimg-m05 — Lot M05 : convolution et filtres linéaires.
 *
 * Invocation (contrat §3.2) :
 *   traitimg-m05 <algo_id> --in <img> --out <dossier> [--param nom=valeur]...
 *   traitimg-m05 --list | --help | selftest
 *
 * stdout ne contient qu'UNE ligne JSON ; tout le reste va sur stderr. */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "algos.h"
#include "imgio.h"
#include "manifest_gen.h"
#include "params.h"
#include "plane.h"

/* ------------------------------------------------------------------ */
/* Table des algorithmes du lot                                         */
/* ------------------------------------------------------------------ */

/* Un algorithme est soit « gris » (run : plan -> plan, sortie result.pgm),
 * soit « couleur » (rgb_run : image RVB -> image RVB, sortie result.ppm). */
typedef struct {
    const char *id;
    AlgoFn      run;
    SelftestFn  selftest;
    RgbFn       rgb_run;
} Algo;

static const Algo ALGOS[] = {
    { "convolve",           algo_convolve,           selftest_convolve, NULL },
    { "mean",              algo_mean,              selftest_mean, NULL },
    { "gaussian",          algo_gaussian,          selftest_gaussian, NULL },
    { "gaussian_separable",algo_gaussian_separable,selftest_gaussian_separable, NULL },
    { "sharpen",           algo_sharpen,           selftest_sharpen, NULL },
    { "emboss",            algo_emboss,            selftest_emboss, NULL },
    { "filter_rgb",        NULL,                   selftest_filter_rgb, algo_filter_rgb },
    { NULL, NULL, NULL, NULL }
};

static const Algo *find_algo(const char *id) {
    for (const Algo *a = ALGOS; a->id; a++)
        if (strcmp(a->id, id) == 0) return a;
    return NULL;
}

/* ------------------------------------------------------------------ */
/* Protocole stdout / codes retour (§3.7)                               */
/* ------------------------------------------------------------------ */

static void json_escape_print(const char *s) {
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') printf("\\%c", c);
        else if (c == '\n') printf("\\n");
        else if (c == '\t') printf("\\t");
        else if (c < 0x20) printf("\\u%04x", c);
        else putchar(c);
    }
}

static int fail(int code, const char *fmt, ...) {
    char msg[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    fprintf(stderr, "traitimg-m05: error %d: %s\n", code, msg);
    printf("{\"status\":\"error\",\"code\":%d,\"message\":\"", code);
    json_escape_print(msg);
    printf("\"}\n");
    return code;
}

static double now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}

/* mkdir -p sans appel au shell */
static int mkdir_p(const char *path) {
    char tmp[4096];
    size_t len = strlen(path);
    if (len == 0 || len >= sizeof tmp) return -1;
    memcpy(tmp, path, len + 1);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir(tmp, 0755) != 0 && errno != EEXIST) return -1;
            *p = '/';
        }
    }
    if (mkdir(tmp, 0755) != 0 && errno != EEXIST) return -1;
    struct stat st;
    return (stat(tmp, &st) == 0 && S_ISDIR(st.st_mode)) ? 0 : -1;
}

/* ------------------------------------------------------------------ */
/* Aide                                                                 */
/* ------------------------------------------------------------------ */

static void usage(FILE *f, const char *prog) {
    fprintf(f, "Usage: %s <algo_id> --in <image.pgm|.ppm> --out <dossier> [--param nom=valeur]...\n", prog);
    fprintf(f, "       %s --list      (manifeste JSON)\n", prog);
    fprintf(f, "       %s --help\n", prog);
    fprintf(f, "       %s selftest    (auto-tests, résumé sur stderr)\n", prog);
    fprintf(f, "\nAlgorithmes :");
    for (const Algo *a = ALGOS; a->id; a++) fprintf(f, " %s", a->id);
    fprintf(f, "\nLes images RVB sont converties en gris (BT.601) avant filtrage,\n"
               "sauf filter_rgb qui filtre chaque canal et produit result.ppm.\n");
}

/* ------------------------------------------------------------------ */
/* Auto-tests                                                           */
/* ------------------------------------------------------------------ */

int st_check(int cond, const char *what) {
    fprintf(stderr, "  [%s] %s\n", cond ? " OK " : "FAIL", what);
    return cond ? 0 : 1;
}

/* Round-trip read -> write -> read sur un fichier temporaire (hors du
 * dossier courant), pour une image grise et une image couleur. */
static int selftest_imgio(void) {
    int fails = 0;
    const char *tmpdir = getenv("TMPDIR");
    char dir[1024];
    snprintf(dir, sizeof dir, "%s/traitimg-m05-XXXXXX", tmpdir && *tmpdir ? tmpdir : "/tmp");
    if (!mkdtemp(dir)) return st_check(0, "imgio: création d'un dossier temporaire");

    for (int c = 1; c <= 3; c += 2) {
        char path[1100];
        snprintf(path, sizeof path, "%s/rt.%s", dir, c == 1 ? "pgm" : "ppm");
        Image *a = img_new(7, 5, c);
        for (size_t i = 0; i < (size_t)7 * 5 * c; i++) a->px[i] = (unsigned char)(i * 37 % 256);
        int ok = img_write(path, a);
        Image *b = ok ? img_read(path) : NULL;
        fails += st_check(b && b->w == 7 && b->h == 5 && b->c == c,
                          c == 1 ? "imgio: dimensions après round-trip (gris)"
                                 : "imgio: dimensions après round-trip (couleur)");
        fails += st_check(b && memcmp(a->px, b->px, (size_t)7 * 5 * c) == 0,
                          c == 1 ? "imgio: pixels identiques après round-trip (gris)"
                                 : "imgio: pixels identiques après round-trip (couleur)");
        img_free(a);
        img_free(b);
        remove(path);
    }
    rmdir(dir);

    /* conversion BT.601 et clamp/arrondi à l'écriture */
    Image *rgb = img_new(1, 1, 3);
    rgb->px[0] = 100; rgb->px[1] = 150; rgb->px[2] = 200;
    Plane *p = plane_from_image(rgb);
    double g = 0.299 * 100 + 0.587 * 150 + 0.114 * 200;
    fails += st_check(p && p->d[0] == g, "plane: conversion RVB -> gris BT.601");
    p->d[0] = 300.0;
    Image *o = plane_to_image(p);
    fails += st_check(o && o->px[0] == 255, "plane: clamp à 255");
    p->d[0] = 12.5;
    img_free(o);
    o = plane_to_image(p);
    fails += st_check(o && o->px[0] == 13, "plane: arrondi demi vers le haut");
    img_free(o);
    img_free(rgb);
    plane_free(p);
    return fails;
}

static int run_selftest(void) {
    fprintf(stderr, "selftest traitimg-m05\n");
    int fails = selftest_imgio();
    for (const Algo *a = ALGOS; a->id; a++) {
        if (a->selftest) {
            fprintf(stderr, "- %s\n", a->id);
            fails += a->selftest();
        }
    }
    fprintf(stderr, "selftest: %s (%d échec(s))\n", fails ? "ÉCHEC" : "OK", fails);
    return fails ? 1 : 0;
}

/* Algorithme couleur : entrée RVB obligatoire (code 4 sinon), sortie result.ppm. */
static int run_rgb(const Algo *algo, Params *ps, Image *im, const char *out_dir, double t0) {
    if (im->c != 3) {
        img_free(im);
        return fail(4, "algorithm '%s' needs a color (PPM) image", algo->id);
    }
    Image *out = NULL;
    int rc = algo->rgb_run(ps, im, &out);
    img_free(im);
    if (rc != 0) return fail(rc, "%s", ps->err[0] ? ps->err : "algorithm failed");
    if (mkdir_p(out_dir) != 0) { img_free(out); return fail(5, "cannot create %s", out_dir); }
    char path[4200];
    snprintf(path, sizeof path, "%s/result.ppm", out_dir);
    int ok = img_write(path, out);
    img_free(out);
    if (!ok) return fail(5, "cannot write %s", path);
    printf("{\"status\":\"ok\",\"outputs\":[\"result.ppm\"],\"ms\":%.1f}\n", now_ms() - t0);
    return 0;
}

/* ------------------------------------------------------------------ */
/* Point d'entrée                                                       */
/* ------------------------------------------------------------------ */

int main(int argc, char **argv) {
    double t0 = now_ms();

    if (argc < 2) {
        usage(stderr, argv[0]);
        return fail(2, "missing algorithm id");
    }
    if (strcmp(argv[1], "--list") == 0) {
        fputs(MANIFEST_JSON, stdout);
        return 0;
    }
    if (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0) {
        usage(stdout, argv[0]);
        return 0;
    }
    if (strcmp(argv[1], "selftest") == 0) return run_selftest();

    const Algo *algo = find_algo(argv[1]);
    if (!algo) return fail(2, "unknown algorithm '%s'", argv[1]);

    const char *in_path = NULL, *out_dir = NULL;
    static Params ps;
    for (int i = 2; i < argc; i++) {
        const char *a = argv[i];
        if (i + 1 >= argc) return fail(2, "option '%s' needs a value", a);
        if (strcmp(a, "--in") == 0) in_path = argv[++i];
        else if (strcmp(a, "--out") == 0) out_dir = argv[++i];
        else if (strcmp(a, "--param") == 0) {
            if (params_add(&ps, argv[++i]) != 0) return fail(2, "%s", ps.err);
        } else return fail(2, "unknown option '%s'", a);
    }
    if (!out_dir) return fail(2, "missing --out");
    if (!in_path) return fail(2, "missing --in (algorithm '%s' needs an input image)", algo->id);

    /* 1) validation des paramètres avant toute lecture */
    int rc = algo->rgb_run ? algo->rgb_run(&ps, NULL, NULL) : algo->run(&ps, NULL, NULL);
    if (rc == 0 && p_check_unused(&ps) != 0) rc = 2;
    if (rc != 0) return fail(rc, "%s", ps.err);

    /* 2) lecture de l'image */
    Image *im = img_read(in_path);
    if (!im) return fail(3, "cannot read %s", in_path);
    if (algo->rgb_run) return run_rgb(algo, &ps, im, out_dir, t0);
    Plane *in = plane_from_image(im);
    img_free(im);
    if (!in) return fail(5, "out of memory");

    /* 3) calcul */
    Plane *res = NULL;
    rc = algo->run(&ps, in, &res);
    plane_free(in);
    if (rc != 0) return fail(rc, "%s", ps.err[0] ? ps.err : "algorithm failed");

    /* 4) écriture dans --out uniquement */
    if (mkdir_p(out_dir) != 0) { plane_free(res); return fail(5, "cannot create %s", out_dir); }
    char path[4200];
    snprintf(path, sizeof path, "%s/result.pgm", out_dir);
    Image *out = plane_to_image(res);
    plane_free(res);
    if (!out) return fail(5, "out of memory");
    int ok = img_write(path, out);
    img_free(out);
    if (!ok) return fail(5, "cannot write %s", path);

    printf("{\"status\":\"ok\",\"outputs\":[\"result.pgm\"],\"ms\":%.1f}\n", now_ms() - t0);
    return 0;
}
