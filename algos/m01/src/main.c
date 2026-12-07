#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <sys/stat.h>
#include "imgio.h"

/* Manifest JSON embarqué */
static const char *MANIFEST_JSON = 
"{"
"\"schema\":1,"
"\"group\":\"M01\","
"\"owner\":\"Delta\","
"\"binary\":\"traitimg-m01\","
"\"language\":\"c\","
"\"algorithms\":["
"{\"id\":\"info\",\"label\":\"Informations sur l'image\",\"chapter\":1,\"summary\":\"Renvoie les métadonnées de l'image : dimensions, canaux, min/max, taille mémoire.\",\"status\":\"obligatoire\",\"input\":\"any\",\"outputs\":[{\"file\":\"info.json\",\"type\":\"json\",\"label\":\"Métadonnées\"}],\"params\":[]},"
"{\"id\":\"histogram\",\"label\":\"Histogramme\",\"chapter\":2,\"summary\":\"Calcule l'histogramme 256 bins et l'histogramme cumulé du canal demandé.\",\"status\":\"obligatoire\",\"input\":\"any\",\"outputs\":[{\"file\":\"histogram.json\",\"type\":\"json\",\"label\":\"Histogramme\"}],\"params\":[{\"name\":\"channel\",\"label\":\"Canal\",\"type\":\"enum\",\"values\":[\"gray\",\"r\",\"g\",\"b\"],\"default\":\"gray\"}]},"
"{\"id\":\"stats\",\"label\":\"Statistiques globales\",\"chapter\":2,\"summary\":\"Statistiques globales : moyenne, min, max, écart-type, médiane, dynamique.\",\"status\":\"obligatoire\",\"input\":\"any\",\"outputs\":[{\"file\":\"stats.json\",\"type\":\"json\",\"label\":\"Statistiques\"}],\"params\":[{\"name\":\"channel\",\"label\":\"Canal\",\"type\":\"enum\",\"values\":[\"gray\",\"r\",\"g\",\"b\"],\"default\":\"gray\"}]},"
"{\"id\":\"gray_from_rgb\",\"label\":\"Conversion RGB → Gris\",\"chapter\":2,\"summary\":\"Convertit une image couleur en niveaux de gris (BT.601), ou identité si déjà grise.\",\"status\":\"obligatoire\",\"input\":\"any\",\"outputs\":[{\"file\":\"result.pgm\",\"type\":\"gray\",\"label\":\"Image en niveaux de gris\"}],\"params\":[]},"
"{\"id\":\"channel_extract\",\"label\":\"Extraction de canal\",\"chapter\":2,\"summary\":\"Extrait un canal R, G ou B d'une image couleur.\",\"status\":\"obligatoire\",\"input\":\"rgb\",\"outputs\":[{\"file\":\"result.pgm\",\"type\":\"gray\",\"label\":\"Canal extrait\"}],\"params\":[{\"name\":\"channel\",\"label\":\"Canal\",\"type\":\"enum\",\"values\":[\"r\",\"g\",\"b\"],\"default\":\"r\"}]},"
"{\"id\":\"quantize\",\"label\":\"Quantification\",\"chapter\":1,\"summary\":\"Réduit le nombre de niveaux de gris à 2^bits puis réétale sur 0-255.\",\"status\":\"obligatoire\",\"input\":\"any\",\"outputs\":[{\"file\":\"result.pgm\",\"type\":\"gray\",\"label\":\"Image quantifiée\"}],\"params\":[{\"name\":\"bits\",\"label\":\"Nombre de bits\",\"type\":\"int\",\"default\":4,\"min\":1,\"max\":8,\"step\":1}]},"
"{\"id\":\"downsample\",\"label\":\"Sous-échantillonnage\",\"chapter\":1,\"summary\":\"Sous-échantillonne en gardant 1 pixel sur factor (dimensions ceil(w/f) × ceil(h/f)).\",\"status\":\"obligatoire\",\"input\":\"any\",\"outputs\":[{\"file\":\"result.pgm\",\"type\":\"gray\",\"label\":\"Image sous-échantillonnée\",\"geometry\":\"free\"}],\"params\":[{\"name\":\"factor\",\"label\":\"Facteur\",\"type\":\"int\",\"default\":2,\"min\":1,\"max\":16,\"step\":1}]}"
"]"
"}";

