#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "imgio.h"

#define MANIFEST_JSON \
"{\"schema\":1,\"group\":\"M07\",\"owner\":\"Emmanuella Mbiake\"," \
"\"binary\":\"traitimg-m07\",\"language\":\"c\",\"algorithms\":[]}"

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
        fprintf(stderr, "selftest: basic I/O check...\n");
        
        // Test lecture/écriture basique
        Image *test = img_read("tests/images/test_gray.pgm");
        if (!test) {
            fprintf(stderr, "FAIL: cannot read test image\n");
            return 1;
        }
        
        fprintf(stderr, "selftest: read OK (%dx%d, %d channels)\n", test->w, test->h, test->c);
        
        // Test écriture
        system("mkdir -p /tmp/m07_test");
        if (!img_write("/tmp/m07_test/test.pgm", test)) {
            fprintf(stderr, "FAIL: cannot write test image\n");
            img_free(test);
            return 1;
        }
        
        img_free(test);
        fprintf(stderr, "selftest: write OK\n");
        fprintf(stderr, "selftest: PASS\n");
        return 0;
    }

    fprintf(stderr, "error: unknown algorithm '%s'\n", argv[1]);
    printf("{\"status\":\"error\",\"code\":2,\"message\":\"unknown algorithm\"}\n");
    return 2;
}
