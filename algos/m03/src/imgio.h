#ifndef IMGIO_H
#define IMGIO_H

/* Image 8 bits : c = 1 (gris) ou 3 (RVB).
 * Les pixels sont stockés ligne par ligne, canal par canal :
 * index = (y * w + x) * c + ch
 * Origine en haut à gauche, x = colonne, y = ligne. */
typedef struct {
    int w, h, c;
    unsigned char *px;
} Image;

Image *img_new(int w, int h, int c);
void   img_free(Image *im);

/* Lecture : PGM P5/P2 (gris) ou PPM P6/P3 (couleur). NULL si erreur. */
Image *img_read(const char *path);

/* Écriture : P5 si c == 1, P6 si c == 3. Retourne 1 si succès. */
int    img_write(const char *path, const Image *im);

/* Accès : get renvoie la valeur brute, set arrondit et clampe sur 0..255. */
double img_get(const Image *im, int x, int y, int ch);
void   img_set(Image *im, int x, int y, int ch, double v);

/* Accès avec bordure "replicate" (le bord se répète). */
double img_get_border(const Image *im, int x, int y, int ch, int mode);

int    img_clampi(int v, int lo, int hi);

#endif