/* Utilitaires de parsing des paramètres */
typedef struct { char name[64]; char value[512]; } Param;

static const char *param_get(Param *ps, int n, const char *name, const char *def) {
    for (int i = 0; i < n; i++)
        if (strcmp(ps[i].name, name) == 0) return ps[i].value;
    return def;
}

static int param_int(Param *ps, int n, const char *name, int def, int *err) {
    const char *v = param_get(ps, n, name, NULL);
    if (!v) return def;
    char *end;
    long val = strtol(v, &end, 10);
    if (*end != '\0' || end == v) { *err = 1; return 0; }
    return (int)val;
}

static void mkdir_p(const char *path) {
    char tmp[1024];
    snprintf(tmp, sizeof(tmp), "mkdir -p \"%s\" 2>/dev/null", path);
    system(tmp);
}

/* ==================== ALGORITHMES ==================== */

/* info : métadonnées de l'image */
static int algo_info(const Image *im, const char *out_dir) {
    char path[1024];
    snprintf(path, sizeof(path), "%s/info.json", out_dir);
    
    /* Calcul min/max */
    int min_val = 255, max_val = 0;
    size_t total = (size_t)im->w * im->h * im->c;
    for (size_t i = 0; i < total; i++) {
        int v = im->px[i];
        if (v < min_val) min_val = v;
        if (v > max_val) max_val = v;
    }
    
    FILE *f = fopen(path, "w");
    if (!f) return 5;
    fprintf(f, "{\n");
    fprintf(f, "  \"width\": %d,\n", im->w);
    fprintf(f, "  \"height\": %d,\n", im->h);
    fprintf(f, "  \"channels\": %d,\n", im->c);
    fprintf(f, "  \"type\": \"%s\",\n", im->c == 1 ? "grayscale" : "rgb");
    fprintf(f, "  \"min\": %d,\n", min_val);
    fprintf(f, "  \"max\": %d,\n", max_val);
    fprintf(f, "  \"size_bytes\": %zu\n", total);
    fprintf(f, "}\n");
    fclose(f);
    return 0;
}

/* histogram : calcule l'histogramme */
static int algo_histogram(const Image *im, const char *out_dir, Param *ps, int np) {
    const char *channel = param_get(ps, np, "channel", "gray");
    int ch = 0;
    
    if (strcmp(channel, "r") == 0) ch = 0;
    else if (strcmp(channel, "g") == 0) ch = 1;
    else if (strcmp(channel, "b") == 0) ch = 2;
    else if (strcmp(channel, "gray") == 0) {
        if (im->c == 3) {
            fprintf(stderr, "gray channel on RGB image: will convert\n");
        }
        ch = 0;
    }
    
    if (im->c == 1 && ch > 0) {
        fprintf(stderr, "cannot extract channel %s from grayscale image\n", channel);
        return 4;
    }
    
    /* Calcul de l'histogramme */
    int hist[256] = {0};
    int cumul[256] = {0};
    
    for (int y = 0; y < im->h; y++) {
        for (int x = 0; x < im->w; x++) {
            int val;
            if (im->c == 3 && strcmp(channel, "gray") == 0) {
                /* Conversion BT.601 */
                int r = im->px[(y * im->w + x) * 3 + 0];
                int g = im->px[(y * im->w + x) * 3 + 1];
                int b = im->px[(y * im->w + x) * 3 + 2];
                val = (int)(0.299 * r + 0.587 * g + 0.114 * b + 0.5);
                if (val > 255) val = 255;
            } else {
                val = im->px[(y * im->w + x) * im->c + ch];
            }
            hist[val]++;
        }
    }
    
    /* Histogramme cumulé */
    cumul[0] = hist[0];
    for (int i = 1; i < 256; i++) {
        cumul[i] = cumul[i-1] + hist[i];
    }
    
    /* Écriture JSON */
    char path[1024];
    snprintf(path, sizeof(path), "%s/histogram.json", out_dir);
    FILE *f = fopen(path, "w");
    if (!f) return 5;
    
    fprintf(f, "{\n  \"histogram\": [");
    for (int i = 0; i < 256; i++) {
        if (i > 0) fprintf(f, ",");
        if (i % 16 == 0) fprintf(f, "\n    ");
        fprintf(f, "%d", hist[i]);
    }
    fprintf(f, "\n  ],\n  \"cumulative\": [");
    for (int i = 0; i < 256; i++) {
        if (i > 0) fprintf(f, ",");
        if (i % 16 == 0) fprintf(f, "\n    ");
        fprintf(f, "%d", cumul[i]);
    }
    fprintf(f, "\n  ]\n}\n");
    fclose(f);
    return 0;
}

