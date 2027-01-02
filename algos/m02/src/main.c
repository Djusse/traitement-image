/* main.c — point d'entrée de traitimg-m02 (lot M02 : transformations
 * ponctuelles et histogramme).
 *
 *   traitimg-m02 <algo_id> --in <image> --out <dossier> [--param nom=valeur]...
 *   traitimg-m02 --list | --help | selftest
 *
 * Contrat (§3 du cahier des charges) :
 *   - stdout ne reçoit QU'UNE ligne JSON (ok ou erreur) ;
 *   - tout le reste (diagnostics) part sur stderr ;
 *   - codes retour 0 / 2 / 3 / 4 / 5.
 */
#define _POSIX_C_SOURCE 200809L  /* mkdtemp, clock_gettime */

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "m02.h"
#include "manifest_gen.h"   /* MANIFEST_JSON, généré par build.sh depuis manifest.json */

/* ------------------------------------------------------------------ */
/* Registre des algorithmes : ajouter une ligne par nouvel algorithme  */
/* ------------------------------------------------------------------ */

static const Algo *const ALGOS[] = {
    &ALGO_INVERT,
    &ALGO_GAMMA,
    &ALGO_CONTRAST_LINEAR,
    &ALGO_CONTRAST_SATURATE,
    &ALGO_CONTRAST_PIECEWISE,
    &ALGO_EQUALIZE_GLOBAL,
    &ALGO_EQUALIZE_LOCAL,
    &ALGO_HIST_MATCH,
    &ALGO_LUT_DEMO,
    &ALGO_STRETCH_AUTO,
};
#define N_ALGOS ((int)(sizeof ALGOS / sizeof ALGOS[0]))

static const Algo *find_algo(const char *id) {
    for (int i = 0; i < N_ALGOS; i++)
        if (strcmp(ALGOS[i]->id, id) == 0) return ALGOS[i];
    return NULL;
}

/* ------------------------------------------------------------------ */
/* Sortie JSON sur stdout                                              */
/* ------------------------------------------------------------------ */

static void json_string(FILE *f, const char *s) {
    fputc('"', f);
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') { fputc('\\', f); fputc(c, f); }
        else if (c == '\n') fputs("\\n", f);
        else if (c == '\t') fputs("\\t", f);
        else if (c < 0x20)  fprintf(f, "\\u%04x", c);
        else fputc(c, f);
    }
    fputc('"', f);
}

static int report_error(int code, const char *message) {
    fprintf(stderr, "traitimg-m02: %s\n", message);
    printf("{\"status\":\"error\",\"code\":%d,\"message\":", code);
    json_string(stdout, message);
    printf("}\n");
    return code;
}

static void report_ok(const Ctx *ctx, double ms) {
    printf("{\"status\":\"ok\",\"outputs\":[");
    for (int i = 0; i < ctx->n_outputs; i++) {
        if (i) putchar(',');
        json_string(stdout, ctx->outputs[i]);
    }
    printf("],\"ms\":%.1f}\n", ms);
}

/* ------------------------------------------------------------------ */
/* Utilitaires                                                         */
/* ------------------------------------------------------------------ */

static double now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

/* Équivalent de `mkdir -p`, sans passer par system(). 0 si succès. */
static int mkdir_p(const char *path) {
    char buf[4096];
    size_t len = strlen(path);
    if (len == 0 || len >= sizeof buf) return -1;
    memcpy(buf, path, len + 1);
    for (char *p = buf + 1; *p; p++) {
        if (*p != '/') continue;
        *p = '\0';
        if (mkdir(buf, 0755) != 0 && errno != EEXIST) return -1;
        *p = '/';
    }
    if (mkdir(buf, 0755) != 0 && errno != EEXIST) return -1;
    struct stat st;
    return (stat(buf, &st) == 0 && S_ISDIR(st.st_mode)) ? 0 : -1;
}

