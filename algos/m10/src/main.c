/* traitimg-m10 — Lot M10 : segmentation par seuillage et k-moyennes.
 * Contrat d'intégration : cahier des charges §3 (CLI, stdout = une ligne JSON). */
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <errno.h>
#include <unistd.h>
#include <sys/stat.h>

#include "algos.h"
#include "manifest_json.h"

/* ------------------------------------------------------------------ */
/* Dossier de sortie : équivalent de mkdir -p (sans passer par le shell) */
/* ------------------------------------------------------------------ */

static int mkdir_p(const char *path) {
    char tmp[1024];
    if (strlen(path) >= sizeof tmp) return -1;
    snprintf(tmp, sizeof tmp, "%s", path);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir(tmp, 0777) != 0 && errno != EEXIST) return -1;
            *p = '/';
        }
    }
    if (mkdir(tmp, 0777) != 0 && errno != EEXIST) return -1;
    return 0;
}

/* ------------------------------------------------------------------ */
/* Aiguillage                                                         */
/* ------------------------------------------------------------------ */

static int dispatch(const char *algo, Ctx *c, const Image *in, const ParamList *ps) {
    if (!strcmp(algo, "threshold"))          return algo_threshold(c, in, ps);
    if (!strcmp(algo, "threshold_multi"))    return algo_threshold_multi(c, in, ps);
    if (!strcmp(algo, "otsu"))               return algo_otsu(c, in, ps);
    if (!strcmp(algo, "isodata"))            return algo_isodata(c, in, ps);
    if (!strcmp(algo, "threshold_optimal"))  return algo_threshold_optimal(c, in, ps);
    if (!strcmp(algo, "threshold_adaptive")) return algo_threshold_adaptive(c, in, ps);
    if (!strcmp(algo, "kmeans"))             return algo_kmeans(c, in, ps);
    return fail(2, "unknown algorithm: %s", algo);
}

/* ------------------------------------------------------------------ */
/* Selftest                                                           */
/* ------------------------------------------------------------------ */

static int g_checks = 0, g_failed = 0;

static void check(int cond, const char *what) {
    g_checks++;
    if (!cond) { g_failed++; fprintf(stderr, "selftest FAIL: %s\n", what); }
}

static void selftest_roundtrip(void) {
    for (int c = 1; c <= 3; c += 2) {
        Image *a = img_new(7, 5, c);
        check(a != NULL, "img_new");
        if (!a) return;
        for (size_t i = 0; i < (size_t)7 * 5 * c; i++) a->px[i] = (unsigned char)(i * 7 + 3);
        char path[] = "/tmp/traitimg-m10-XXXXXX";
        int fd = mkstemp(path);
        if (fd < 0) { check(0, "mkstemp"); img_free(a); return; }
        close(fd);
        check(img_write(path, a), "img_write");
        Image *b = img_read(path);
        check(b != NULL, "img_read");
        if (b) {
            check(b->w == 7 && b->h == 5 && b->c == c, "dimensions apres relecture");
            check(memcmp(a->px, b->px, (size_t)7 * 5 * c) == 0, "pixels apres relecture");
            img_free(b);
        }
        remove(path);
        img_free(a);
    }
}

static void selftest_threshold(void) {
    /* histogramme bimodal : 100 pixels a 50, 100 pixels a 200 */
    long long h[256] = {0};
    h[50] = 100; h[200] = 100;
    double sw;
    int t = otsu_threshold(h, &sw);
    check(t == 51, "otsu : plus petit T separant les deux modes (attendu 51)");
    check(fabs(sw) < 1e-9, "otsu : variance intra-classes nulle sur deux valeurs");
    int it;
    double ti = isodata_threshold(h, 100, &it);
    check(fabs(ti - 125.0) < 1e-9, "isodata : point milieu des deux modes (125)");
    OptimalFit f;
    check(optimal_threshold(h, &f) == 0, "optimal : execution");
    check(f.T > 50 && f.T <= 200, "optimal : seuil entre les deux modes");
    long long k[256] = {0};
    k[77] = 40;
    check(otsu_threshold(k, &sw) == 0, "otsu : image constante -> 0");
    Image *g = img_new(2, 1, 1);
    g->px[0] = 99; g->px[1] = 100;
    Image *b = binarize(g, 100);
    check(b && b->px[0] == 0 && b->px[1] == 255, "binarize : >= T -> 255");
    img_free(g); img_free(b);
}

static void selftest_kmeans(void) {
    unsigned char data[40];
    for (int i = 0; i < 20; i++) { data[i] = (unsigned char)(10 + i % 3); data[20 + i] = (unsigned char)(200 + i % 3); }
    double centers[16][3]; int labels[40], it, conv;
    int rc = kmeans_cluster(data, 40, 1, 2, 100, 1234, centers, labels, &it, &conv);
    check(rc == 0 && conv, "kmeans : convergence");
    double lo = fmin(centers[0][0], centers[1][0]), hi = fmax(centers[0][0], centers[1][0]);
    check(lo > 9 && lo < 13 && hi > 199 && hi < 203, "kmeans : deux centres attendus");
    int ok = 1;
    for (int i = 1; i < 20; i++) if (labels[i] != labels[0] || labels[20 + i] != labels[20]) ok = 0;
    check(ok && labels[0] != labels[20], "kmeans : partition correcte");
    /* determinisme */
    double c2[16][3]; int l2[40], it2, conv2;
    kmeans_cluster(data, 40, 1, 2, 100, 1234, c2, l2, &it2, &conv2);
    check(memcmp(labels, l2, sizeof labels) == 0 && it == it2, "kmeans : deterministe");
    /* RNG de reference : premiere valeur xorshift32 pour la graine 1234 */
    Rng r; rng_init(&r, 1234);
    check(rng_next(&r) == 332584831u, "rng : premier tirage xorshift32 de la graine 1234");
}