/* stats : statistiques globales */
static int algo_stats(const Image *im, const char *out_dir, Param *ps, int np) {
    const char *channel = param_get(ps, np, "channel", "gray");
    int ch = 0;
    
    if (strcmp(channel, "r") == 0) ch = 0;
    else if (strcmp(channel, "g") == 0) ch = 1;
    else if (strcmp(channel, "b") == 0) ch = 2;
    
    if (im->c == 1 && ch > 0) {
        fprintf(stderr, "cannot extract channel %s from grayscale image\n", channel);
        return 4;
    }
    
    /* Collecte des valeurs */
    int n = im->w * im->h;
    int *values = malloc(n * sizeof(int));
    if (!values) return 5;
    
    double sum = 0.0;
    int min_val = 255, max_val = 0;
    
    for (int y = 0; y < im->h; y++) {
        for (int x = 0; x < im->w; x++) {
            int val;
            if (im->c == 3 && strcmp(channel, "gray") == 0) {
                int r = im->px[(y * im->w + x) * 3 + 0];
                int g = im->px[(y * im->w + x) * 3 + 1];
                int b = im->px[(y * im->w + x) * 3 + 2];
                val = (int)(0.299 * r + 0.587 * g + 0.114 * b + 0.5);
                if (val > 255) val = 255;
            } else {
                val = im->px[(y * im->w + x) * im->c + ch];
            }
            values[y * im->w + x] = val;
            sum += val;
            if (val < min_val) min_val = val;
            if (val > max_val) max_val = val;
        }
    }
    
    double mean = sum / n;
    
    /* Écart-type */
    double var_sum = 0.0;
    for (int i = 0; i < n; i++) {
        double diff = values[i] - mean;
        var_sum += diff * diff;
    }
    double stddev = sqrt(var_sum / n);
    
    /* Médiane via histogramme 256 bins : O(n) au lieu de O(n²).
       Les valeurs sont dans 0..255, le résultat est identique au tri. */
    int hist[256] = {0};
    for (int i = 0; i < n; i++) {
        hist[values[i] & 0xFF]++;
    }
    int target_lo = (n - 1) / 2;
    int target_hi = n / 2;
    int cumulative = 0, v_lo = 0, v_hi = 0;
    for (int v = 0; v < 256; v++) {
        if (cumulative <= target_lo && target_lo < cumulative + hist[v]) v_lo = v;
        if (cumulative <= target_hi && target_hi < cumulative + hist[v]) v_hi = v;
        cumulative += hist[v];
    }
    double median = (v_lo + v_hi) / 2.0;
    
    free(values);
    
    /* Écriture JSON */
    char path[1024];
    snprintf(path, sizeof(path), "%s/stats.json", out_dir);
    FILE *f = fopen(path, "w");
    if (!f) return 5;
    
    fprintf(f, "{\n");
    fprintf(f, "  \"mean\": %.2f,\n", mean);
    fprintf(f, "  \"min\": %d,\n", min_val);
    fprintf(f, "  \"max\": %d,\n", max_val);
    fprintf(f, "  \"stddev\": %.2f,\n", stddev);
    fprintf(f, "  \"median\": %.2f,\n", median);
    fprintf(f, "  \"range\": %d\n", max_val - min_val);
    fprintf(f, "}\n");
    fclose(f);
    return 0;
}

