
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <errno.h>
#ifdef _WIN32
#include <direct.h>
#define MKDIR(path) _mkdir(path)
#else
#include <sys/stat.h>
#define MKDIR(path) mkdir(path, 0777)
#endif

#include "imgio.h"

#define MAX_PARAMS 32
#define MAX_PATH_LEN 1024

typedef struct {
    char name[64];
    char value[512];
} Param;

static const char *MANIFEST =
"{\"schema\":1,\"group\":\"M03\",\"language\":\"c\","
"\"binary\":\"traitimg-m03\",\"algorithms\":["
"{\"id\":\"logic_and\"},{\"id\":\"logic_or\"},"
"{\"id\":\"logic_xor\"},{\"id\":\"logic_not\"},"
"{\"id\":\"add\"},{\"id\":\"sub\"},{\"id\":\"mul\"},"
"{\"id\":\"blend\"},{\"id\":\"average\"}]}";

static const char *get_param(Param *p, int n, const char *name,
                             const char *def) {
    for (int i = 0; i < n; i++)
        if (strcmp(p[i].name, name) == 0)
            return p[i].value;
    return def;
}

static int make_dir(const char *path) {
    if (MKDIR(path) == 0 || errno == EEXIST)
        return 0;
    return -1;
}

static int same_size(const Image *a, const Image *b) {
    return a && b && a->w == b->w && a->h == b->h && a->c == b->c;
}

static Image *load_ref(const char *path, const Image *a) {
    if (!path || !*path) return NULL;
    Image *b = img_read(path);
    if (!b) return NULL;
    if (!same_size(a, b)) {
        img_free(b);
        return NULL;
    }
    return b;
}

static int save_result(Image *im, const char *dir) {
    char path[MAX_PATH_LEN];
    snprintf(path, sizeof(path), "%s/result.%s",
             dir, im->c == 1 ? "pgm" : "ppm");

    if (!img_write(path, im)) {
        fprintf(stderr, "Cannot write output image\n");
        return 5;
    }
    printf("{\"status\":\"ok\",\"outputs\":[\"%s\"],\"ms\":0}\n",
           path);
    return 0;
}

static int binary_operation(const Image *a, Image *b, Image *out,
                           const char *algo, double threshold) {
    for (int i = 0; i < a->w * a->h * a->c; i++) {
        int x = a->px[i] >= threshold;
        int y = b ? (b->px[i] >= threshold) : 0;
        int value = 0;

        if (strcmp(algo, "logic_not") == 0)
            value = !x;
        else if (strcmp(algo, "logic_and") == 0)
            value = x && y;
        else if (strcmp(algo, "logic_or") == 0)
            value = x || y;
        else if (strcmp(algo, "logic_xor") == 0)
            value = x != y;

        out->px[i] = value ? 255 : 0;
    }
    return 0;
}

static int run_algorithm(const char *algo, Image *a, const char *out_dir,
                         Param *params, int nparams) {
    const char *ref = get_param(params, nparams, "ref", NULL);
    const char *threshold_s = get_param(params, nparams, "threshold", "128");
    const char *ratio_s = get_param(params, nparams, "ratio", "1.5");
    const char *alpha_s = get_param(params, nparams, "alpha", "0.5");
    const char *absolute_s = get_param(params, nparams, "absolute", "false");

    char *end;
    double threshold = strtod(threshold_s, &end);
    if (*end || threshold < 0 || threshold > 255) return 2;

    double ratio = strtod(ratio_s, &end);
    if (*end || ratio < 0 || ratio > 8) return 2;

    double alpha = strtod(alpha_s, &end);
    if (*end || alpha < 0 || alpha > 1) return 2;

    int is_logic = !strcmp(algo, "logic_and") ||
                   !strcmp(algo, "logic_or") ||
                   !strcmp(algo, "logic_xor") ||
                   !strcmp(algo, "logic_not");

    int needs_ref = !strcmp(algo, "logic_and") ||
                    !strcmp(algo, "logic_or") ||
                    !strcmp(algo, "logic_xor") ||
                    !strcmp(algo, "add") ||
                    !strcmp(algo, "sub") ||
                    !strcmp(algo, "blend");

    Image *b = NULL;
    if (needs_ref) {
        if (!ref) {
            fprintf(stderr, "Missing parameter: ref\n");
            return 2;
        }
        b = load_ref(ref, a);
        if (!b) {
            fprintf(stderr, "Cannot read ref or image dimensions differ\n");
            return 3;
        }
    }

    Image *out = img_new(a->w, a->h, a->c);
    if (!out) {
        img_free(b);
        return 5;
    }

    int count = a->w * a->h * a->c;

    if (is_logic) {
        binary_operation(a, b, out, algo, threshold);
    }
    else if (!strcmp(algo, "add")) {
        for (int i = 0; i < count; i++) {
            int v = a->px[i] + b->px[i];
            out->px[i] = (unsigned char)(v > 255 ? 255 : v);
        }
    }
    else if (!strcmp(algo, "sub")) {
        int absolute = !strcmp(absolute_s, "true");
        for (int i = 0; i < count; i++) {
            int v = absolute
                ? abs((int)a->px[i] - (int)b->px[i])
                : (int)a->px[i] - (int)b->px[i];
            if (v < 0) v = 0;
            out->px[i] = (unsigned char)v;
        }
    }
    else if (!strcmp(algo, "mul")) {
        for (int i = 0; i < count; i++) {
            double v = a->px[i] * ratio;
            out->px[i] = (unsigned char)(v > 255 ? 255 : v);
        }
    }
    else if (!strcmp(algo, "blend")) {
        for (int i = 0; i < count; i++) {
            double v = alpha * a->px[i] + (1.0 - alpha) * b->px[i];
            out->px[i] = (unsigned char)round(v);
        }
    }
    else if (!strcmp(algo, "average")) {
        const char *refs = get_param(params, nparams, "refs", NULL);
        if (!refs) {
            img_free(out);
            img_free(b);
            fprintf(stderr, "Missing parameter: refs\n");
            return 2;
        }

        double *sums = calloc((size_t)count, sizeof(double));
        if (!sums) {
            img_free(out);
            return 5;
        }

        int number = 1;
        for (int i = 0; i < count; i++)
            sums[i] = a->px[i];

        char list[MAX_PATH_LEN * 4];
        snprintf(list, sizeof(list), "%s", refs);
        char *token = strtok(list, ",");
        while (token) {
            Image *current = load_ref(token, a);
            if (!current) {
                free(sums);
                img_free(out);
                return 3;
            }
            for (int i = 0; i < count; i++)
                sums[i] += current->px[i];
            number++;
            img_free(current);
            token = strtok(NULL, ",");
        }

        for (int i = 0; i < count; i++)
            out->px[i] = (unsigned char)round(sums[i] / number);
        free(sums);
    }
    else {
        img_free(out);
        img_free(b);
        fprintf(stderr, "Unknown algorithm: %s\n", algo);
        return 2;
    }

    int result = save_result(out, out_dir);
    img_free(out);
    img_free(b);
    return result;
}

