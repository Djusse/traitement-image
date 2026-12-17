#!/usr/bin/env bash
set -uo pipefail
cd "$(dirname "$0")/.."

echo "Running tests for M07..."

# Vérifier que le binaire existe
if [ ! -x bin/traitimg-m07 ]; then
    echo "ERROR: bin/traitimg-m07 not found. Run ./build.sh first."
    exit 1
fi

# Test selftest
echo "Test: selftest"
if bin/traitimg-m07 selftest 2>&1 | grep -q "PASS"; then
    echo "✓ selftest PASS"
else
    echo "✗ selftest FAIL"
    exit 1
fi

# Test --list
echo "Test: --list"
if bin/traitimg-m07 --list | grep -q "schema"; then
    echo "✓ --list PASS"
else
    echo "✗ --list FAIL"
    exit 1
fi

echo ""
echo "All tests passed!"