/* gray_from_rgb : conversion RGB vers gris */
static int algo_gray_from_rgb(const Image *im, const char *out_dir) {
    Image *out = img_new(im->w, im->h, 1);
    if (!out) return 5;
    
    if (im->c == 1) {
        /* Déjà en gris, copie simple */
        memcpy(out->px, im->px, im->w * im->h);
    } else {
        /* Conversion BT.601 */
        for (int y = 0; y < im->h; y++) {
            for (int x = 0; x < im->w; x++) {
                int r = im->px[(y * im->w + x) * 3 + 0];
                int g = im->px[(y * im->w + x) * 3 + 1];
                int b = im->px[(y * im->w + x) * 3 + 2];
                int gray = (int)(0.299 * r + 0.587 * g + 0.114 * b + 0.5);
                if (gray > 255) gray = 255;
                out->px[y * im->w + x] = (unsigned char)gray;
            }
        }
    }
    
    char path[1024];
    snprintf(path, sizeof(path), "%s/result.pgm", out_dir);
    int rc = img_write(path, out);
    img_free(out);
    return rc ? 0 : 5;
}

/* channel_extract : extraction de canal */
static int algo_channel_extract(const Image *im, const char *out_dir, Param *ps, int np) {
    if (im->c != 3) {
        fprintf(stderr, "channel_extract requires RGB image\n");
        return 4;
    }
    
    const char *channel = param_get(ps, np, "channel", "r");
    int ch = 0;
    if (strcmp(channel, "r") == 0) ch = 0;
    else if (strcmp(channel, "g") == 0) ch = 1;
    else if (strcmp(channel, "b") == 0) ch = 2;
    else {
        fprintf(stderr, "invalid channel: %s\n", channel);
        return 2;
    }
    
    Image *out = img_new(im->w, im->h, 1);
    if (!out) return 5;
    
    for (int y = 0; y < im->h; y++) {
        for (int x = 0; x < im->w; x++) {
            out->px[y * im->w + x] = im->px[(y * im->w + x) * 3 + ch];
        }
    }
    
    char path[1024];
    snprintf(path, sizeof(path), "%s/result.pgm", out_dir);
    int rc = img_write(path, out);
    img_free(out);
    return rc ? 0 : 5;
}

/* quantize : quantification */
static int algo_quantize(const Image *im, const char *out_dir, Param *ps, int np) {
    int err = 0;
    int bits = param_int(ps, np, "bits", 4, &err);
    if (err || bits < 1 || bits > 8) {
        fprintf(stderr, "invalid bits parameter: must be 1-8\n");
        return 2;
    }
    
    int levels = 1 << bits;  /* 2^bits */
    
    Image *out = img_new(im->w, im->h, 1);
    if (!out) return 5;
    
    for (int y = 0; y < im->h; y++) {
        for (int x = 0; x < im->w; x++) {
            int val;
            if (im->c == 3) {
                /* Conversion en gris d'abord */
                int r = im->px[(y * im->w + x) * 3 + 0];
                int g = im->px[(y * im->w + x) * 3 + 1];
                int b = im->px[(y * im->w + x) * 3 + 2];
                val = (int)(0.299 * r + 0.587 * g + 0.114 * b + 0.5);
            } else {
                val = im->px[y * im->w + x];
            }
            
            /* Quantification : q = round(v/255*(L-1)) * 255/(L-1) */
            int q = (int)((double)val / 255.0 * (levels - 1) + 0.5);
            int out_val = (int)((double)q * 255.0 / (levels - 1) + 0.5);
            if (out_val > 255) out_val = 255;
            
            out->px[y * im->w + x] = (unsigned char)out_val;
        }
    }
    
    char path[1024];
    snprintf(path, sizeof(path), "%s/result.pgm", out_dir);
    int rc = img_write(path, out);
    img_free(out);
    return rc ? 0 : 5;
}

