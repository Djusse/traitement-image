/* Lot M01 — Socle : I/O, statistiques, conversions.
 * Ligne de commande, algorithmes et selftest (contrat §3). */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "imgio.h"
#include "manifest_gen.h"

/* Codes retour du contrat (§3.7) */
enum {
    RC_OK = 0,
    RC_ARG = 2,        /* argument ou paramètre invalide */
    RC_IMAGE = 3,      /* image illisible */
    RC_IMPOSSIBLE = 4, /* canal couleur demandé sur une image grise */
    RC_INTERNAL = 5    /* allocation, écriture */
};

static char last_error[1024] = "";

/* Mémorise un message d'erreur et retourne `code` (pour `return fail(...)`). */
__attribute__((format(printf, 2, 3)))
static int fail(int code, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(last_error, sizeof last_error, fmt, ap);
    va_end(ap);
    return code;
}

/* ------------------------------------------------------------- paramètres */

/* Unique paramètre d'un algorithme ; doit refléter manifest.json.
 * `choices` != NULL : enum, `def` et la valeur lue sont des indices.
 * Sinon : entier borné. */
typedef struct {
    const char *name;               /* NULL : aucun paramètre */
    const char *const *choices;
    int def, min, max;
} ParamSpec;

/* L'indice 0..2 est celui du canal dans l'image ; GRAY = luminance BT.601. */
enum { GRAY = 3 };
static const char *const CHANNELS[] = {"r", "g", "b", "gray", NULL};
static const char *const RGB_CHANNELS[] = {"r", "g", "b", NULL};

static int param_parse(const ParamSpec *spec, const char *text, int *out) {
    if (spec->choices) {
        for (int i = 0; spec->choices[i]; i++)
            if (strcmp(spec->choices[i], text) == 0) { *out = i; return RC_OK; }
        return fail(RC_ARG, "paramètre %s=%s : valeur non prévue", spec->name, text);
    }
    /* strtol tolère des blancs en tête : on les refuse. */
    char *end = NULL;
    errno = 0;
    long v = strtol(text, &end, 10);
    if (end == text || *end != '\0' || strspn(text, "+-0123456789") != strlen(text))
        return fail(RC_ARG, "paramètre %s=%s : entier attendu", spec->name, text);
    if (errno == ERANGE || v < spec->min || v > spec->max)
        return fail(RC_ARG, "paramètre %s=%s hors bornes [%d, %d]",
                    spec->name, text, spec->min, spec->max);
    *out = (int)v;
    return RC_OK;
}

/* ---------------------------------------------------------------- calculs */

static size_t pixel_count(const Image *im) { return (size_t)im->w * (size_t)im->h; }

/* Extrait un canal, ou la luminance (0.299 R + 0.587 G + 0.114 B) pour GRAY.
 * L'image grise est son propre canal gris. */
static int extract_plane(const Image *im, int channel, Image **out) {
    if (im->c == 1 && channel != GRAY)
        return fail(RC_IMPOSSIBLE, "canal %s demandé sur une image grise", CHANNELS[channel]);
    Image *res = img_new(im->w, im->h, 1);
    if (!res) return fail(RC_INTERNAL, "allocation impossible");
    for (int y = 0; y < im->h; y++)
        for (int x = 0; x < im->w; x++) {
            double v;
            if (im->c == 1) v = img_get(im, x, y, 0);
            else if (channel != GRAY) v = img_get(im, x, y, channel);
            else v = 0.299 * img_get(im, x, y, 0) + 0.587 * img_get(im, x, y, 1)
                   + 0.114 * img_get(im, x, y, 2);
            img_set(res, x, y, 0, v);
        }
    *out = res;
    return RC_OK;
}

static void count_levels(const Image *plane, size_t hist[256]) {
    memset(hist, 0, 256 * sizeof hist[0]);
    for (size_t i = 0; i < pixel_count(plane); i++) hist[plane->px[i]]++;
}

typedef struct { double mean, stddev, median; int min, max; } Stats;

