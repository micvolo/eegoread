#!/bin/sh
# CW2015 setup/read and ADC fallback on EEGO A4.
set -eu
cd "$(dirname "$0")"
BUILD_DIR=$(mktemp -d "${TMPDIR:-/tmp}/freeink-a4-battery.XXXXXX")
trap 'rm -rf "$BUILD_DIR"' EXIT
c++ -std=c++17 -Wall -Wextra -Werror \
  -DFREEINK_DEVICE_EEGO_A4=1 \
  -Istubs -I../../include -I../../../BoardConfig/include -I../../../BoardConfig/test/host/stubs \
  test_cw2015.cpp -o "$BUILD_DIR/test_cw2015"
"$BUILD_DIR/test_cw2015"
