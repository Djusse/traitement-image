#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "imgio.h"
#include "fft.h"

#define MANIFEST_JSON \
"{\"schema\":1,\"group\":\"M07\",\"owner\":\"Emmanuella Mbiake\"," \
"\"binary\":\"traitimg-m07\",\"language\":\"c\"," \
"\"algorithms\":[" \
"{\"id\":\"fft\",\"label\":\"Transformée de Fourier 2D\",\"chapter\":4," \
"\"summary\":\"FFT 2D avec zero-padding. Produit le spectre, la phase, et les parties réelle/imaginaire.\"," \
"\"status\":\"obligatoire\",\"input\":\"gray\"," \
"\"outputs\":[" \
"{\"file\":\"spectrum.pgm\",\"type\":\"gray\",\"label\":\"Spectre (log magnitude)\"}," \
"{\"file\":\"phase.pgm\",\"type\":\"gray\",\"label\":\"Phase\"}," \
"{\"file\":\"fft_real.pgm\",\"type\":\"gray\",\"label\":\"Partie réelle (paddée)\"}," \
"{\"file\":\"fft_imag.pgm\",\"type\":\"gray\",\"label\":\"Partie imaginaire (paddée)\"}" \
"],\"params\":[]}," \
"{\"id\":\"ifft\",\"label\":\"Transformée de Fourier inverse\",\"chapter\":4," \
"\"summary\":\"FFT inverse à partir des parties réelle et imaginaire, recadre au format d'origine.\"," \
"\"status\":\"obligatoire\",\"input\":\"gray\"," \
"\"outputs\":[{\"file\":\"result.pgm\",\"type\":\"gray\",\"label\":\"Image reconstruite\"}]," \
"\"params\":[{\"name\":\"imag\",\"label\":\"Partie imaginaire\",\"type\":\"image\"}]}," \
"{\"id\":\"fft_shift\",\"label\":\"Décalage FFT (centrage)\",\"chapter\":4," \
"\"summary\":\"Inverse les quadrants pour amener la fréquence nulle au centre.\"," \
"\"status\":\"obligatoire\",\"input\":\"gray\"," \
"\"outputs\":[{\"file\":\"result.pgm\",\"type\":\"gray\",\"label\":\"Image décalée\"}]," \
"\"params\":[]}," \
"{\"id\":\"spectral_lowpass\",\"label\":\"Filtre passe-bas spectral\",\"chapter\":4," \
"\"summary\":\"Supprime les hautes fréquences au-delà de cutoff (ideal, gaussian, butterworth).\"," \
"\"status\":\"obligatoire\",\"input\":\"gray\"," \
"\"outputs\":[" \
"{\"file\":\"result.pgm\",\"type\":\"gray\",\"label\":\"Image filtrée\"}," \
"{\"file\":\"mask.pgm\",\"type\":\"gray\",\"label\":\"Masque de filtrage\"}" \
"]," \
"\"params\":[" \
"{\"name\":\"cutoff\",\"label\":\"Fréquence de coupure\",\"type\":\"float\",\"default\":0.2,\"min\":0.01,\"max\":1.0}," \
"{\"name\":\"type\",\"label\":\"Type de filtre\",\"type\":\"enum\",\"values\":[\"ideal\",\"gaussian\",\"butterworth\"],\"default\":\"gaussian\"}," \
"{\"name\":\"order\",\"label\":\"Ordre (Butterworth)\",\"type\":\"int\",\"default\":2,\"min\":1,\"max\":10}" \
"]}" \
"," \
"{\"id\":\"spectral_highpass\",\"label\":\"Filtre passe-haut spectral\",\"chapter\":4," \
"\"summary\":\"Supprime les basses fréquences proches du centre. Fait ressortir les contours.\"," \
"\"status\":\"obligatoire\",\"input\":\"gray\"," \
"\"outputs\":[" \
"{\"file\":\"result.pgm\",\"type\":\"gray\",\"label\":\"Image filtrée\"}," \
"{\"file\":\"mask.pgm\",\"type\":\"gray\",\"label\":\"Masque de filtrage\"}" \
"]," \
"\"params\":[" \
"{\"name\":\"cutoff\",\"label\":\"Fréquence de coupure\",\"type\":\"float\",\"default\":0.2,\"min\":0.01,\"max\":1.0}," \
"{\"name\":\"type\",\"label\":\"Type de filtre\",\"type\":\"enum\",\"values\":[\"ideal\",\"gaussian\",\"butterworth\"],\"default\":\"gaussian\"}," \
"{\"name\":\"order\",\"label\":\"Ordre (Butterworth)\",\"type\":\"int\",\"default\":2,\"min\":1,\"max\":10}" \
"]}" \
"]}"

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