/* Toutes les statistiques se déduisent de l'histogramme, en O(n). */
static Stats compute_stats(const size_t hist[256]) {
    Stats s = {0.0, 0.0, 0.0, 255, 0};
    size_t n = 0;
    double sum = 0.0, squares = 0.0;
    for (int v = 0; v < 256; v++) {
        if (hist[v] == 0) continue;
        if (v < s.min) s.min = v;
        s.max = v;
        n += hist[v];
        sum += (double)hist[v] * v;
    }
    s.mean = sum / (double)n;
    for (int v = 0; v < 256; v++) squares += (double)hist[v] * (v - s.mean) * (v - s.mean);
    s.stddev = sqrt(squares / (double)n);

    /* Médiane : moyenne des deux valeurs centrales (confondues si n impair). */
    size_t seen = 0;
    int low = -1, high = -1;
    for (int v = 0; v < 256 && high < 0; v++) {
        seen += hist[v];
        if (low < 0 && seen > (n - 1) / 2) low = v;
        if (seen > n / 2) high = v;
    }
    s.median = (low + high) / 2.0;
    return s;
}

/* q = round(v/255·(L−1)), puis réétalement sur 0..255, avec L = 2^bits. */
static double quantize_level(double v, int bits) {
    double top = (double)((1 << bits) - 1);
    double q = floor(v / 255.0 * top + 0.5);
    return q * 255.0 / top;
}

static int reduced_size(int size, int factor) { return (size + factor - 1) / factor; }

/* ---------------------------------------------------------------- sorties */

static char *join_path(const char *dir, const char *name) {
    size_t len = strlen(dir) + strlen(name) + 2;
    char *path = malloc(len);
    if (path) snprintf(path, len, "%s/%s", dir, name);
    return path;
}

static int write_image(const Image *im, const char *dir, const char *name) {
    char *path = join_path(dir, name);
    if (!path) return fail(RC_INTERNAL, "allocation impossible");
    int rc = img_write(path, im) ? RC_OK : fail(RC_INTERNAL, "écriture impossible : %s", path);
    free(path);
    return rc;
}

/* Ouvre un fichier de sortie ; à refermer avec close_json. */
static FILE *open_json(const char *dir, const char *name) {
    char *path = join_path(dir, name);
    FILE *f = path ? fopen(path, "w") : NULL;
    if (!f) fail(RC_INTERNAL, "écriture impossible : %s/%s", dir, name);
    free(path);
    return f;
}

static int close_json(FILE *f) {
    int bad = ferror(f);
    if (fclose(f) != 0 || bad) return fail(RC_INTERNAL, "écriture du JSON incomplète");
    return RC_OK;
}

static void print_counts(FILE *f, const char *key, const size_t counts[256]) {
    fprintf(f, "  \"%s\": [", key);
    for (int i = 0; i < 256; i++)
        fprintf(f, "%s%s%zu", i ? "," : "", i % 16 ? "" : "\n    ", counts[i]);
    fprintf(f, "\n  ]");
}

/* ------------------------------------------------------------- algorithmes */

static int run_info(const Image *im, int unused, const char *dir) {
    (void)unused;
    size_t bytes = pixel_count(im) * (size_t)im->c;
    int min = 255, max = 0;
    for (size_t i = 0; i < bytes; i++) {
        if (im->px[i] < min) min = im->px[i];
        if (im->px[i] > max) max = im->px[i];
    }
    FILE *f = open_json(dir, "info.json");
    if (!f) return RC_INTERNAL;
    fprintf(f, "{\n  \"width\": %d,\n  \"height\": %d,\n  \"channels\": %d,\n", im->w, im->h, im->c);
    fprintf(f, "  \"type\": \"%s\",\n", im->c == 1 ? "grayscale" : "rgb");
    fprintf(f, "  \"min\": %d,\n  \"max\": %d,\n  \"size_bytes\": %zu\n}\n", min, max, bytes);
    return close_json(f);
}

static int run_histogram(const Image *im, int channel, const char *dir) {
    Image *plane = NULL;
    int rc = extract_plane(im, channel, &plane);
    if (rc != RC_OK) return rc;
    size_t hist[256], cumulative[256], total = 0;
    count_levels(plane, hist);
    img_free(plane);
    for (int i = 0; i < 256; i++) cumulative[i] = total += hist[i];

    FILE *f = open_json(dir, "histogram.json");
    if (!f) return RC_INTERNAL;
    fprintf(f, "{\n");
    print_counts(f, "histogram", hist);
    fprintf(f, ",\n");
    print_counts(f, "cumulative", cumulative);
    fprintf(f, "\n}\n");
    return close_json(f);
}

