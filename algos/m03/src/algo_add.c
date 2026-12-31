/* Addition saturée : min(a + b, 255). La saturation est faite par img_set. */
#include "m03.h"

static double add_px(double a, double b, const Ctx *ctx) {
    (void)ctx;
    return a + b;
}

static int run(const Ctx *ctx, Image **out) {
    return map_with_ref(ctx, add_px, out);
}

static int selftest(void) {
    int bad = 0;
    bad += check_pixel("add", add_px, 10, 20, NULL, 30);
    bad += check_pixel("add", add_px, 200, 55, NULL, 255);
    bad += check_pixel("add", add_px, 200, 100, NULL, 255);
    bad += check_pixel("add", add_px, 255, 255, NULL, 255);
    return bad;
}

const Algo ALGO_ADD = {
    .id = "add",
    .nparams = 1,
    .params = {
        { .name = "ref", .type = P_IMAGE },
    },
    .run = run,
    .selftest = selftest,
};
