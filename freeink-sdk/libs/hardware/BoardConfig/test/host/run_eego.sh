#!/bin/sh
set -eu
cd "$(dirname "$0")"
BUILD_DIR=$(mktemp -d "${TMPDIR:-/tmp}/eego-profile.XXXXXX")
trap 'rm -rf "$BUILD_DIR"' EXIT
c++ -std=c++17 -Wall -Wextra -Werror -DFREEINK_DEVICE_EEGO_A4=1 \
  -Istubs -I../../include test_eego.cpp -o "$BUILD_DIR/profile"
"$BUILD_DIR/profile"
# Removed devices must not silently produce an A4 binary, alone or mixed.
for flags in "-DFREEINK_DEVICE_X4=1" "-DFREEINK_DEVICE_EEGO_A4=1 -DFREEINK_DEVICE_PICCO=1"; do
  if c++ -std=c++17 $flags -Istubs -I../../include -fsyntax-only \
      test_eego.cpp >"$BUILD_DIR/rejected.log" 2>&1; then
    echo "Unsupported device flags unexpectedly accepted: $flags" >&2
    exit 1
  fi
done
echo "EEGO A4 pin map, geometry, optional hardware and device guard passed"