static int run_stats(const Image *im, int channel, const char *dir) {
    Image *plane = NULL;
    int rc = extract_plane(im, channel, &plane);
    if (rc != RC_OK) return rc;
    size_t hist[256];
    count_levels(plane, hist);
    img_free(plane);
    Stats s = compute_stats(hist);

    FILE *f = open_json(dir, "stats.json");
    if (!f) return RC_INTERNAL;
    fprintf(f, "{\n  \"mean\": %.2f,\n  \"min\": %d,\n  \"max\": %d,\n", s.mean, s.min, s.max);
    fprintf(f, "  \"stddev\": %.2f,\n  \"median\": %.2f,\n  \"range\": %d\n}\n",
            s.stddev, s.median, s.max - s.min);
    return close_json(f);
}

/* Partagé par channel_extract (canal choisi) et gray_from_rgb (luminance). */
static int run_plane(const Image *im, int channel, const char *dir) {
    Image *plane = NULL;
    int rc = extract_plane(im, channel, &plane);
    if (rc == RC_OK) rc = write_image(plane, dir, "result.pgm");
    img_free(plane);
    return rc;
}

static int run_gray_from_rgb(const Image *im, int unused, const char *dir) {
    (void)unused;
    return run_plane(im, GRAY, dir);
}

static int run_quantize(const Image *im, int bits, const char *dir) {
    Image *plane = NULL;
    int rc = extract_plane(im, GRAY, &plane);
    if (rc != RC_OK) return rc;
    for (int y = 0; y < plane->h; y++)
        for (int x = 0; x < plane->w; x++)
            img_set(plane, x, y, 0, quantize_level(img_get(plane, x, y, 0), bits));
    rc = write_image(plane, dir, "result.pgm");
    img_free(plane);
    return rc;
}

static int run_downsample(const Image *im, int factor, const char *dir) {
    Image *plane = NULL;
    int rc = extract_plane(im, GRAY, &plane);
    if (rc != RC_OK) return rc;
    Image *res = img_new(reduced_size(im->w, factor), reduced_size(im->h, factor), 1);
    if (!res) {
        rc = fail(RC_INTERNAL, "allocation impossible");
    } else {
        for (int y = 0; y < res->h; y++)
            for (int x = 0; x < res->w; x++)
                img_set(res, x, y, 0, img_get(plane, x * factor, y * factor, 0));
        rc = write_image(res, dir, "result.pgm");
    }
    img_free(res);
    img_free(plane);
    return rc;
}

typedef struct {
    const char *id;
    const char *output;
    ParamSpec param;
    int (*run)(const Image *im, int value, const char *dir);
} Algo;

static const Algo ALGOS[] = {
    {"info",            "info.json",      {NULL, NULL, 0, 0, 0},              run_info},
    {"histogram",       "histogram.json", {"channel", CHANNELS, GRAY, 0, 0},  run_histogram},
    {"stats",           "stats.json",     {"channel", CHANNELS, GRAY, 0, 0},  run_stats},
    {"gray_from_rgb",   "result.pgm",     {NULL, NULL, 0, 0, 0},              run_gray_from_rgb},
    {"channel_extract", "result.pgm",     {"channel", RGB_CHANNELS, 0, 0, 0}, run_plane},
    {"quantize",        "result.pgm",     {"bits", NULL, 4, 1, 8},            run_quantize},
    {"downsample",      "result.pgm",     {"factor", NULL, 2, 1, 16},         run_downsample},
};
#define N_ALGOS (sizeof ALGOS / sizeof ALGOS[0])

/* --------------------------------------------------------------- selftest */

static int check(const char *what, double got, double expected) {
    int ok = fabs(got - expected) < 1e-9;
    fprintf(stderr, "%s %s", ok ? "ok  " : "FAIL", what);
    if (!ok) fprintf(stderr, " : %g, attendu %g", got, expected);
    fputc('\n', stderr);
    return ok ? 0 : 1;
}

