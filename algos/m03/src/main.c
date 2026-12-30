/* Lot M03 — Arithmétique et logique entre images.
 * Ligne de commande, aiguillage et selftest (contrat §3). */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "m03.h"
#include "manifest_gen.h"

extern const Algo ALGO_LOGIC_AND;
extern const Algo ALGO_LOGIC_OR;
extern const Algo ALGO_LOGIC_XOR;
extern const Algo ALGO_LOGIC_NOT;
extern const Algo ALGO_ADD;
extern const Algo ALGO_SUB;
extern const Algo ALGO_MUL;
extern const Algo ALGO_BLEND;
extern const Algo ALGO_AVERAGE;

static const Algo *const ALGOS[] = {
    &ALGO_LOGIC_AND,
    &ALGO_LOGIC_OR,
    &ALGO_LOGIC_XOR,
    &ALGO_LOGIC_NOT,
    &ALGO_ADD,
    &ALGO_SUB,
    &ALGO_MUL,
    &ALGO_BLEND,
    &ALGO_AVERAGE,
};
#define N_ALGOS (sizeof ALGOS / sizeof ALGOS[0])

/* ------------------------------------------------------------- sortie JSON */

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
    fprintf(stderr, "erreur : %s\n", fail_message());
    printf("{\"status\":\"error\",\"code\":%d,\"message\":", code);
    print_json_string(fail_message());
    printf("}\n");
    return code;
}

/* --------------------------------------------------------------- fichiers */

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

static int write_result(const Image *im, const char *dir, const char *name) {
    size_t len = strlen(dir) + strlen(name) + 2;
    char *path = malloc(len);
    if (!path) return fail(RC_INTERNAL, "allocation impossible");
    snprintf(path, len, "%s/%s", dir, name);
    int rc = img_write(path, im) ? RC_OK
                                 : fail(RC_INTERNAL, "écriture impossible : %s", path);
    free(path);
    return rc;
}

/* --------------------------------------------------------------- selftest */

/* Écrit puis relit une image et compare dimensions et pixels. */
static int selftest_roundtrip(const char *dir, int w, int h, int c) {
    char path[512];
    snprintf(path, sizeof path, "%s/roundtrip.pnm", dir);
    Image *a = img_new(w, h, c), *b = NULL;
    int ok = 0;
    if (a) {
        size_t n = (size_t)w * (size_t)h * (size_t)c;
        for (size_t i = 0; i < n; i++) a->px[i] = (unsigned char)((i * 37 + 1) & 0xFF);
        if (img_write(path, a) && (b = img_read(path)) != NULL)
            ok = b->w == w && b->h == h && b->c == c && memcmp(a->px, b->px, n) == 0;
    }
    remove(path);
    img_free(a);
    img_free(b);
    fprintf(stderr, "%s aller-retour %dx%d, %d canal(aux)\n", ok ? "ok  " : "FAIL", w, h, c);
    return ok ? 0 : 1;
}

static int run_selftest(void) {
    const char *base = getenv("TMPDIR");
    char dir[256];
    int n = snprintf(dir, sizeof dir, "%s/traitimg-m03-XXXXXX", base && *base ? base : "/tmp");
    int failures = 0;

    if (n < 0 || (size_t)n >= sizeof dir || !mkdtemp(dir)) {
        fprintf(stderr, "FAIL dossier temporaire impossible\n");
        failures++;
    } else {
        failures += selftest_roundtrip(dir, 17, 9, 1);
        failures += selftest_roundtrip(dir, 8, 5, 3);
        rmdir(dir);
    }
    for (size_t i = 0; i < N_ALGOS; i++) {
        int bad = ALGOS[i]->selftest();
        fprintf(stderr, "%s %s\n", bad ? "FAIL" : "ok  ", ALGOS[i]->id);
        failures += bad;
    }
    fprintf(stderr, "selftest : %s (%d échec(s))\n", failures ? "ÉCHEC" : "OK", failures);
    return failures ? 1 : 0;
}

/* --------------------------------------------------------- ligne de commande */

static void print_usage(FILE *f, const char *prog) {
    fprintf(f,
            "Lot M03 - Arithmétique et logique entre images\n"
            "usage : %s <algo> --in <fichier.pgm|.ppm> --out <dossier> [--param nom=valeur]...\n"
            "        %s --list | --help | selftest\n"
            "algorithmes :", prog, prog);
    for (size_t i = 0; i < N_ALGOS; i++) fprintf(f, " %s", ALGOS[i]->id);
    fputc('\n', f);
}

