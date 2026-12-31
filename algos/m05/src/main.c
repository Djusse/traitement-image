/* main.c — point d'entrée de traitimg-m05 (lot M05 : convolution et
 * filtres linéaires).
 *
 *   traitimg-m05 <algo_id> --in <image> --out <dossier> [--param nom=valeur]...
 *   traitimg-m05 --list | --help | selftest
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
#include <math.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "m05.h"
#include "manifest_gen.h"   /* MANIFEST_JSON, généré par build.sh depuis manifest.json */

/* ------------------------------------------------------------------ */
/* Registre des algorithmes : ajouter une ligne par nouvel algorithme  */
/* ------------------------------------------------------------------ */

static const Algo *const ALGOS[] = {
    &ALGO_CONVOLVE,
    &ALGO_MEAN,
    &ALGO_GAUSSIAN,
    &ALGO_GAUSSIAN_SEPARABLE,
    &ALGO_SHARPEN,
    &ALGO_EMBOSS,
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
    fprintf(stderr, "traitimg-m05: %s\n", message);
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
        "traitimg-m05 : convolution et filtres linéaires (lot M05)\n"
        "\n"
        "usage : traitimg-m05 <algo> --in <image.pgm|.ppm> --out <dossier> [--param nom=valeur]...\n"
        "        traitimg-m05 --list     affiche manifest.json\n"
        "        traitimg-m05 --help     affiche cette aide\n"
        "        traitimg-m05 selftest   exécute les tests internes\n"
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
    char dir[] = "/tmp/traitimg-m05-XXXXXX";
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

/* ---- moteur de convolution et convolve --------------------------- */

static Image *make_gray(int w, int h, const unsigned char *px) {
    Image *im = img_new(w, h, 1);
    if (im) memcpy(im->px, px, (size_t)w * h);
    return im;
}

static void selftest_convolve(void) {
    double id[9] = { 0,0,0, 0,1,0, 0,0,0 };
    Image *a = make_pattern(17, 11, 3);
    Image *b = a ? conv_image(a, id, 3, 3, BORDER_REPLICATE) : NULL;
    CHECK(same_image(a, b), "convolve : noyau identité -> image inchangée");
    img_free(b);

    /* Corrélation (§4), masque non retourné : un 1 à DROITE du centre
     * donne R(x) = I(x+1) -> l'image se décale vers la gauche. */
    unsigned char row[5] = { 10, 20, 30, 40, 50 };
    double right[9] = { 0,0,0, 0,0,1, 0,0,0 };
    Image *r = make_gray(5, 1, row);
    Image *rs = r ? conv_image(r, right, 3, 3, BORDER_REPLICATE) : NULL;
    unsigned char want_shift[5] = { 20, 30, 40, 50, 50 };   /* bord répliqué */
    CHECK(rs && memcmp(rs->px, want_shift, 5) == 0,
          "convolve : corrélation, 1 à droite du centre -> R(x) = I(x+1)");
    img_free(rs);

    /* Les 4 bords, moyenneur 3×3 normalisé, sur une ligne 10,20,30,40,50
     * (le noyau 3×3 sur une image d'une ligne : seule la ligne du milieu
     * est dans l'image, les deux autres sont hors image).
     *   replicate : lignes haut/bas = la ligne elle-même -> moyenne 1D
     *               x=0 : (10+10+20)/3 = 13.33 -> 13
     *   zero      : 6 coefficients sur 9 hors image -> x=1 : 60/9 = 6.67 -> 7
     *   mirror    : I(-1) = I(1) ; image de hauteur 1 -> la ligne
     *               x=0 : (20+10+20)/3 = 16.67 -> 17
     *   partial   : seuls les pixels présents, remis à l'échelle
     *               x=0 : (10+20)/2 = 15 ; x=2 : 30                     */
    double mean[9] = { 1,1,1, 1,1,1, 1,1,1 };
    m05_normalize_kernel(mean, 9);
    struct { Border b; unsigned char want[5]; const char *what; } cases[] = {
        { BORDER_REPLICATE, { 13, 20, 30, 40, 47 }, "convolve : bord replicate" },
        { BORDER_ZERO,      {  3,  7, 10, 13, 10 }, "convolve : bord zero" },
        { BORDER_MIRROR,    { 17, 20, 30, 40, 43 }, "convolve : bord mirror" },
        { BORDER_PARTIAL,   { 15, 20, 30, 40, 45 }, "convolve : bord partial" },
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        Image *o = r ? conv_image(r, mean, 3, 3, cases[i].b) : NULL;
        CHECK(o && memcmp(o->px, cases[i].want, 5) == 0, cases[i].what);
        img_free(o);
    }
    img_free(r);

    /* Lecture du noyau : nombre de valeurs exact, nombres décimaux. */
    double k[9];
    char msg[256];
    int ok = m05_parse_kernel("0.5, -1, 2e-1,0,0,0,0,0,1", k, 9, msg, sizeof msg) == RC_OK
          && k[0] == 0.5 && k[1] == -1.0 && k[2] == 0.2;
    const char *bad[] = { "", "1,2,3", "1,2,3,4,5,6,7,8,9,10", "1,2,x,4,5,6,7,8,9", "1,,3,4,5,6,7,8,9" };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++)
        if (m05_parse_kernel(bad[i], k, 9, msg, sizeof msg) != RC_ARGS) ok = 0;
    CHECK(ok, "convolve : lecture du noyau (décimaux acceptés, mauvais nombre refusé)");

    /* Normalisation : somme nulle -> noyau laissé tel quel. */
    double sob[9] = { -1,0,1, -2,0,2, -1,0,1 };
    m05_normalize_kernel(sob, 9);
    CHECK(sob[0] == -1 && sob[5] == 2, "convolve : somme nulle -> pas de normalisation");
    img_free(a);
}

