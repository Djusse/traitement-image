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