static void usage(FILE *f) {
    fprintf(f,
        "traitimg-m02 : transformations ponctuelles et histogramme (lot M02)\n"
        "\n"
        "usage : traitimg-m02 <algo> --in <image.pgm|.ppm> --out <dossier> [--param nom=valeur]...\n"
        "        traitimg-m02 --list     affiche manifest.json\n"
        "        traitimg-m02 --help     affiche cette aide\n"
        "        traitimg-m02 selftest   exécute les tests internes\n"
        "\n"
        "algorithmes :");
    for (int i = 0; i < N_ALGOS; i++) fprintf(f, " %s", ALGOS[i]->id);
    fprintf(f, "\n");
}

/* ------------------------------------------------------------------ */
/* selftest                                                            */
/* ------------------------------------------------------------------ */

static int st_fail;
#define CHECK(cond, what) do {                                   \
        if (cond) fprintf(stderr, "  ok   %s\n", what);          \
        else { fprintf(stderr, "  FAIL %s\n", what); st_fail++; } \
    } while (0)

/* Petite image déterministe : la valeur dépend de (x, y, ch). */
static Image *make_pattern(int w, int h, int c) {
    Image *im = img_new(w, h, c);
    if (!im) return NULL;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            for (int ch = 0; ch < c; ch++)
                im->px[((size_t)y * w + x) * c + ch] =
                    (unsigned char)((x * 37 + y * 11 + ch * 71 + 40) % 256);
    return im;
}

static int same_image(const Image *a, const Image *b) {
    return a && b && a->w == b->w && a->h == b->h && a->c == b->c
        && memcmp(a->px, b->px, (size_t)a->w * a->h * a->c) == 0;
}

static void selftest_io(void) {
    char dir[] = "/tmp/traitimg-m02-XXXXXX";
    if (!mkdtemp(dir)) { CHECK(0, "création d'un dossier temporaire"); return; }

    for (int c = 1; c <= 3; c += 2) {
        char path[128];
        snprintf(path, sizeof path, "%s/rt.%s", dir, c == 1 ? "pgm" : "ppm");
        Image *a = make_pattern(13, 7, c);
        int written = a && img_write(path, a);
        Image *b = written ? img_read(path) : NULL;
        CHECK(written, c == 1 ? "écriture PGM" : "écriture PPM");
        CHECK(b && b->w == 13 && b->h == 7 && b->c == c, "dimensions relues");
        CHECK(same_image(a, b), "aller-retour read -> write -> read identique");
        img_free(a); img_free(b);
        remove(path);
    }

    /* Non-régression du bug imgio corrigé par M01 (302048e) : un premier
     * pixel valant un « blanc » (9, 10, 13, 32) ou '#' (35) était avalé
     * comme séparateur et l'image rejetée. */
    const unsigned char tricky[] = { 9, 10, 13, 32, 35 };
    int ok = 1;
    for (size_t i = 0; i < sizeof tricky; i++)
        for (int c = 1; c <= 3; c += 2) {
            char path[128];
            snprintf(path, sizeof path, "%s/ws.%s", dir, c == 1 ? "pgm" : "ppm");
            Image *a = make_pattern(5, 3, c);
            if (!a) { ok = 0; continue; }
            a->px[0] = tricky[i];
            Image *b = img_write(path, a) ? img_read(path) : NULL;
            if (!same_image(a, b)) ok = 0;
            img_free(a); img_free(b);
            remove(path);
        }
    CHECK(ok, "premier pixel 9, 10, 13, 32 ou 35 relu correctement (PGM et PPM)");
    rmdir(dir);
}

static void selftest_invert(void) {
    Image *a = make_pattern(16, 9, 3);
    Image *b = a ? m02_invert(a) : NULL;
    Image *c = b ? m02_invert(b) : NULL;
    int ok = b != NULL;
    for (size_t i = 0; ok && i < (size_t)16 * 9 * 3; i++)
        ok = (b->px[i] == 255 - a->px[i]);
    CHECK(ok, "invert : out = 255 - in");
    CHECK(same_image(a, c), "invert : invert(invert(I)) = I");
    img_free(a); img_free(b); img_free(c);
}

