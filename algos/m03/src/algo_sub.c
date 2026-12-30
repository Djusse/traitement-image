/* Soustraction saturée max(a - b, 0), ou |a - b| si absolute=true. */
#include "m03.h"

#include <math.h>

static double sub_px(double a, double b, const Ctx *ctx) {
    double d = a - b;
    /* Les valeurs négatives sont ramenées à 0 par img_set. */
    return ctx->v[1].num != 0.0 ? fabs(d) : d;
}

static int run(const Ctx *ctx, Image **out) {
    return map_with_ref(ctx, sub_px, out);
}

static int selftest(void) {
    Ctx ctx = {0};
    int bad = 0;
    bad += check_pixel("sub", sub_px, 200, 50, &ctx, 150);
    bad += check_pixel("sub", sub_px, 50, 200, &ctx, 0);
    bad += check_pixel("sub", sub_px, 0, 1, &ctx, 0);
    ctx.v[1].num = 1;
    bad += check_pixel("sub(absolute)", sub_px, 200, 50, &ctx, 150);
    bad += check_pixel("sub(absolute)", sub_px, 50, 200, &ctx, 150);
    bad += check_pixel("sub(absolute)", sub_px, 0, 255, &ctx, 255);
    return bad;
}

const Algo ALGO_SUB = {
    .id = "sub",
    .nparams = 2,
    .params = {
        { .name = "ref", .type = P_IMAGE },
        { .name = "absolute", .type = P_BOOL, .def = 0 },
    },
    .run = run,
    .selftest = selftest,
};