static double param_float(Param *ps, int n, const char *name, double def, int *err) {
    const char *v = param_get(ps, n, name, NULL);
    if (!v) return def;
    char *end;
    double val = strtod(v, &end);
    if (*end != '\0' || end == v) { *err = 1; return 0.0; }
    return val;
}

static FilterType parse_filter_type(const char *str) {
    if (!str) return FILTER_GAUSSIAN;
    if (strcmp(str, "ideal") == 0) return FILTER_IDEAL;
    if (strcmp(str, "butterworth") == 0) return FILTER_BUTTERWORTH;
    return FILTER_GAUSSIAN;
}

static void write_path(char *buf, size_t size, const char *dir, const char *file) {
    snprintf(buf, size, "%s/%s", dir, file);
}

/* === Algorithme FFT === */
static int algo_fft(const Image *in, const char *out_dir) {
    if (!in || in->c != 1) {
        fprintf(stderr, "fft: requires grayscale image\n");
        return 4;
    }
    
    // FFT 2D forward
    ComplexImage *ci = fft_2d_forward(in);
    if (!ci) {
        fprintf(stderr, "fft: FFT computation failed\n");
        return 5;
    }
    
    // Générer les 4 sorties
    char path[512];
    
    // 1. Spectrum
    Image *spectrum = img_new(ci->w, ci->h, 1);
    if (!spectrum) { complex_image_free(ci); return 5; }
    generate_spectrum(ci, spectrum);
    write_path(path, sizeof(path), out_dir, "spectrum.pgm");
    if (!img_write(path, spectrum)) {
        img_free(spectrum); complex_image_free(ci); return 5;
    }
    img_free(spectrum);
    
    // 2. Phase
    Image *phase = img_new(ci->w, ci->h, 1);
    if (!phase) { complex_image_free(ci); return 5; }
    generate_phase(ci, phase);
    write_path(path, sizeof(path), out_dir, "phase.pgm");
    if (!img_write(path, phase)) {
        img_free(phase); complex_image_free(ci); return 5;
    }
    img_free(phase);
    
    // 3 et 4. Real et Imag
    Image *real_img = img_new(ci->w, ci->h, 1);
    Image *imag_img = img_new(ci->w, ci->h, 1);
    if (!real_img || !imag_img) {
        img_free(real_img); img_free(imag_img); complex_image_free(ci); return 5;
    }
    generate_real_imag(ci, real_img, imag_img);
    
    write_path(path, sizeof(path), out_dir, "fft_real.pgm");
    if (!img_write(path, real_img)) {
        img_free(real_img); img_free(imag_img); complex_image_free(ci); return 5;
    }
    
    write_path(path, sizeof(path), out_dir, "fft_imag.pgm");
    if (!img_write(path, imag_img)) {
        img_free(real_img); img_free(imag_img); complex_image_free(ci); return 5;
    }
    
    img_free(real_img);
    img_free(imag_img);
    complex_image_free(ci);
    
    return 0;
}