static void selftest_gamma(void) {
    Image *a = make_pattern(16, 16, 1);
    Image *id = a ? m02_gamma(a, 1.0) : NULL;
    CHECK(same_image(a, id), "gamma : gamma = 1 est l'identité");

    /* Valeurs calculées à la main : 255·(v/255)^γ arrondi. */
    Image *e = img_new(4, 1, 1);
    if (e) { e->px[0] = 0; e->px[1] = 64; e->px[2] = 128; e->px[3] = 255; }
    Image *g2 = e ? m02_gamma(e, 2.0) : NULL;   /* 0, 16.06, 64.25, 255 */
    Image *g5 = e ? m02_gamma(e, 0.5) : NULL;   /* 0, 127.75, 180.67, 255 */
    CHECK(g2 && g2->px[0] == 0 && g2->px[1] == 16 && g2->px[2] == 64 && g2->px[3] == 255,
          "gamma = 2   : 0,64,128,255 -> 0,16,64,255");
    CHECK(g5 && g5->px[0] == 0 && g5->px[1] == 128 && g5->px[2] == 181 && g5->px[3] == 255,
          "gamma = 0.5 : 0,64,128,255 -> 0,128,181,255");
    img_free(a); img_free(id); img_free(e); img_free(g2); img_free(g5);
}

static void selftest_contrast_linear(void) {
    /* Gris : dynamique [50, 150] -> [0, 255]. 100 -> 127.5 -> 128. */
    Image *a = img_new(4, 1, 1);
    if (a) { a->px[0] = 50; a->px[1] = 100; a->px[2] = 150; a->px[3] = 75; }
    Image *b = a ? m02_contrast_linear(a) : NULL;
    CHECK(b && b->px[0] == 0 && b->px[1] == 128 && b->px[2] == 255 && b->px[3] == 64,
          "contrast_linear : 50,100,150,75 -> 0,128,255,64");

    /* Image uniforme : pas de dynamique, recopie à l'identique. */
    Image *u = img_new(3, 3, 1);
    if (u) memset(u->px, 90, 9);
    Image *uo = u ? m02_contrast_linear(u) : NULL;
    CHECK(same_image(u, uo), "contrast_linear : image uniforme inchangée");

    /* Couleur : chaque canal a ses propres min/max. */
    Image *c = img_new(2, 1, 3);
    if (c) {
        unsigned char v[6] = { 10, 100, 0,   20, 200, 0 };  /* B uniforme */
        memcpy(c->px, v, 6);
    }
    Image *co = c ? m02_contrast_linear(c) : NULL;
    CHECK(co && co->px[0] == 0 && co->px[3] == 255     /* R : [10,20]   */
             && co->px[1] == 0 && co->px[4] == 255     /* G : [100,200] */
             && co->px[2] == 0 && co->px[5] == 0,      /* B : uniforme  */
          "contrast_linear : couleur, étirement canal par canal");
    img_free(a); img_free(b); img_free(u); img_free(uo); img_free(c); img_free(co);
}

static void selftest_contrast_saturate(void) {
    /* smin = 50, smax = 200 : 255·(v − 50)/150, saturé à 0 et 255. */
    unsigned char in[7]   = { 0, 49, 50, 100, 125, 200, 255 };
    unsigned char want[7] = { 0,  0,  0,  85, 128, 255, 255 }; /* 85, 127.5 -> 128 */
    Image *a = img_new(7, 1, 1);
    if (a) memcpy(a->px, in, 7);
    Image *b = a ? m02_contrast_saturate(a, 50, 200) : NULL;
    CHECK(b && memcmp(b->px, want, 7) == 0,
          "contrast_saturate : 0,49,50,100,125,200,255 -> 0,0,0,85,128,255,255");

    /* smin = 0, smax = 255 : identité. */
    Image *c = make_pattern(16, 16, 3);
    Image *d = c ? m02_contrast_saturate(c, 0, 255) : NULL;
    CHECK(same_image(c, d), "contrast_saturate : [0,255] est l'identité");
    img_free(a); img_free(b); img_free(c); img_free(d);
}