/* Écrit puis relit une image dont le premier pixel vaut `first`. */
static int check_roundtrip(const char *dir, int channels, int first) {
    char path[512], what[64];
    snprintf(path, sizeof path, "%s/roundtrip.pnm", dir);
    snprintf(what, sizeof what, "aller-retour, %d canal(aux), premier pixel %d", channels, first);
    Image *a = img_new(7, 5, channels), *b = NULL;
    int same = 0;
    if (a) {
        size_t n = pixel_count(a) * (size_t)channels;
        for (size_t i = 0; i < n; i++) a->px[i] = (unsigned char)(i * 37 + (size_t)first);
        if (img_write(path, a) && (b = img_read(path)) != NULL)
            same = b->w == 7 && b->h == 5 && b->c == channels && memcmp(a->px, b->px, n) == 0;
    }
    remove(path);
    img_free(a);
    img_free(b);
    return check(what, same, 1);
}

static int run_selftest(void) {
    const char *base = getenv("TMPDIR");
    char dir[256];
    int failures = 0;
    int n = snprintf(dir, sizeof dir, "%s/traitimg-m01-XXXXXX", base && *base ? base : "/tmp");
    if (n < 0 || (size_t)n >= sizeof dir || !mkdtemp(dir)) {
        fprintf(stderr, "FAIL dossier temporaire impossible\n");
        failures++;
    } else {
        /* 9, 10, 13, 32 et 35 ressemblent à un blanc ou à un commentaire. */
        static const int FIRST[] = {1, 9, 10, 13, 32, 35};
        for (size_t i = 0; i < sizeof FIRST / sizeof FIRST[0]; i++) {
            failures += check_roundtrip(dir, 1, FIRST[i]);
            failures += check_roundtrip(dir, 3, FIRST[i]);
        }
        rmdir(dir);
    }

    Image *rgb = img_new(1, 1, 3), *plane = NULL;
    if (rgb) {
        rgb->px[0] = 255; rgb->px[1] = 100; rgb->px[2] = 10;
        if (extract_plane(rgb, GRAY, &plane) == RC_OK)
            failures += check("luminance BT.601 de (255, 100, 10)", plane->px[0], 136);
        img_free(plane);
        plane = NULL;
        if (extract_plane(rgb, 1, &plane) == RC_OK)
            failures += check("canal vert", plane->px[0], 100);
        img_free(plane);
    } else failures++;
    img_free(rgb);

    size_t hist[256] = {0};
    hist[10] = 1; hist[20] = 2; hist[70] = 1; /* 10, 20, 20, 70 */
    Stats s = compute_stats(hist);
    failures += check("moyenne", s.mean, 30);
    failures += check("écart-type", s.stddev, sqrt(550.0));
    failures += check("médiane, effectif pair", s.median, 20);
    hist[20] = 0; /* 10, 70 */
    failures += check("médiane entre deux valeurs", compute_stats(hist).median, 40);

    failures += check("quantification 1 bit, 127", quantize_level(127, 1), 0);
    failures += check("quantification 1 bit, 128", quantize_level(128, 1), 255);
    failures += check("quantification 2 bits, 100", quantize_level(100, 2), 85);
    failures += check("quantification 8 bits, 201", quantize_level(201, 8), 201);
    failures += check("ceil(7/2)", reduced_size(7, 2), 4);
    failures += check("ceil(3/16)", reduced_size(3, 16), 1);

    fprintf(stderr, "selftest : %s (%d échec(s))\n", failures ? "ÉCHEC" : "OK", failures);
    return failures ? 1 : 0;
}

/* --------------------------------------------------------- ligne de commande */