/* downsample : sous-échantillonnage */
static int algo_downsample(const Image *im, const char *out_dir, Param *ps, int np) {
    int err = 0;
    int factor = param_int(ps, np, "factor", 2, &err);
    if (err || factor < 1 || factor > 16) {
        fprintf(stderr, "invalid factor parameter: must be 1-16\n");
        return 2;
    }
    
    int new_w = (im->w + factor - 1) / factor;  /* ceil(w/factor) */
    int new_h = (im->h + factor - 1) / factor;
    
    Image *out = img_new(new_w, new_h, 1);
    if (!out) return 5;
    
    for (int y = 0; y < new_h; y++) {
        for (int x = 0; x < new_w; x++) {
            int src_x = x * factor;
            int src_y = y * factor;
            
            if (src_x >= im->w) src_x = im->w - 1;
            if (src_y >= im->h) src_y = im->h - 1;
            
            int val;
            if (im->c == 3) {
                /* Conversion en gris */
                int r = im->px[(src_y * im->w + src_x) * 3 + 0];
                int g = im->px[(src_y * im->w + src_x) * 3 + 1];
                int b = im->px[(src_y * im->w + src_x) * 3 + 2];
                val = (int)(0.299 * r + 0.587 * g + 0.114 * b + 0.5);
            } else {
                val = im->px[src_y * im->w + src_x];
            }
            
            out->px[y * new_w + x] = (unsigned char)val;
        }
    }
    
    char path[1024];
    snprintf(path, sizeof(path), "%s/result.pgm", out_dir);
    int rc = img_write(path, out);
    img_free(out);
    return rc ? 0 : 5;
}

/* Dispatcher : appelle le bon algorithme */
static int dispatch(const char *algo, const Image *im, const char *out_dir, Param *ps, int np) {
    if (strcmp(algo, "info") == 0) return algo_info(im, out_dir);
    if (strcmp(algo, "histogram") == 0) return algo_histogram(im, out_dir, ps, np);
    if (strcmp(algo, "stats") == 0) return algo_stats(im, out_dir, ps, np);
    if (strcmp(algo, "gray_from_rgb") == 0) return algo_gray_from_rgb(im, out_dir);
    if (strcmp(algo, "channel_extract") == 0) return algo_channel_extract(im, out_dir, ps, np);
    if (strcmp(algo, "quantize") == 0) return algo_quantize(im, out_dir, ps, np);
    if (strcmp(algo, "downsample") == 0) return algo_downsample(im, out_dir, ps, np);
    
    fprintf(stderr, "unknown algorithm: %s\n", algo);
    return 2;
}