static void selftest_contrast_piecewise(void) {
    /* Défauts (0,0)-(64,32)-(192,224)-(255,255), calculés à la main :
     * 32 -> 16 ; 64 -> 32 ; 128 -> 32 + 192·64/128 = 128 ; 192 -> 224 ;
     * 224 -> 224 + 31·32/63 = 239.75 -> 240 ; 255 -> 255. */
    unsigned char in[7]   = { 0, 32, 64, 128, 192, 224, 255 };
    unsigned char want[7] = { 0, 16, 32, 128, 224, 240, 255 };
    Image *a = img_new(7, 1, 1);
    if (a) memcpy(a->px, in, 7);
    Image *b = a ? m02_contrast_piecewise(a, 64, 32, 192, 224) : NULL;
    CHECK(b && memcmp(b->px, want, 7) == 0,
          "contrast_piecewise : défauts, 7 niveaux calculés à la main");

    /* Points sur la diagonale : identité. */
    Image *c = make_pattern(16, 16, 3);
    Image *d = c ? m02_contrast_piecewise(c, 64, 64, 192, 192) : NULL;
    CHECK(same_image(c, d), "contrast_piecewise : points sur la diagonale = identité");

    /* p1x = 0 : segment vertical ignoré, le niveau 0 devient p1y. */
    Image *e = a ? m02_contrast_piecewise(a, 0, 100, 255, 200) : NULL;
    CHECK(e && e->px[0] == 100 && e->px[6] == 200,
          "contrast_piecewise : p1x = 0 et p2x = 255 (segments verticaux)");
    img_free(a); img_free(b); img_free(c); img_free(d); img_free(e);
}

static void selftest_equalize_global(void) {
    /* 4 pixels : 10, 10, 20, 30 -> C(10) = 2/4, C(20) = 3/4, C(30) = 1
     * -> 127.5 -> 128, 191.25 -> 191, 255. */
    Image *a = img_new(4, 1, 1);
    if (a) { a->px[0] = 10; a->px[1] = 10; a->px[2] = 20; a->px[3] = 30; }
    Image *b = a ? m02_equalize_global(a) : NULL;
    CHECK(b && b->px[0] == 128 && b->px[1] == 128 && b->px[2] == 191 && b->px[3] == 255,
          "equalize_global : 10,10,20,30 -> 128,128,191,255");

    /* Même image, contraste différent (10->50, 20->90, 30->200, ordre
     * conservé) : le cours dit que le résultat doit être identique. */
    Image *c = img_new(4, 1, 1);
    if (c) { c->px[0] = 50; c->px[1] = 50; c->px[2] = 90; c->px[3] = 200; }
    Image *d = c ? m02_equalize_global(c) : NULL;
    CHECK(same_image(b, d), "equalize_global : indépendant du contraste de départ");

    /* Image uniforme : C = 1 partout -> blanc. */
    Image *u = img_new(3, 3, 1);
    if (u) memset(u->px, 90, 9);
    Image *uo = u ? m02_equalize_global(u) : NULL;
    int white = uo != NULL;
    for (int i = 0; white && i < 9; i++) white = (uo->px[i] == 255);
    CHECK(white, "equalize_global : image uniforme -> 255");
    img_free(a); img_free(b); img_free(c); img_free(d); img_free(u); img_free(uo);
}

/* Version naïve de equalize_local (fenêtre parcourue entièrement pour chaque
 * pixel) : lente mais évidente, elle sert de référence à la version rapide. */