/* === Algorithme IFFT === */
static int algo_ifft(const Image *real_img, const char *imag_path, 
                     const char *out_dir, int orig_w, int orig_h) {
    if (!real_img || real_img->c != 1) {
        fprintf(stderr, "ifft: requires grayscale image for real part\n");
        return 4;
    }
    
    // Lire la partie imaginaire
    Image *imag_img = img_read(imag_path);
    if (!imag_img || imag_img->c != 1) {
        fprintf(stderr, "ifft: cannot read imaginary part: %s\n", imag_path);
        img_free(imag_img);
        return 3;
    }
    
    if (real_img->w != imag_img->w || real_img->h != imag_img->h) {
        fprintf(stderr, "ifft: real and imag dimensions mismatch\n");
        img_free(imag_img);
        return 3;
    }
    
    // Reconstruire ComplexImage
    ComplexImage *ci = complex_image_new(real_img->w, real_img->h);
    if (!ci) {
        img_free(imag_img);
        return 5;
    }
    
    for (int y = 0; y < ci->h; y++) {
        for (int x = 0; x < ci->w; x++) {
            // Enlever le décalage +128
            ci->data[y * ci->w + x].real = img_get(real_img, x, y, 0) - 128.0;
            ci->data[y * ci->w + x].imag = img_get(imag_img, x, y, 0) - 128.0;
        }
    }
    
    img_free(imag_img);
    
    // IFFT 2D
    Image *result = fft_2d_inverse(ci, orig_w, orig_h);
    complex_image_free(ci);
    
    if (!result) {
        fprintf(stderr, "ifft: inverse FFT failed\n");
        return 5;
    }
    
    // Écrire le résultat
    char path[512];
    write_path(path, sizeof(path), out_dir, "result.pgm");
    if (!img_write(path, result)) {
        img_free(result);
        return 5;
    }
    
    img_free(result);
    return 0;
}

/* === Algorithme FFT_SHIFT === */
static int algo_fft_shift(const Image *in, const char *out_dir) {
    if (!in || in->c != 1) {
        fprintf(stderr, "fft_shift: requires grayscale image\n");
        return 4;
    }
    
    // Copier l'image
    Image *result = img_new(in->w, in->h, 1);
    if (!result) return 5;
    
    for (int y = 0; y < in->h; y++) {
        for (int x = 0; x < in->w; x++) {
            img_set(result, x, y, 0, img_get(in, x, y, 0));
        }
    }
    
    // Appliquer le shift
    fft_shift(result);
    
    // Écrire
    char path[512];
    write_path(path, sizeof(path), out_dir, "result.pgm");
    if (!img_write(path, result)) {
        img_free(result);
        return 5;
    }
    
    img_free(result);
    return 0;
}

/* === Algorithme SPECTRAL_LOWPASS === */
static int algo_spectral_lowpass(const Image *in, const char *out_dir,
                                  double cutoff, FilterType type, int order) {
    if (!in || in->c != 1) {
        fprintf(stderr, "spectral_lowpass: requires grayscale image\n");
        return 4;
    }
    
    // 1. FFT forward
    ComplexImage *ci = fft_2d_forward(in);
    if (!ci) {
        fprintf(stderr, "spectral_lowpass: FFT failed\n");
        return 5;
    }
    
    // 2. Créer le masque passe-bas
    Image *mask = create_lowpass_mask(ci->w, ci->h, cutoff, type, order);
    if (!mask) {
        complex_image_free(ci);
        return 5;
    }
    
    // 3. Sauvegarder le masque
    char path[512];
    write_path(path, sizeof(path), out_dir, "mask.pgm");
    if (!img_write(path, mask)) {
        img_free(mask);
        complex_image_free(ci);
        return 5;
    }
    
    // 4. Appliquer le masque dans le domaine fréquentiel
    apply_mask_to_complex(ci, mask);
    img_free(mask);
    
    // 5. FFT inverse
    Image *result = fft_2d_inverse(ci, in->w, in->h);
    complex_image_free(ci);
    
    if (!result) {
        fprintf(stderr, "spectral_lowpass: IFFT failed\n");
        return 5;
    }
    
    // 6. Sauvegarder le résultat
    write_path(path, sizeof(path), out_dir, "result.pgm");
    if (!img_write(path, result)) {
        img_free(result);
        return 5;
    }
    
    img_free(result);
    return 0;
}

