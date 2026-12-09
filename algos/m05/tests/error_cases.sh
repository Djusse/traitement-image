# Cas d'erreur spécifiques (sourcé par run_tests.sh : expect_code, IMG, TMP disponibles)
expect_code 2 "convolve : ksize pair"              convolve --in "$IMG" --out "$TMP/e" --param ksize=4
expect_code 2 "convolve : ksize hors bornes"       convolve --in "$IMG" --out "$TMP/e" --param ksize=17
expect_code 2 "convolve : mauvais nombre de coefs" convolve --in "$IMG" --out "$TMP/e" --param ksize=5
expect_code 2 "convolve : coefficient non numérique" convolve --in "$IMG" --out "$TMP/e" --param kernel=0,0,0,0,a,0,0,0,0
expect_code 2 "convolve : bool invalide"           convolve --in "$IMG" --out "$TMP/e" --param normalize=oui
expect_code 2 "convolve : bord inconnu"            convolve --in "$IMG" --out "$TMP/e" --param border=wrap
expect_code 2 "mean : ksize pair"                  mean --in "$IMG" --out "$TMP/e" --param ksize=6
expect_code 2 "mean : ksize non entier"            mean --in "$IMG" --out "$TMP/e" --param ksize=3.5
expect_code 2 "gaussian : sigma hors bornes"       gaussian --in "$IMG" --out "$TMP/e" --param sigma=20
expect_code 2 "gaussian : sigma non numérique"     gaussian --in "$IMG" --out "$TMP/e" --param sigma=abc
expect_code 2 "gaussian_separable : ksize pair"    gaussian_separable --in "$IMG" --out "$TMP/e" --param ksize=8
expect_code 2 "sharpen : amount hors bornes"       sharpen --in "$IMG" --out "$TMP/e" --param amount=6
expect_code 2 "sharpen : ksize pair"               sharpen --in "$IMG" --out "$TMP/e" --param ksize=4
expect_code 2 "convolve : preset inconnu"           convolve --in "$IMG" --out "$TMP/e" --param preset=roberts
expect_code 4 "filter_rgb : image grise refusée"   filter_rgb --in "$IMG" --out "$TMP/e"
expect_code 2 "filter_rgb : filtre inconnu"        filter_rgb --in tests/images/color128.ppm --out "$TMP/e" --param filter=median
expect_code 2 "filter_rgb : ksize > 15 pour mean"  filter_rgb --in tests/images/color128.ppm --out "$TMP/e" --param filter=mean --param ksize=21