static Image *equalize_local_naive(const Image *in, int win) {
    Image *out = img_new(in->w, in->h, 1);
    if (!out) return NULL;
    int r = win / 2;
    for (int y = 0; y < in->h; y++)
        for (int x = 0; x < in->w; x++) {
            int v = in->px[(size_t)y * in->w + x], count = 0;
            for (int dy = -r; dy <= r; dy++)
                for (int dx = -r; dx <= r; dx++)
                    if (img_get_border(in, x + dx, y + dy, 0, 1) <= v) count++;
            img_set(out, x, y, 0, (double)count / ((double)win * win) * 255.0);
        }
    return out;
}

static void selftest_equalize_local(void) {
    Image *a = make_pattern(23, 17, 1);
    int all_ok = 1;
    for (int win = 3; win <= 31; win += 4) {   /* 31 > image : tout en replicate */
        Image *fast  = a ? m02_equalize_local(a, win) : NULL;
        Image *naive = a ? equalize_local_naive(a, win) : NULL;
        if (!same_image(fast, naive)) all_ok = 0;
        img_free(fast); img_free(naive);
    }
    CHECK(all_ok, "equalize_local : histogramme glissant = version naïve (w = 3..31)");

    Image *u = img_new(5, 4, 1);
    if (u) memset(u->px, 90, 20);
    Image *uo = u ? m02_equalize_local(u, 7) : NULL;
    int white = uo != NULL;
    for (int i = 0; white && i < 20; i++) white = (uo->px[i] == 255);
    CHECK(white, "equalize_local : image uniforme -> 255");
    img_free(a); img_free(u); img_free(uo);
}

static void selftest_hist_match(void) {
    /* Source 10,20,30,40 (Cs = .25 .5 .75 1) ; référence 0,255 (Cr(0) = .5,
     * Cr(255) = 1) : plus petit z avec Cr(z) >= Cs(v) -> 0,0,255,255. */
    Image *s = img_new(4, 1, 1), *r = img_new(2, 1, 1);
    if (s) { s->px[0] = 10; s->px[1] = 20; s->px[2] = 30; s->px[3] = 40; }
    if (r) { r->px[0] = 0; r->px[1] = 255; }
    Image *o = (s && r) ? m02_hist_match(s, r) : NULL;
    CHECK(o && o->px[0] == 0 && o->px[1] == 0 && o->px[2] == 255 && o->px[3] == 255,
          "hist_match : 10,20,30,40 sur réf. {0,255} -> 0,0,255,255");

    /* Une image spécifiée sur elle-même ne change pas (gris et couleur). */
    Image *g = make_pattern(19, 11, 1), *c = make_pattern(19, 11, 3);
    Image *go = g ? m02_hist_match(g, g) : NULL, *co = c ? m02_hist_match(c, c) : NULL;
    CHECK(same_image(g, go) && same_image(c, co), "hist_match : réf. = source -> identité");

    /* Nombres de canaux différents : refusé. */
    Image *bad = (g && c) ? m02_hist_match(g, c) : NULL;
    CHECK(g && c && bad == NULL, "hist_match : gris contre couleur refusé");
    img_free(s); img_free(r); img_free(o); img_free(g); img_free(c);
    img_free(go); img_free(co); img_free(bad);
}