/* Équivalent de `mkdir -p`, sans passer par un shell. */
static int make_dirs(const char *path) {
    char *tmp = strdup(path);
    if (!tmp) return 0;
    for (char *p = tmp + 1; *p; p++) {
        if (*p != '/') continue;
        *p = '\0';
        if (mkdir(tmp, 0777) != 0 && errno != EEXIST) { free(tmp); return 0; }
        *p = '/';
    }
    int ok = mkdir(tmp, 0777) == 0 || errno == EEXIST;
    free(tmp);
    struct stat st;
    return ok && stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

static void print_json_string(const char *s) {
    putchar('"');
    for (; *s; s++) {
        unsigned char ch = (unsigned char)*s;
        if (ch == '"' || ch == '\\') { putchar('\\'); putchar(ch); }
        else if (ch < 0x20) printf("\\u%04x", ch);
        else putchar(ch);
    }
    putchar('"');
}

/* Termine sur une erreur : détail sur stderr, une ligne JSON sur stdout. */
static int report_error(int code) {
    fprintf(stderr, "erreur : %s\n", last_error);
    printf("{\"status\":\"error\",\"code\":%d,\"message\":", code);
    print_json_string(last_error);
    printf("}\n");
    return code;
}

static void print_usage(FILE *f, const char *prog) {
    fprintf(f,
            "Lot M01 - Socle : I/O, statistiques, conversions\n"
            "usage : %s <algo> --in <fichier.pgm|.ppm> --out <dossier> [--param nom=valeur]\n"
            "        %s --list | --help | selftest\n"
            "algorithmes :", prog, prog);
    for (size_t i = 0; i < N_ALGOS; i++) fprintf(f, " %s", ALGOS[i].id);
    fputc('\n', f);
}

/* Valide « nom=valeur » pour l'unique paramètre de l'algorithme. */
static int read_param(const Algo *algo, const char *kv, int *seen, int *value) {
    const char *eq = strchr(kv, '=');
    if (!eq) return fail(RC_ARG, "--param %s : forme nom=valeur attendue", kv);
    size_t len = (size_t)(eq - kv);
    const char *name = algo->param.name;
    if (!name || strlen(name) != len || strncmp(name, kv, len) != 0)
        return fail(RC_ARG, "paramètre inconnu pour %s : %.*s", algo->id, (int)len, kv);
    if ((*seen)++) return fail(RC_ARG, "paramètre %s fourni deux fois", name);
    return param_parse(&algo->param, eq + 1, value);
}

static int run_command(int argc, char **argv, const char **output) {
    const Algo *algo = NULL;
    for (size_t i = 0; i < N_ALGOS; i++)
        if (strcmp(ALGOS[i].id, argv[1]) == 0) algo = &ALGOS[i];
    if (!algo) return fail(RC_ARG, "algorithme inconnu : %s", argv[1]);
    *output = algo->output;

    const char *in_path = NULL, *out_dir = NULL;
    int seen = 0, value = algo->param.def;
    for (int i = 2; i < argc; i++) {
        int has_value = i + 1 < argc;
        if (strcmp(argv[i], "--in") == 0 && has_value) in_path = argv[++i];
        else if (strcmp(argv[i], "--out") == 0 && has_value) out_dir = argv[++i];
        else if (strcmp(argv[i], "--param") == 0 && has_value) {
            int rc = read_param(algo, argv[++i], &seen, &value);
            if (rc != RC_OK) return rc;
        } else return fail(RC_ARG, "argument inconnu ou incomplet : %s", argv[i]);
    }
    if (!in_path) return fail(RC_ARG, "--in manquant");
    if (!out_dir || !*out_dir) return fail(RC_ARG, "--out manquant");

    Image *in = img_read(in_path);
    if (!in) return fail(RC_IMAGE, "image d'entrée illisible : %s", in_path);
    int rc = make_dirs(out_dir) ? algo->run(in, value, out_dir)
                                : fail(RC_INTERNAL, "dossier de sortie impossible : %s", out_dir);
    img_free(in);
    return rc;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        print_usage(stderr, argv[0]);
        return report_error(fail(RC_ARG, "algorithme manquant"));
    }
    if (strcmp(argv[1], "--list") == 0) { fputs(MANIFEST_JSON, stdout); return 0; }
    if (strcmp(argv[1], "--help") == 0) { print_usage(stdout, argv[0]); return 0; }
    if (strcmp(argv[1], "selftest") == 0) return run_selftest();

    struct timespec t0, t1;
    const char *output = "";
    clock_gettime(CLOCK_MONOTONIC, &t0);
    int rc = run_command(argc, argv, &output);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    if (rc != RC_OK) return report_error(rc);

    double ms = (double)(t1.tv_sec - t0.tv_sec) * 1e3 + (double)(t1.tv_nsec - t0.tv_nsec) / 1e6;
    printf("{\"status\":\"ok\",\"outputs\":[\"%s\"],\"ms\":%.2f}\n", output, ms);
    return RC_OK;
}
