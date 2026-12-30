/* ET logique après binarisation (v >= seuil -> objet) : intersection de masques. */
#include "m03.h"

static double logic_and_px(double a, double b, const Ctx *ctx) {
    const double t = ctx->v[1].num;
    return (a >= t && b >= t) ? 255.0 : 0.0;
}

static int run(const Ctx *ctx, Image **out) {
    return map_with_ref(ctx, logic_and_px, out);
}

static int selftest(void) {
    Ctx ctx = {0};
    int bad = 0;
    ctx.v[1].num = 128;
    bad += check_pixel("logic_and", logic_and_px, 0, 0, &ctx, 0);
    bad += check_pixel("logic_and", logic_and_px, 0, 255, &ctx, 0);
    bad += check_pixel("logic_and", logic_and_px, 255, 0, &ctx, 0);
    bad += check_pixel("logic_and", logic_and_px, 255, 255, &ctx, 255);
    bad += check_pixel("logic_and", logic_and_px, 128, 128, &ctx, 255);
    bad += check_pixel("logic_and", logic_and_px, 127, 255, &ctx, 0);
    return bad;
}

const Algo ALGO_LOGIC_AND = {
    .id = "logic_and",
    .nparams = 2,
    .params = {
        { .name = "ref", .type = P_IMAGE },
        { .name = "threshold", .type = P_INT, .def = 128, .min = 0, .max = 255 },
    },
    .run = run,
    .selftest = selftest,
};