static void selftest_lut_demo(void) {
    char text[2048], msg[256];
    unsigned char lut[256];
    size_t pos;

    /* Table 255,254,…,0 : doit redonner exactement invert. */
    pos = 0;
    for (int v = 0; v < 256; v++)
        pos += (size_t)snprintf(text + pos, sizeof text - pos, v ? ", %d" : "%d", 255 - v);
    Image *a = make_pattern(16, 9, 3);
    int parsed = m02_parse_lut(text, lut, msg, sizeof msg) == RC_OK;
    Image *b = (a && parsed) ? m02_lut_apply(a, lut) : NULL;
    Image *c = a ? m02_invert(a) : NULL;
    CHECK(parsed && same_image(b, c), "lut_demo : table 255..0 (avec espaces) = invert");

    /* Tables invalides : toutes refusées avec RC_ARGS. */
    const char *bad[] = { "", "1,2,3", "0,1,2,x", "256", "-1" };
    int all_rejected = 1;
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++)
        if (m02_parse_lut(bad[i], lut, msg, sizeof msg) != RC_ARGS) all_rejected = 0;
    /* 257 valeurs, et 256 valeurs suivies d'une virgule de trop */
    pos = 0;
    for (int v = 0; v < 257; v++) pos += (size_t)snprintf(text + pos, sizeof text - pos, v ? ",0" : "0");
    if (m02_parse_lut(text, lut, msg, sizeof msg) != RC_ARGS) all_rejected = 0;
    text[pos - 2] = '\0';                 /* 256 valeurs… */
    strcat(text, ",");                    /* …puis une virgule finale */
    if (m02_parse_lut(text, lut, msg, sizeof msg) != RC_ARGS) all_rejected = 0;
    CHECK(all_rejected, "lut_demo : tables invalides refusées (vide, trop courte/longue, hors bornes, texte)");
    img_free(a); img_free(b); img_free(c);
}

static void selftest_stretch_auto(void) {
    /* 100 pixels de niveaux 0..99 : cum(v) = v + 1.
     * low = 1  -> plus petit v avec v + 1 >  1  -> lo = 1
     * high = 99 -> plus petit v avec v + 1 >= 99 -> hi = 98
     * 0 -> 0 (saturé), 1 -> 0, 50 -> 255·49/97 = 128.8 -> 129, 98 -> 255, 99 -> 255 */
    Image *a = img_new(100, 1, 1);
    if (a) for (int i = 0; i < 100; i++) a->px[i] = (unsigned char)i;
    Image *b = a ? m02_stretch_auto(a, 1.0, 99.0) : NULL;
    CHECK(b && b->px[0] == 0 && b->px[1] == 0 && b->px[50] == 129 && b->px[98] == 255 && b->px[99] == 255,
          "stretch_auto : 1 %/99 % sur 0..99 -> lo = 1, hi = 98");

    /* low = 0, high = 100 : exactement contrast_linear (gris et couleur). */
    Image *g = make_pattern(21, 13, 1), *c = make_pattern(21, 13, 3);
    Image *g1 = g ? m02_stretch_auto(g, 0.0, 100.0) : NULL, *g2 = g ? m02_contrast_linear(g) : NULL;
    Image *c1 = c ? m02_stretch_auto(c, 0.0, 100.0) : NULL, *c2 = c ? m02_contrast_linear(c) : NULL;
    CHECK(same_image(g1, g2) && same_image(c1, c2), "stretch_auto : 0 %/100 % = contrast_linear");

    /* Image uniforme : recopie. */
    Image *u = img_new(3, 3, 1);
    if (u) memset(u->px, 90, 9);
    Image *uo = u ? m02_stretch_auto(u, 1.0, 99.0) : NULL;
    CHECK(same_image(u, uo), "stretch_auto : image uniforme inchangée");
    img_free(a); img_free(b); img_free(g); img_free(c); img_free(g1); img_free(g2);
    img_free(c1); img_free(c2); img_free(u); img_free(uo);
}

static int run_selftest(void) {
    st_fail = 0;
    fprintf(stderr, "selftest traitimg-m02\n");
    selftest_io();
    selftest_invert();
    selftest_gamma();
    selftest_contrast_linear();
    selftest_contrast_saturate();
    selftest_contrast_piecewise();
    selftest_equalize_global();
    selftest_equalize_local();
    selftest_hist_match();
    selftest_lut_demo();
    selftest_stretch_auto();
    fprintf(stderr, "%s (%d échec(s))\n", st_fail ? "ÉCHEC" : "SUCCÈS", st_fail);
    return st_fail ? 1 : 0;
}

