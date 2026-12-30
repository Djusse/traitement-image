/* OU exclusif après binarisation (v >= seuil -> objet) : objet dans un seul masque. */
#include "m03.h"

static double logic_xor_px(double a, double b, const Ctx *ctx) {
    const double t = ctx->v[1].num;
    return ((a >= t) != (b >= t)) ? 255.0 : 0.0;
}

static int run(const Ctx *ctx, Image **out) {
    return map_with_ref(ctx, logic_xor_px, out);
}

static int selftest(void) {
    Ctx ctx = {0};
    int bad = 0;
    ctx.v[1].num = 128;
    bad += check_pixel("logic_xor", logic_xor_px, 0, 0, &ctx, 0);
    bad += check_pixel("logic_xor", logic_xor_px, 0, 255, &ctx, 255);
    bad += check_pixel("logic_xor", logic_xor_px, 255, 0, &ctx, 255);
    bad += check_pixel("logic_xor", logic_xor_px, 255, 255, &ctx, 0);
    bad += check_pixel("logic_xor", logic_xor_px, 128, 200, &ctx, 0);
    bad += check_pixel("logic_xor", logic_xor_px, 127, 128, &ctx, 255);
    return bad;
}

const Algo ALGO_LOGIC_XOR = {
    .id = "logic_xor",
    .nparams = 2,
    .params = {
        { .name = "ref", .type = P_IMAGE },
        { .name = "threshold", .type = P_INT, .def = 128, .min = 0, .max = 255 },
    },
    .run = run,
    .selftest = selftest,
};