/* Selftest */
static int run_selftest(void) {
    fprintf(stderr, "selftest: creating test image...\n");
    
    /* Crée une image de test 4×4 */
    Image *test = img_new(4, 4, 1);
    if (!test) {
        fprintf(stderr, "selftest FAIL: cannot create image\n");
        return 1;
    }
    
    /* Remplit avec des valeurs */
    for (int i = 0; i < 16; i++) {
        test->px[i] = i * 16;
    }
    
    /* Test écriture/lecture */
    if (!img_write("/tmp/test_m01.pgm", test)) {
        fprintf(stderr, "selftest FAIL: cannot write\n");
        img_free(test);
        return 1;
    }
    
    Image *test2 = img_read("/tmp/test_m01.pgm");
    if (!test2) {
        fprintf(stderr, "selftest FAIL: cannot read back\n");
        img_free(test);
        return 1;
    }
    
    /* Vérifie dimensions */
    if (test2->w != 4 || test2->h != 4 || test2->c != 1) {
        fprintf(stderr, "selftest FAIL: dimensions mismatch\n");
        img_free(test);
        img_free(test2);
        return 1;
    }
    
    /* Vérifie contenu */
    int ok = 1;
    for (int i = 0; i < 16; i++) {
        if (test2->px[i] != test->px[i]) {
            ok = 0;
            break;
        }
    }
    
    img_free(test);
    img_free(test2);
    remove("/tmp/test_m01.pgm");
    
    if (ok) {
        fprintf(stderr, "selftest OK: all checks passed\n");
        return 0;
    } else {
        fprintf(stderr, "selftest FAIL: content mismatch\n");
        return 1;
    }
}

/* ==================== MAIN ==================== */

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <algo> --in <file> --out <dir> [--param k=v]...\n", argv[0]);
        fprintf(stderr, "       %s --list\n", argv[0]);
        fprintf(stderr, "       %s --help\n", argv[0]);
        fprintf(stderr, "       %s selftest\n", argv[0]);
        return 2;
    }
    
    /* Commandes spéciales */
    if (strcmp(argv[1], "--list") == 0) {
        printf("%s\n", MANIFEST_JSON);
        return 0;
    }
    
    if (strcmp(argv[1], "--help") == 0) {
        printf("Traitimg-m01 : Socle I/O, statistiques et conversions\n");
        printf("Voir manifest.json ou --list pour la liste des algorithmes.\n");
        return 0;
    }
    
    if (strcmp(argv[1], "selftest") == 0) {
        return run_selftest();
    }
    
    /* Parsing des arguments */
    const char *algo = argv[1];
    const char *in_path = NULL, *out_dir = NULL;
    Param ps[32];
    int np = 0;
    
    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--in") == 0 && i + 1 < argc) {
            in_path = argv[++i];
        } else if (strcmp(argv[i], "--out") == 0 && i + 1 < argc) {
            out_dir = argv[++i];
        } else if (strcmp(argv[i], "--param") == 0 && i + 1 < argc) {
            char *kv = argv[++i];
            char *eq = strchr(kv, '=');
            if (!eq || np >= 32) {
                fprintf(stderr, "bad --param: %s\n", kv);
                return 2;
            }
            size_t klen = (size_t)(eq - kv);
            if (klen >= sizeof(ps[0].name)) {
                fprintf(stderr, "param name too long\n");
                return 2;
            }
            memcpy(ps[np].name, kv, klen);
            ps[np].name[klen] = '\0';
            snprintf(ps[np].value, sizeof(ps[0].value), "%s", eq + 1);
            np++;
        } else {
            fprintf(stderr, "unknown argument: %s\n", argv[i]);
            return 2;
        }
    }
    
    if (!out_dir) {
        fprintf(stderr, "missing --out\n");
        return 2;
    }
    
    /* Crée le dossier de sortie */
    mkdir_p(out_dir);
    
    /* Charge l'image */
    Image *in = NULL;
    if (in_path) {
        in = img_read(in_path);
        if (!in) {
            fprintf(stderr, "cannot read %s\n", in_path);
            printf("{\"status\":\"error\",\"code\":3,\"message\":\"cannot read input image\"}\n");
            return 3;
        }
    } else {
        fprintf(stderr, "missing --in\n");
        return 2;
    }
    
    /* Exécute l'algorithme */
    int rc = dispatch(algo, in, out_dir, ps, np);
    img_free(in);
    
    /* Sortie JSON sur stdout */
    if (rc == 0) {
        printf("{\"status\":\"ok\",\"outputs\":[],\"ms\":0}\n");
    } else {
        printf("{\"status\":\"error\",\"code\":%d,\"message\":\"algorithm failed\"}\n", rc);
    }
    
    return rc;
}