/* ------------------------------------------------------------------ */
/* main                                                                */
/* ------------------------------------------------------------------ */

int main(int argc, char **argv) {
    if (argc < 2) {
        usage(stderr);
        return report_error(RC_ARGS, "missing algorithm id");
    }
    if (strcmp(argv[1], "--list") == 0) { fputs(MANIFEST_JSON, stdout); return 0; }
    if (strcmp(argv[1], "--help") == 0) { usage(stdout); return 0; }
    if (strcmp(argv[1], "selftest") == 0) return run_selftest();

    const char *algo_id = argv[1];
    const char *in_path = NULL, *out_dir = NULL;
    RawParam raw[MAX_PARAMS];
    int nraw = 0;
    char msg[512];

    /* 1. Lecture des arguments */
    for (int i = 2; i < argc; i++) {
        const char *arg = argv[i];
        int has_value = i + 1 < argc;
        if (strcmp(arg, "--in") == 0 && has_value) {
            in_path = argv[++i];
        } else if (strcmp(arg, "--out") == 0 && has_value) {
            out_dir = argv[++i];
        } else if (strcmp(arg, "--param") == 0 && has_value) {
            const char *kv = argv[++i];
            const char *eq = strchr(kv, '=');
            if (!eq || eq == kv) {
                snprintf(msg, sizeof msg, "bad --param '%s' (expected name=value)", kv);
                return report_error(RC_ARGS, msg);
            }
            size_t klen = (size_t)(eq - kv);
            if (nraw >= MAX_PARAMS || klen >= sizeof raw[0].name)
                return report_error(RC_ARGS, "too many or too long parameters");
            memcpy(raw[nraw].name, kv, klen);
            raw[nraw].name[klen] = '\0';
            raw[nraw].value = eq + 1;
            nraw++;
        } else {
            snprintf(msg, sizeof msg, "unknown or incomplete argument '%s'", arg);
            return report_error(RC_ARGS, msg);
        }
    }

    /* 2. Algorithme et paramètres (avant de toucher au disque) */
    const Algo *algo = find_algo(algo_id);
    if (!algo) {
        snprintf(msg, sizeof msg, "unknown algorithm '%s'", algo_id);
        return report_error(RC_ARGS, msg);
    }
    Params params;
    int rc = params_resolve(algo->params, algo->n_params, raw, nraw, &params, msg, sizeof msg);
    if (rc != RC_OK) return report_error(rc, msg);
    if (!out_dir) return report_error(RC_ARGS, "missing --out");
    if (!in_path) return report_error(RC_ARGS, "missing --in");

    /* 3. Image d'entrée */
    Image *in = img_read(in_path);
    if (!in) {
        snprintf(msg, sizeof msg, "cannot read %s (expected PGM/PPM, maxval <= 255)", in_path);
        return report_error(RC_INPUT, msg);
    }
    if ((algo->input == IN_GRAY && in->c != 1) || (algo->input == IN_RGB && in->c != 3)) {
        snprintf(msg, sizeof msg, "%s expects a %s image", algo->id,
                 algo->input == IN_GRAY ? "grayscale (PGM)" : "color (PPM)");
        img_free(in);
        return report_error(RC_IMPOSS, msg);
    }

    /* 4. Dossier de sortie puis exécution */
    if (mkdir_p(out_dir) != 0) {
        img_free(in);
        snprintf(msg, sizeof msg, "cannot create output directory %s", out_dir);
        return report_error(RC_INTERNAL, msg);
    }
    Ctx ctx = { .out_dir = out_dir };
    double t0 = now_ms();
    rc = algo->run(in, &params, &ctx);
    double ms = now_ms() - t0;
    img_free(in);

    if (rc != RC_OK) return report_error(rc, ctx.message[0] ? ctx.message : "algorithm failed");
    report_ok(&ctx, ms);
    return RC_OK;
}