static int run_selftest(void) {
    selftest_roundtrip();
    selftest_threshold();
    selftest_kmeans();
    fprintf(stderr, "selftest m10 : %d verifications, %d echec(s)\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}

/* ------------------------------------------------------------------ */
/* Sortie stdout : une seule ligne JSON                               */
/* ------------------------------------------------------------------ */

static void print_error_json(int code, const char *msg) {
    printf("{\"status\":\"error\",\"code\":%d,\"message\":\"", code);
    for (const char *p = msg; *p; p++) {
        unsigned char ch = (unsigned char)*p;
        if (ch == '"' || ch == '\\') printf("\\%c", ch);
        else if (ch < 0x20) printf(" ");
        else putchar(ch);
    }
    printf("\"}\n");
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <algo> --in <file> --out <dir> [--param k=v]...\n", argv[0]);
        fprintf(stderr, "       %s --list | --help | selftest\n", argv[0]);
        print_error_json(2, "missing algorithm");
        return 2;
    }
    if (!strcmp(argv[1], "--list")) { fputs(MANIFEST_JSON, stdout); return 0; }
    if (!strcmp(argv[1], "--help")) {
        printf("traitimg-m10 : segmentation par seuillage et k-moyennes (lot M10)\n"
               "usage : %s <algo> --in <image.pgm|.ppm> --out <dossier> [--param nom=valeur]...\n"
               "algos : threshold threshold_multi otsu isodata threshold_optimal threshold_adaptive kmeans\n"
               "Voir --list (manifest.json) pour les parametres de chaque algorithme.\n", argv[0]);
        return 0;
    }
    if (!strcmp(argv[1], "selftest")) return run_selftest();

    const char *algo = argv[1];
    const char *in_path = NULL, *out_dir = NULL;
    static ParamList ps;                    /* statique : ~70 Ko, hors de la pile */
    ps.n = 0;

    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--in") && i + 1 < argc) {
            in_path = argv[++i];
        } else if (!strcmp(argv[i], "--out") && i + 1 < argc) {
            out_dir = argv[++i];
        } else if (!strcmp(argv[i], "--param") && i + 1 < argc) {
            char *kv = argv[++i];
            char *eq = strchr(kv, '=');
            if (!eq || eq == kv || ps.n >= MAX_PARAMS) {
                int rc = fail(2, "bad --param: %s", kv);
                print_error_json(rc, last_error());
                return rc;
            }
            size_t klen = (size_t)(eq - kv);
            if (klen >= sizeof ps.items[0].name || strlen(eq + 1) >= sizeof ps.items[0].value) {
                int rc = fail(2, "param too long: %.40s", kv);
                print_error_json(rc, last_error());
                return rc;
            }
            memcpy(ps.items[ps.n].name, kv, klen);
            ps.items[ps.n].name[klen] = '\0';
            snprintf(ps.items[ps.n].value, sizeof ps.items[0].value, "%s", eq + 1);
            ps.n++;
        } else {
            int rc = fail(2, "unknown argument: %s", argv[i]);
            print_error_json(rc, last_error());
            return rc;
        }
    }
    if (!out_dir) { int rc = fail(2, "missing --out"); print_error_json(rc, last_error()); return rc; }
    if (!in_path) { int rc = fail(2, "missing --in");  print_error_json(rc, last_error()); return rc; }

    clock_t t0 = clock();

    /* Les paramètres sont validés avant toute écriture ; l'image avant le calcul. */
    Image *in = img_read(in_path);
    if (!in) {
        int rc = fail(3, "cannot read %s", in_path);
        print_error_json(rc, last_error());
        return rc;
    }
    if (mkdir_p(out_dir) != 0) {
        int rc = fail(5, "cannot create output directory %s", out_dir);
        print_error_json(rc, last_error());
        img_free(in);
        return rc;
    }

    static Ctx ctx;
    ctx.out_dir = out_dir;
    ctx.n_outputs = 0;
    int rc = dispatch(algo, &ctx, in, &ps);
    img_free(in);

    if (rc != 0) {
        print_error_json(rc, last_error());
        return rc;
    }
    double ms = 1000.0 * (double)(clock() - t0) / CLOCKS_PER_SEC;
    printf("{\"status\":\"ok\",\"outputs\":[");
    for (int i = 0; i < ctx.n_outputs; i++) printf("%s\"%s\"", i ? "," : "", ctx.outputs[i]);
    printf("],\"ms\":%.1f}\n", ms);
    return 0;
}