static const Algo *find_algo(const char *id) {
    for (size_t i = 0; i < N_ALGOS; i++)
        if (strcmp(ALGOS[i]->id, id) == 0) return ALGOS[i];
    return NULL;
}

/* Range « nom=valeur » dans raw[] selon le schéma de l'algorithme. */
static int store_param(const Algo *algo, const char *kv, const char **raw) {
    const char *eq = strchr(kv, '=');
    if (!eq) return fail(RC_ARG, "--param %s : forme nom=valeur attendue", kv);
    size_t len = (size_t)(eq - kv);
    for (int i = 0; i < algo->nparams; i++) {
        if (strlen(algo->params[i].name) == len
            && strncmp(algo->params[i].name, kv, len) == 0) {
            if (raw[i]) return fail(RC_ARG, "paramètre %s fourni deux fois", algo->params[i].name);
            raw[i] = eq + 1;
            return RC_OK;
        }
    }
    return fail(RC_ARG, "paramètre inconnu pour %s : %.*s", algo->id, (int)len, kv);
}

static int resolve_params(const Algo *algo, const char **raw, Ctx *ctx) {
    for (int i = 0; i < algo->nparams; i++) {
        const ParamSpec *spec = &algo->params[i];
        if (raw[i]) {
            int rc = param_parse(spec, raw[i], &ctx->v[i]);
            if (rc != RC_OK) return rc;
        } else if (spec->type == P_IMAGE || spec->type == P_IMAGE_LIST) {
            return fail(RC_ARG, "paramètre obligatoire manquant : %s", spec->name);
        } else {
            ctx->v[i].num = spec->def;
        }
    }
    return RC_OK;
}

static int run_command(int argc, char **argv, const char **out_name) {
    const char *in_path = NULL, *out_dir = NULL;
    const char *raw[MAX_PARAMS] = {0};
    const Algo *algo = find_algo(argv[1]);
    if (!algo) return fail(RC_ARG, "algorithme inconnu : %s", argv[1]);

    for (int i = 2; i < argc; i++) {
        int has_value = i + 1 < argc;
        if (strcmp(argv[i], "--in") == 0 && has_value) in_path = argv[++i];
        else if (strcmp(argv[i], "--out") == 0 && has_value) out_dir = argv[++i];
        else if (strcmp(argv[i], "--param") == 0 && has_value) {
            int rc = store_param(algo, argv[++i], raw);
            if (rc != RC_OK) return rc;
        } else return fail(RC_ARG, "argument inconnu ou incomplet : %s", argv[i]);
    }
    if (!in_path) return fail(RC_ARG, "--in manquant");
    if (!out_dir || !*out_dir) return fail(RC_ARG, "--out manquant");

    Ctx ctx = {0};
    int rc = resolve_params(algo, raw, &ctx);
    if (rc != RC_OK) return rc;

    Image *in = img_read(in_path);
    if (!in) return fail(RC_IMAGE, "image d'entrée illisible : %s", in_path);
    ctx.in = in;
    ctx.in_path = in_path;

    Image *res = NULL;
    rc = algo->run(&ctx, &res);
    if (rc == RC_OK) {
        /* Gris -> PGM, couleur -> PPM : l'extension suit le contenu (§3.3). */
        *out_name = res->c == 1 ? "result.pgm" : "result.ppm";
        rc = make_dirs(out_dir) ? write_result(res, out_dir, *out_name)
                                : fail(RC_INTERNAL, "dossier de sortie impossible : %s", out_dir);
    }
    img_free(res);
    img_free(in);
    return rc;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        print_usage(stderr, argv[0]);
        fail(RC_ARG, "algorithme manquant");
        return report_error(RC_ARG);
    }
    if (strcmp(argv[1], "--list") == 0) { fputs(MANIFEST_JSON, stdout); return 0; }
    if (strcmp(argv[1], "--help") == 0) { print_usage(stdout, argv[0]); return 0; }
    if (strcmp(argv[1], "selftest") == 0) return run_selftest();

    struct timespec t0, t1;
    const char *out_name = "";
    clock_gettime(CLOCK_MONOTONIC, &t0);
    int rc = run_command(argc, argv, &out_name);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    if (rc != RC_OK) return report_error(rc);

    double ms = (double)(t1.tv_sec - t0.tv_sec) * 1e3 + (double)(t1.tv_nsec - t0.tv_nsec) / 1e6;
    printf("{\"status\":\"ok\",\"outputs\":[\"%s\"],\"ms\":%.2f}\n", out_name, ms);
    return RC_OK;
}
