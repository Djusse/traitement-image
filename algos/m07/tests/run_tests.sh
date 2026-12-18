#!/usr/bin/env bash
set -uo pipefail
cd "$(dirname "$0")/.."

echo "=== Running M07 tests ==="

# Vérifier que le binaire existe
if [ ! -x bin/traitimg-m07 ]; then
    echo "ERROR: bin/traitimg-m07 not found. Run ./build.sh first."
    exit 1
fi

BIN=./bin/traitimg-m07
IMG=./tests/images/test_gray.pgm
TMP=$(mktemp -d)
fail=0
ok=0

# Test selftest
echo "Test 1: selftest"
if $BIN selftest 2>&1 | grep -q "PASS"; then
    echo "  ✓ PASS"
    ok=$((ok+1))
else
    echo "  ✗ FAIL"
    fail=$((fail+1))
fi

# Test --list
echo "Test 2: --list"
if $BIN --list | grep -q "schema"; then
    echo "  ✓ PASS"
    ok=$((ok+1))
else
    echo "  ✗ FAIL"
    fail=$((fail+1))
fi

# Test FFT
echo "Test 3: fft"
$BIN fft --in "$IMG" --out "$TMP/fft" 2>"$TMP/err"
if [ $? -eq 0 ] && [ -f "$TMP/fft/spectrum.pgm" ] && [ -f "$TMP/fft/fft_real.pgm" ] && [ -f "$TMP/fft/fft_imag.pgm" ] && [ -f "$TMP/fft/phase.pgm" ]; then
    echo "  ✓ PASS (4 files created)"
    ok=$((ok+1))
else
    echo "  ✗ FAIL"
    cat "$TMP/err"
    fail=$((fail+1))
fi

# Test IFFT
echo "Test 4: ifft (round-trip)"
$BIN ifft --in "$TMP/fft/fft_real.pgm" --out "$TMP/ifft" \
    --param imag="$TMP/fft/fft_imag.pgm" 2>"$TMP/err"
if [ $? -eq 0 ] && [ -f "$TMP/ifft/result.pgm" ]; then
    echo "  ✓ PASS"
    ok=$((ok+1))
else
    echo "  ✗ FAIL"
    cat "$TMP/err"
    fail=$((fail+1))
fi

# Test FFT shift
echo "Test 5: fft_shift"
$BIN fft_shift --in "$TMP/fft/spectrum.pgm" --out "$TMP/shift" 2>"$TMP/err"
if [ $? -eq 0 ] && [ -f "$TMP/shift/result.pgm" ]; then
    echo "  ✓ PASS"
    ok=$((ok+1))
else
    echo "  ✗ FAIL"
    cat "$TMP/err"
    fail=$((fail+1))
fi

# Test spectral_lowpass (gaussian)
echo "Test 6: spectral_lowpass (gaussian)"
$BIN spectral_lowpass --in "$IMG" --out "$TMP/lowpass_gauss" \
    --param cutoff=0.2 --param type=gaussian 2>"$TMP/err"
if [ $? -eq 0 ] && [ -f "$TMP/lowpass_gauss/result.pgm" ] && [ -f "$TMP/lowpass_gauss/mask.pgm" ]; then
    echo "  ✓ PASS (2 files created)"
    ok=$((ok+1))
else
    echo "  ✗ FAIL"
    cat "$TMP/err"
    fail=$((fail+1))
fi

# Test spectral_lowpass (ideal)
echo "Test 7: spectral_lowpass (ideal)"
$BIN spectral_lowpass --in "$IMG" --out "$TMP/lowpass_ideal" \
    --param cutoff=0.3 --param type=ideal 2>"$TMP/err"
if [ $? -eq 0 ] && [ -f "$TMP/lowpass_ideal/result.pgm" ]; then
    echo "  ✓ PASS"
    ok=$((ok+1))
else
    echo "  ✗ FAIL"
    cat "$TMP/err"
    fail=$((fail+1))
fi

# Test spectral_lowpass (butterworth)
echo "Test 8: spectral_lowpass (butterworth, order=2)"
$BIN spectral_lowpass --in "$IMG" --out "$TMP/lowpass_butter" \
    --param cutoff=0.25 --param type=butterworth --param order=2 2>"$TMP/err"
if [ $? -eq 0 ] && [ -f "$TMP/lowpass_butter/result.pgm" ]; then
    echo "  ✓ PASS"
    ok=$((ok+1))
else
    echo "  ✗ FAIL"
    cat "$TMP/err"
    fail=$((fail+1))
fi

# Test spectral_highpass (gaussian)
echo "Test 9: spectral_highpass (gaussian)"
$BIN spectral_highpass --in "$IMG" --out "$TMP/highpass_gauss" \
    --param cutoff=0.15 --param type=gaussian 2>"$TMP/err"
if [ $? -eq 0 ] && [ -f "$TMP/highpass_gauss/result.pgm" ] && [ -f "$TMP/highpass_gauss/mask.pgm" ]; then
    echo "  ✓ PASS (2 files created)"
    ok=$((ok+1))
else
    echo "  ✗ FAIL"
    cat "$TMP/err"
    fail=$((fail+1))
fi

# Test spectral_highpass (ideal)
echo "Test 10: spectral_highpass (ideal)"
$BIN spectral_highpass --in "$IMG" --out "$TMP/highpass_ideal" \
    --param cutoff=0.2 --param type=ideal 2>"$TMP/err"
if [ $? -eq 0 ] && [ -f "$TMP/highpass_ideal/result.pgm" ]; then
    echo "  ✓ PASS"
    ok=$((ok+1))
else
    echo "  ✗ FAIL"
    cat "$TMP/err"
    fail=$((fail+1))
fi

# Test spectral_highpass (butterworth)
echo "Test 11: spectral_highpass (butterworth, order=3)"
$BIN spectral_highpass --in "$IMG" --out "$TMP/highpass_butter" \
    --param cutoff=0.18 --param type=butterworth --param order=3 2>"$TMP/err"
if [ $? -eq 0 ] && [ -f "$TMP/highpass_butter/result.pgm" ]; then
    echo "  ✓ PASS"
    ok=$((ok+1))
else
    echo "  ✗ FAIL"
    cat "$TMP/err"
    fail=$((fail+1))
fi

rm -rf "$TMP"

echo ""
echo "=== Results ==="
echo "OK: $ok / 11"
echo "FAIL: $fail / 11"

[ "$fail" -eq 0 ]
