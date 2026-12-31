/* Mélange pondéré : alpha * a + (1 - alpha) * b. */
#include "m03.h"

static double blend_px(double a, double b, const Ctx *ctx) {
    const double alpha = ctx->v[1].num;
    return alpha * a + (1.0 - alpha) * b;
}

static int run(const Ctx *ctx, Image **out) {
    return map_with_ref(ctx, blend_px, out);
}

static int selftest(void) {
    Ctx ctx = {0};
    int bad = 0;
    ctx.v[1].num = 0.5;
    bad += check_pixel("blend(0.5)", blend_px, 100, 200, &ctx, 150);
    bad += check_pixel("blend(0.5)", blend_px, 100, 201, &ctx, 151);   /* 150,5 */
    ctx.v[1].num = 1;
    bad += check_pixel("blend(1)", blend_px, 100, 200, &ctx, 100);
    ctx.v[1].num = 0;
    bad += check_pixel("blend(0)", blend_px, 100, 200, &ctx, 200);
    ctx.v[1].num = 0.25;
    bad += check_pixel("blend(0.25)", blend_px, 0, 200, &ctx, 150);
    return bad;
}

const Algo ALGO_BLEND = {
    .id = "blend",
    .nparams = 2,
    .params = {
        { .name = "ref", .type = P_IMAGE },
        { .name = "alpha", .type = P_FLOAT, .def = 0.5, .min = 0, .max = 1 },
    },
    .run = run,
    .selftest = selftest,
};
