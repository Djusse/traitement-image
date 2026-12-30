/* NON logique : complément du masque obtenu par binarisation (v >= seuil -> objet). */
#include "m03.h"

static double logic_not_px(double a, double b, const Ctx *ctx) {
    const double t = ctx->v[0].num;
    (void)b;
    return a >= t ? 0.0 : 255.0;
}

static int run(const Ctx *ctx, Image **out) {
    return map_pixels(ctx, NULL, logic_not_px, out);
}

static int selftest(void) {
    Ctx ctx = {0};
    int bad = 0;
    ctx.v[0].num = 128;
    bad += check_pixel("logic_not", logic_not_px, 0, 0, &ctx, 255);
    bad += check_pixel("logic_not", logic_not_px, 255, 0, &ctx, 0);
    bad += check_pixel("logic_not", logic_not_px, 127, 0, &ctx, 255);
    bad += check_pixel("logic_not", logic_not_px, 128, 0, &ctx, 0);
    return bad;
}

const Algo ALGO_LOGIC_NOT = {
    .id = "logic_not",
    .nparams = 1,
    .params = {
        { .name = "threshold", .type = P_INT, .def = 128, .min = 0, .max = 255 },
    },
    .run = run,
    .selftest = selftest,
};
