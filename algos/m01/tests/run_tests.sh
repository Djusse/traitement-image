#!/bin/bash
# Tests automatisés pour M01

set -e

BIN="../bin/traitimg-m01"
IMGS="./images"
OUT="/tmp/m01_tests"

echo "🧪 Lancement des tests M01..."

# Nettoyage
rm -rf "$OUT"
mkdir -p "$OUT"

# Vérification de la compilation
if [ ! -x "$BIN" ]; then
    echo "❌ Binaire non trouvé: $BIN"
    echo "   Exécutez ./build.sh d'abord"
    exit 1
fi

# Test 1: selftest
echo -n "  [1/10] selftest... "
if $BIN selftest > /dev/null 2>&1; then
    echo "✓"
else
    echo "✗ FAIL"
    exit 1
fi

# Test 2: --list (JSON valide)
echo -n "  [2/10] --list (JSON)... "
if $BIN --list | python3 -m json.tool > /dev/null 2>&1; then
    echo "✓"
else
    echo "✗ FAIL: JSON invalide"
    exit 1
fi

# Test 3: info (image grise)
echo -n "  [3/10] info (gris)... "
mkdir -p "$OUT/info_gray"
$BIN info --in "$IMGS/test_gray.pgm" --out "$OUT/info_gray" > /dev/null
if [ -f "$OUT/info_gray/info.json" ]; then
    # Vérifier que width=8, height=8
    if grep -q '"width": 8' "$OUT/info_gray/info.json" && grep -q '"height": 8' "$OUT/info_gray/info.json"; then
        echo "✓"
    else
        echo "✗ FAIL: dimensions incorrectes"
        exit 1
    fi
else
    echo "✗ FAIL: pas de sortie"
    exit 1
fi

# Test 4: info (image couleur)
echo -n "  [4/10] info (RGB)... "
mkdir -p "$OUT/info_rgb"
$BIN info --in "$IMGS/test_color.ppm" --out "$OUT/info_rgb" > /dev/null
if [ -f "$OUT/info_rgb/info.json" ]; then
    if grep -q '"channels": 3' "$OUT/info_rgb/info.json"; then
        echo "✓"
    else
        echo "✗ FAIL: channels != 3"
        exit 1
    fi
else
    echo "✗ FAIL"
    exit 1
fi

# Test 5: histogram
echo -n "  [5/10] histogram... "
mkdir -p "$OUT/histogram"
$BIN histogram --in "$IMGS/test_gray.pgm" --out "$OUT/histogram" --param channel=gray > /dev/null
if [ -f "$OUT/histogram/histogram.json" ] && grep -q '"histogram"' "$OUT/histogram/histogram.json"; then
    echo "✓"
else
    echo "✗ FAIL"
    exit 1
fi

# Test 6: stats
echo -n "  [6/10] stats... "
mkdir -p "$OUT/stats"
$BIN stats --in "$IMGS/test_gray.pgm" --out "$OUT/stats" --param channel=gray > /dev/null
if [ -f "$OUT/stats/stats.json" ] && grep -q '"mean"' "$OUT/stats/stats.json"; then
    echo "✓"
else
    echo "✗ FAIL"
    exit 1
fi

# Test 7: gray_from_rgb
echo -n "  [7/10] gray_from_rgb... "
mkdir -p "$OUT/gray"
$BIN gray_from_rgb --in "$IMGS/test_color.ppm" --out "$OUT/gray" > /dev/null
if [ -f "$OUT/gray/result.pgm" ]; then
    # Vérifier que c'est bien P5 (gris)
    if head -c 2 "$OUT/gray/result.pgm" | grep -q "P5"; then
        echo "✓"
    else
        echo "✗ FAIL: pas P5"
        exit 1
    fi
else
    echo "✗ FAIL"
    exit 1
fi

# Test 8: channel_extract
echo -n "  [8/10] channel_extract... "
mkdir -p "$OUT/channel"
$BIN channel_extract --in "$IMGS/test_color.ppm" --out "$OUT/channel" --param channel=r > /dev/null
if [ -f "$OUT/channel/result.pgm" ]; then
    echo "✓"
else
    echo "✗ FAIL"
    exit 1
fi

# Test 9: quantize
echo -n "  [9/10] quantize... "
mkdir -p "$OUT/quantize"
$BIN quantize --in "$IMGS/test_gray.pgm" --out "$OUT/quantize" --param bits=2 > /dev/null
if [ -f "$OUT/quantize/result.pgm" ]; then
    echo "✓"
else
    echo "✗ FAIL"
    exit 1
fi

# Test 10: downsample
echo -n " [10/10] downsample... "
mkdir -p "$OUT/downsample"
$BIN downsample --in "$IMGS/test_gray.pgm" --out "$OUT/downsample" --param factor=2 > /dev/null
if [ -f "$OUT/downsample/result.pgm" ]; then
    # Image 8×8 / 2 = 4×4
    if head -n 2 "$OUT/downsample/result.pgm" | tail -n 1 | grep -q "4 4"; then
        echo "✓"
    else
        echo "✗ FAIL: dimensions incorrectes"
        exit 1
    fi
else
    echo "✗ FAIL"
    exit 1
fi

echo ""
echo "✅ Tous les tests sont passés (10/10)"
echo "   Résultats dans: $OUT"