static void selftest_mean(void) {
    /* Noyau : 9 coefficients de 1/9, somme 1 (luminosité conservée). */
    double k[25];
    mean_kernel(k, 3);
    double s = 0;
    for (int i = 0; i < 9; i++) s += k[i];
    CHECK(k[0] == 1.0 / 9 && s > 0.999999 && s < 1.000001, "mean : noyau 3×3 = 1/9, somme 1");

    /* Image constante -> inchangée (tout k). */
    unsigned char flat[35];
    memset(flat, 77, sizeof flat);
    Image *c = make_gray(7, 5, flat);
    double k5[25];
    mean_kernel(k5, 5);
    Image *co = c ? conv_image(c, k5, 5, 5, BORDER_REPLICATE) : NULL;
    CHECK(same_image(c, co), "mean : image constante inchangée (5×5)");
    img_free(co); img_free(c);

    /* Impulsion 90 au centre d'un 3×3 noir : chaque pixel voit l'impulsion
     * une fois -> 90/9 = 10 partout. */
    unsigned char imp[9] = { 0,0,0, 0,90,0, 0,0,0 };
    Image *i3 = make_gray(3, 3, imp);
    Image *io = i3 ? conv_image(i3, k, 3, 3, BORDER_REPLICATE) : NULL;
    int ok = io != NULL;
    for (int j = 0; ok && j < 9; j++) if (io->px[j] != 10) ok = 0;
    CHECK(ok, "mean : impulsion 90 étalée en 10 sur tout le voisinage");
    img_free(io); img_free(i3);
}

static void selftest_gaussian(void) {
    /* Noyau 5×5, sigma 1 : somme 1, symétrique, maximum au centre,
     * rapport centre / voisin direct = exp(1/2). */
    double k[25];
    gaussian_kernel_2d(k, 5, 1.0);
    double s = 0;
    int sym = 1;
    for (int v = 0; v < 5; v++)
        for (int u = 0; u < 5; u++) {
            s += k[v * 5 + u];
            if (k[v * 5 + u] != k[u * 5 + v] || k[v * 5 + u] != k[v * 5 + (4 - u)]) sym = 0;
            if (k[v * 5 + u] > k[12]) sym = 0;
        }
    CHECK(s > 0.999999 && s < 1.000001, "gaussian : noyau normalisé (somme 1)");
    CHECK(sym, "gaussian : noyau symétrique, maximum au centre");
    CHECK(fabs(k[12] / k[13] - exp(0.5)) < 1e-12, "gaussian : G(0,0)/G(1,0) = exp(1/(2σ²))");

    /* Valeur exacte : la gaussienne 2D est le produit de deux 1D, donc
     * Σ G = (1 + 2e^(−1/2) + 2e^(−2))² et G(0,0) = 1 / Σ G ≈ 0.16210. */
    double s1 = 1 + 2 * exp(-0.5) + 2 * exp(-2.0);
    CHECK(fabs(k[12] - 1 / (s1 * s1)) < 1e-12 && fabs(k[0] - exp(-4.0) / (s1 * s1)) < 1e-12,
          "gaussian : sigma 1, 5×5 : centre et coin exacts");

    /* Sigma très petit -> presque identité ; image constante inchangée. */
    double k3[9];
    gaussian_kernel_2d(k3, 3, 0.1);
    CHECK(k3[4] > 0.999999, "gaussian : sigma 0.1 -> noyau quasi identité");
    unsigned char flat[35];
    memset(flat, 140, sizeof flat);
    Image *c = make_gray(7, 5, flat);
    Image *co = c ? conv_image(c, k, 5, 5, BORDER_REPLICATE) : NULL;
    CHECK(same_image(c, co), "gaussian : image constante inchangée");
    img_free(co); img_free(c);
}

