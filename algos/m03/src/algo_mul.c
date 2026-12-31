/* Multiplication par un ratio avec saturation : min(a * ratio, 255). */
#include "m03.h"

static double mul_px(double a, double b, const Ctx *ctx) {
    (void)b;
    return a * ctx->v[0].num;
}

static int run(const Ctx *ctx, Image **out) {
    return map_pixels(ctx, NULL, mul_px, out);
}

static int selftest(void) {
    Ctx ctx = {0};
    int bad = 0;
    ctx.v[0].num = 1.5;
    bad += check_pixel("mul(1.5)", mul_px, 100, 0, &ctx, 150);
    bad += check_pixel("mul(1.5)", mul_px, 101, 0, &ctx, 152);   /* 151,5 arrondi vers le haut */
    bad += check_pixel("mul(1.5)", mul_px, 200, 0, &ctx, 255);
    ctx.v[0].num = 0;
    bad += check_pixel("mul(0)", mul_px, 255, 0, &ctx, 0);
    ctx.v[0].num = 1;
    bad += check_pixel("mul(1)", mul_px, 77, 0, &ctx, 77);
    return bad;
}

const Algo ALGO_MUL = {
    .id = "mul",
    .nparams = 1,
    .params = {
        { .name = "ratio", .type = P_FLOAT, .def = 1.5, .min = 0, .max = 8 },
    },
    .run = run,
    .selftest = selftest,
};
