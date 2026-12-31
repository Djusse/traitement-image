/* Moyenne de N images : (1/N) * somme(I_k).
 *
 * L'image --in fait toujours partie de la moyenne. Si `refs` la cite déjà
 * (même fichier), elle n'est pas recomptée ; sinon elle est ajoutée. Les deux
 * écritures `refs=a,b,c` et `refs=b,c` avec --in a donnent donc le même N. */
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "m03.h"

static int same_file(const char *a, const char *b) {
    struct stat sa, sb;
    return stat(a, &sa) == 0 && stat(b, &sb) == 0
        && sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino;
}

static void accumulate(double *sum, const Image *im, size_t n) {
    for (size_t i = 0; i < n; i++) sum[i] += im->px[i];
}

/* Ajoute à `sum` chaque image de la liste ; compte les images dans *count et
 * signale dans *has_input si l'image d'entrée en fait partie. */
static int accumulate_list(char *list, const Ctx *ctx, double *sum, size_t n,
                           int *count, int *has_input) {
    char *path = list;
    while (path) {
        char *comma = strchr(path, ',');
        if (comma) *comma = '\0';
        if (*path == '\0')
            return fail(RC_ARG, "paramètre refs : chemin vide dans la liste");
        Image *im = NULL;
        int rc = load_same_size(path, ctx->in, &im);
        if (rc != RC_OK) return rc;
        accumulate(sum, im, n);
        img_free(im);
        (*count)++;
        if (same_file(path, ctx->in_path)) *has_input = 1;
        path = comma ? comma + 1 : NULL;
    }
    return RC_OK;
}

static int run(const Ctx *ctx, Image **out) {
    const Image *in = ctx->in;
    const size_t n = (size_t)in->w * (size_t)in->h * (size_t)in->c;
    int count = 0, has_input = 0;
    int rc = RC_OK;

    char *list = strdup(ctx->v[0].text);
    double *sum = calloc(n, sizeof *sum);
    Image *res = img_new(in->w, in->h, in->c);
    if (!list || !sum || !res) rc = fail(RC_INTERNAL, "allocation impossible");

    if (rc == RC_OK) rc = accumulate_list(list, ctx, sum, n, &count, &has_input);
    if (rc == RC_OK) {
        if (!has_input) {
            accumulate(sum, in, n);
            count++;
            fprintf(stderr, "average : --in absente de refs, ajoutée à la moyenne\n");
        }
        /* Une seule division à la fin : le résultat ne dépend pas de l'ordre. */
        for (int y = 0; y < in->h; y++)
            for (int x = 0; x < in->w; x++)
                for (int ch = 0; ch < in->c; ch++)
                    img_set(res, x, y, ch, sum[((size_t)y * in->w + x) * in->c + ch] / count);
        fprintf(stderr, "average : %d image(s)\n", count);
        *out = res;
        res = NULL;
    }
    img_free(res);
    free(sum);
    free(list);
    return rc;
}

static double mean3_px(double a, double b, const Ctx *ctx) {
    (void)ctx;
    double sum[1] = {0};
    Image *im = img_new(1, 1, 1);
    if (!im) return -1;
    const double v[3] = {a, b, 0};
    for (int k = 0; k < 3; k++) { im->px[0] = (unsigned char)v[k]; accumulate(sum, im, 1); }
    img_free(im);
    return sum[0] / 3;
}

static int selftest(void) {
    int bad = 0;
    bad += check_pixel("average(a,b,0)", mean3_px, 255, 255, NULL, 170);
    bad += check_pixel("average(a,b,0)", mean3_px, 1, 0, NULL, 0);     /* 0,33 */
    bad += check_pixel("average(a,b,0)", mean3_px, 1, 1, NULL, 1);     /* 0,67 */
    return bad;
}

const Algo ALGO_AVERAGE = {
    .id = "average",
    .nparams = 1,
    .params = {
        { .name = "refs", .type = P_IMAGE_LIST },
    },
    .run = run,
    .selftest = selftest,
};