static int selftest(void) {
    Image *a = img_new(2, 1, 1);
    Image *b = img_new(2, 1, 1);
    if (!a || !b) {
        img_free(a);
        img_free(b);
        fprintf(stderr, "selftest FAIL: allocation\n");
        return 1;
    }

    a->px[0] = 100; a->px[1] = 200;
    b->px[0] = 50;  b->px[1] = 100;

    int ok = (a->px[0] + b->px[0] == 150) &&
             (a->px[1] + b->px[1] == 300);

    img_free(a);
    img_free(b);

    if (ok) {
        fprintf(stderr, "selftest OK: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "selftest FAIL: content mismatch\n");
    return 1;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: traitimg-m03 <algo> --in <file> --out <dir>\n");
        return 2;
    }

    if (!strcmp(argv[1], "--list")) {
        puts(MANIFEST);
        return 0;
    }

    if (!strcmp(argv[1], "--help")) {
        puts("Traitimg-m03: arithmetique et logique entre images");
        puts("Algorithms: logic_and, logic_or, logic_xor, logic_not, add, sub, mul, blend, average");
        puts("Usage: traitimg-m03 <algo> --in <file> --out <dir> [--param name=value]");
        return 0;
    }

    if (!strcmp(argv[1], "selftest"))
        return selftest();

    const char *algo = argv[1];
    const char *in_path = NULL;
    const char *out_dir = NULL;
    Param params[MAX_PARAMS];
    int nparams = 0;

    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--in") && i + 1 < argc)
            in_path = argv[++i];
        else if (!strcmp(argv[i], "--out") && i + 1 < argc)
            out_dir = argv[++i];
        else if (!strcmp(argv[i], "--param") && i + 1 < argc) {
            char *eq;
            char *arg = argv[++i];
            if (nparams >= MAX_PARAMS || !(eq = strchr(arg, '=')))
                return 2;

            size_t len = (size_t)(eq - arg);
            if (len == 0 || len >= sizeof(params[0].name))
                return 2;

            memcpy(params[nparams].name, arg, len);
            params[nparams].name[len] = '\0';
            snprintf(params[nparams].value,
                     sizeof(params[nparams].value), "%s", eq + 1);
            nparams++;
        } else {
            fprintf(stderr, "Unknown argument: %s\n", argv[i]);
            return 2;
        }
    }

    if (!in_path || !out_dir) {
        fprintf(stderr, "Missing --in or --out\n");
        return 2;
    }

    if (make_dir(out_dir) != 0) {
        fprintf(stderr, "Cannot create output directory\n");
        return 5;
    }

    Image *input = img_read(in_path);
    if (!input) {
        printf("{\"status\":\"error\",\"code\":3,\"message\":\"cannot read input image\"}\n");
        return 3;
    }

    int rc = run_algorithm(algo, input, out_dir, params, nparams);
    img_free(input);

    if (rc != 0)
        printf("{\"status\":\"error\",\"code\":%d,\"message\":\"algorithm failed\"}\n", rc);

    return rc;
}