static void selftest_gaussian_separable(void) {
    /* Le noyau 2D est le produit extérieur du noyau 1D : g[u]·g[v] = G(u,v). */
    double g[7], k[49];
    gaussian_kernel_1d(g, 7, 1.3);
    gaussian_kernel_2d(k, 7, 1.3);
    double err = 0, s = 0;
    for (int v = 0; v < 7; v++) {
        s += g[v];
        for (int u = 0; u < 7; u++) {
            double e = fabs(g[v] * g[u] - k[v * 7 + u]);
            if (e > err) err = e;
        }
    }
    CHECK(s > 0.999999 && s < 1.000001, "gaussian_separable : noyau 1D normalisé (somme 1)");
    CHECK(err < 1e-15, "gaussian_separable : g·gᵀ = noyau 2D de gaussian");

    /* Même image que gaussian à ±1 près (exigence du cahier), en gris et
     * en couleur, sur une image non triviale. */
    const struct { int ksize; double sigma; int c; } cfg[] = {
        { 5, 1.0, 1 }, { 9, 2.5, 1 }, { 3, 0.6, 3 }, { 15, 4.0, 3 },
    };
    int ok = 1;
    for (size_t i = 0; i < sizeof cfg / sizeof cfg[0]; i++) {
        double k2[225];
        gaussian_kernel_2d(k2, cfg[i].ksize, cfg[i].sigma);
        Image *a = make_pattern(23, 17, cfg[i].c);
        Image *full = a ? conv_image(a, k2, cfg[i].ksize, cfg[i].ksize, BORDER_REPLICATE) : NULL;
        Image *sep  = a ? gaussian_separable_image(a, cfg[i].ksize, cfg[i].sigma) : NULL;
        if (!full || !sep) ok = 0;
        for (size_t j = 0; ok && j < (size_t)a->w * a->h * a->c; j++)
            if (abs(full->px[j] - sep->px[j]) > 1) ok = 0;
        img_free(full); img_free(sep); img_free(a);
    }
    CHECK(ok, "gaussian_separable : identique à gaussian à ±1 (gris et couleur)");
}

static void selftest_sharpen(void) {
    /* amount = 0 -> image inchangée. */
    Image *a = make_pattern(19, 13, 3);
    Image *z = a ? sharpen_image(a, 0.0, 5, 1.0) : NULL;
    CHECK(same_image(a, z), "sharpen : amount 0 -> image inchangée");
    img_free(z);

    /* Zone uniforme -> inchangée (in = gauss(in), il n'y a pas de détail). */
    unsigned char flat[35];
    memset(flat, 99, sizeof flat);
    Image *c = make_gray(7, 5, flat);
    Image *co = c ? sharpen_image(c, 3.0, 5, 1.0) : NULL;
    CHECK(same_image(c, co), "sharpen : zone uniforme inchangée");
    img_free(co); img_free(c);

    /* Marche 50 | 150 : juste avant le contour, le flou est plus clair que
     * le pixel (il « voit » le 150), donc in − flou < 0 et le pixel fonce ;
     * juste après, c'est l'inverse. C'est le dépassement (« overshoot ») qui
     * donne l'impression de netteté. Loin du contour, rien ne change. */
    unsigned char step[12] = { 50,50,50,50,50,50, 150,150,150,150,150,150 };
    Image *s = make_gray(12, 1, step);
    Image *so = s ? sharpen_image(s, 1.0, 5, 1.0) : NULL;
    int ok = so && so->px[0] == 50 && so->px[11] == 150
                && so->px[5] < 50 && so->px[6] > 150;
    CHECK(ok, "sharpen : contour accentué (sombre plus sombre, clair plus clair)");
    img_free(so); img_free(s);

    /* Le flou n'est pas arrondi : résultat = calcul en double puis un seul
     * arrondi. Comparaison avec la formule appliquée à la main. */
    Plane *p = a ? plane_from_image(a, 1) : NULL;
    Plane *b = p ? gaussian_separable_plane(p, 5, 1.0) : NULL;
    Image *r = a ? sharpen_image(a, 2.5, 5, 1.0) : NULL;
    ok = p && b && r;
    for (int i = 0; ok && i < p->w * p->h; i++) {
        double v = p->v[i] + 2.5 * (p->v[i] - b->v[i]);
        if (v < 0) v = 0;
        if (v > 255) v = 255;
        if (r->px[(size_t)i * 3 + 1] != (int)(v + 0.5)) ok = 0;
    }
    CHECK(ok, "sharpen : calcul en double, un seul arrondi final");
    plane_free(p); plane_free(b); img_free(r); img_free(a);
}