/* === Algorithme SPECTRAL_HIGHPASS === */
static int algo_spectral_highpass(const Image *in, const char *out_dir,
                                   double cutoff, FilterType type, int order) {
    if (!in || in->c != 1) {
        fprintf(stderr, "spectral_highpass: requires grayscale image\n");
        return 4;
    }
    
    // 1. FFT forward
    ComplexImage *ci = fft_2d_forward(in);
    if (!ci) {
        fprintf(stderr, "spectral_highpass: FFT failed\n");
        return 5;
    }
    
    // 2. Créer le masque passe-haut
    Image *mask = create_highpass_mask(ci->w, ci->h, cutoff, type, order);
    if (!mask) {
        complex_image_free(ci);
        return 5;
    }
    
    // 3. Sauvegarder le masque
    char path[512];
    write_path(path, sizeof(path), out_dir, "mask.pgm");
    if (!img_write(path, mask)) {
        img_free(mask);
        complex_image_free(ci);
        return 5;
    }
    
    // 4. Appliquer le masque
    apply_mask_to_complex(ci, mask);
    img_free(mask);
    
    // 5. FFT inverse
    Image *result = fft_2d_inverse(ci, in->w, in->h);
    complex_image_free(ci);
    
    if (!result) {
        fprintf(stderr, "spectral_highpass: IFFT failed\n");
        return 5;
    }
    
    // 6. Sauvegarder le résultat
    write_path(path, sizeof(path), out_dir, "result.pgm");
    if (!img_write(path, result)) {
        img_free(result);
        return 5;
    }
    
    img_free(result);
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <algo> --in <file> --out <dir> [--param k=v]...\n", argv[0]);
        fprintf(stderr, "       %s --list\n", argv[0]);
        fprintf(stderr, "       %s --help\n", argv[0]);
        fprintf(stderr, "       %s selftest\n", argv[0]);
        return 2;
    }

    if (strcmp(argv[1], "--list") == 0) {
        fputs(MANIFEST_JSON, stdout);
        fputc('\n', stdout);
        return 0;
    }

    if (strcmp(argv[1], "--help") == 0) {
        printf("Traitimg-m07 : Transformée de Fourier et filtrage spectral\n");
        printf("Voir manifest.json ou --list pour la liste des algorithmes.\n");
        return 0;
    }

    if (strcmp(argv[1], "selftest") == 0) {
        fprintf(stderr, "selftest: basic FFT test...\n");
        
        // Test avec l'image de test existante
        Image *test = img_read("tests/images/test_gray.pgm");
        if (!test) {
            fprintf(stderr, "FAIL: cannot read test image\n");
            return 1;
        }
        
        fprintf(stderr, "selftest: image loaded (%dx%d)\n", test->w, test->h);
        
        // Test FFT forward
        ComplexImage *ci = fft_2d_forward(test);
        if (!ci) {
            fprintf(stderr, "FAIL: FFT forward failed\n");
            img_free(test);
            return 1;
        }
        
        fprintf(stderr, "selftest: FFT forward OK (padded to %dx%d)\n", ci->w, ci->h);
        
        // Test FFT inverse
        Image *result = fft_2d_inverse(ci, test->w, test->h);
        complex_image_free(ci);
        
        if (!result) {
            fprintf(stderr, "FAIL: FFT inverse failed\n");
            img_free(test);
            return 1;
        }
        
        fprintf(stderr, "selftest: FFT inverse OK\n");
        
        // Vérifier l'erreur sur quelques pixels
        double max_err = 0.0;
        int count = 0;
        for (int y = 0; y < test->h && count < 100; y++) {
            for (int x = 0; x < test->w && count < 100; x++) {
                double orig = img_get(test, x, y, 0);
                double recon = img_get(result, x, y, 0);
                double err = (orig > recon) ? (orig - recon) : (recon - orig);
                if (err > max_err) max_err = err;
                count++;
            }
        }
        
        img_free(test);
        img_free(result);
        
        fprintf(stderr, "selftest: max error on %d pixels = %.2f\n", count, max_err);
        
        if (max_err < 2.0) {
            fprintf(stderr, "selftest: PASS\n");
            return 0;
        } else {
            fprintf(stderr, "selftest: FAIL (error = %.2f > 2.0)\n", max_err);
            return 1;
        }
    }

    const char *algo = argv[1];
    const char *in_path = NULL, *out_dir = NULL;
    Param ps[32]; int np = 0;
    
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
    
    // Créer le dossier de sortie
    mkdir(out_dir, 0755);
    
    Image *in = NULL;
    if (in_path) {
        in = img_read(in_path);
        if (!in) {
            fprintf(stderr, "cannot read %s\n", in_path);
            return 3;
        }
    }
    
    int rc = 0;
    int err = 0;
    
    if (strcmp(algo, "fft") == 0) {
        rc = algo_fft(in, out_dir);
    } else if (strcmp(algo, "ifft") == 0) {
        const char *imag_path = param_get(ps, np, "imag", NULL);
        if (!imag_path) {
            fprintf(stderr, "ifft: missing param 'imag'\n");
            rc = 2;
        } else {
            rc = algo_ifft(in, imag_path, out_dir, in->w, in->h);
        }
    } else if (strcmp(algo, "fft_shift") == 0) {
        rc = algo_fft_shift(in, out_dir);
    } else if (strcmp(algo, "spectral_lowpass") == 0) {
        double cutoff = param_float(ps, np, "cutoff", 0.2, &err);
        const char *type_str = param_get(ps, np, "type", "gaussian");
        int order = param_int(ps, np, "order", 2, &err);
        
        if (err) {
            fprintf(stderr, "spectral_lowpass: invalid parameter type\n");
            rc = 2;
        } else if (cutoff < 0.01 || cutoff > 1.0) {
            fprintf(stderr, "spectral_lowpass: cutoff out of range [0.01, 1.0]\n");
            rc = 2;
        } else if (order < 1 || order > 10) {
            fprintf(stderr, "spectral_lowpass: order out of range [1, 10]\n");
            rc = 2;
        } else {
            FilterType type = parse_filter_type(type_str);
            rc = algo_spectral_lowpass(in, out_dir, cutoff, type, order);
        }
    } else if (strcmp(algo, "spectral_highpass") == 0) {
        double cutoff = param_float(ps, np, "cutoff", 0.2, &err);
        const char *type_str = param_get(ps, np, "type", "gaussian");
        int order = param_int(ps, np, "order", 2, &err);
        
        if (err) {
            fprintf(stderr, "spectral_highpass: invalid parameter type\n");
            rc = 2;
        } else if (cutoff < 0.01 || cutoff > 1.0) {
            fprintf(stderr, "spectral_highpass: cutoff out of range [0.01, 1.0]\n");
            rc = 2;
        } else if (order < 1 || order > 10) {
            fprintf(stderr, "spectral_highpass: order out of range [1, 10]\n");
            rc = 2;
        } else {
            FilterType type = parse_filter_type(type_str);
            rc = algo_spectral_highpass(in, out_dir, cutoff, type, order);
        }
    } else {
        fprintf(stderr, "unknown algorithm: %s\n", algo);
        rc = 2;
    }
    
    img_free(in);
    
    if (rc == 0) {
        printf("{\"status\":\"ok\",\"outputs\":[],\"ms\":0}\n");
    } else {
        printf("{\"status\":\"error\",\"code\":%d,\"message\":\"algorithm failed\"}\n", rc);
    }
    
    return rc;
}