static void selftest_emboss(void) {
    /* Noyau du cahier, somme 1 (non normalisé). */
    double s = 0;
    for (int i = 0; i < 9; i++) s += EMBOSS_KERNEL[i];
    CHECK(s == 1 && EMBOSS_KERNEL[0] == -2 && EMBOSS_KERNEL[4] == 1 && EMBOSS_KERNEL[8] == 2,
          "emboss : noyau du cahier, somme 1");

    /* Zone uniforme v -> v + 128 (écrêté à 255 au-delà de 127). */
    unsigned char flat[2][35];
    memset(flat[0], 60, 35);
    memset(flat[1], 200, 35);
    Image *d = make_gray(7, 5, flat[0]), *b = make_gray(7, 5, flat[1]);
    Image *dd = d ? emboss_image(d) : NULL, *bb = b ? emboss_image(b) : NULL;
    CHECK(dd && bb && dd->px[17] == 188 && bb->px[17] == 255,
          "emboss : zone uniforme v -> v + 128 (60 -> 188, 200 -> 255)");
    img_free(dd); img_free(bb); img_free(d); img_free(b);

    /* Marches verticales, ligne du milieu d'une image 6×3 (colonnes
     * 0-2 = a, 3-5 = b). Le noyau, lu par colonne u : u=0 -> −2−1+0 = −3,
     * u=1 -> −1+1+1 = 1, u=2 -> 0+1+2 = 3.
     *   montée 0|20  : x=2 : 3·20 = 60  -> 188 ; x=3 : (1+3)·20 = 80 -> 208
     *   descente 20|0 : x=2 : (−3+1)·20 = −40 -> 88 ; x=3 : −3·20 = −60 -> 68
     *   loin du bord : v + 128 (0 -> 128, 20 -> 148).
     * Un contour ressort clair dans un sens et sombre (ombre) dans l'autre :
     * c'est le relief, et sans +128 les ombres (88, 68) seraient à 0.     */
    struct { unsigned char a, b, want[6]; const char *what; } steps[] = {
        {  0, 20, { 128, 128, 188, 208, 148, 148 }, "emboss : montée 0|20 -> contour clair (188, 208)" },
        { 20,  0, { 148, 148,  88,  68, 128, 128 }, "emboss : descente 20|0 -> ombre (88, 68)" },
    };
    for (size_t i = 0; i < sizeof steps / sizeof steps[0]; i++) {
        unsigned char px[18];
        for (int y = 0; y < 3; y++)
            for (int x = 0; x < 6; x++) px[y * 6 + x] = x < 3 ? steps[i].a : steps[i].b;
        Image *st = make_gray(6, 3, px);
        Image *so = st ? emboss_image(st) : NULL;
        CHECK(so && memcmp(so->px + 6, steps[i].want, 6) == 0, steps[i].what);
        img_free(so); img_free(st);
    }
}

static int run_selftest(void) {
    st_fail = 0;
    fprintf(stderr, "selftest traitimg-m05\n");
    selftest_io();
    selftest_convolve();
    selftest_mean();
    selftest_gaussian();
    selftest_gaussian_separable();
    selftest_sharpen();
    selftest_emboss();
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
