#!/bin/bash
# Regenerates every built-in font from Literata: the reader family and UI faces
# (all 2-bit, compressed, autohinted).

set -e

cd "$(dirname "$0")"

PYTHON="${PYTHON:-python3}"
if [ -x "../../../.venv/bin/python" ]; then
  PYTHON="../../../.venv/bin/python"
fi

SRC=../builtinFonts/source/Literata
OUT=../builtinFonts

gen() {
  local font_name="$1"
  local size="$2"
  local style="$3"
  "$PYTHON" fontconvert.py "$font_name" "$size" "$SRC/Literata-${style}.ttf" --2bit --compress --pnum --force-autohint --zopfli > "$OUT/${font_name}.h"
  echo "Generated $OUT/${font_name}.h"
}

pids=()
for size in 12 14 16 18; do
  for style in Regular Italic Bold BoldItalic; do
    font_name="literata_${size}_$(echo "$style" | tr '[:upper:]' '[:lower:]')"
    gen "$font_name" "$size" "$style" &
    pids+=($!)
  done
done

gen serif_ui_body 15 Regular & pids+=($!)
gen serif_ui_body_bold 15 Bold & pids+=($!)
gen serif_ui_subtitle 13 Regular & pids+=($!)
gen serif_ui_subtitle_bold 13 Bold & pids+=($!)
gen serif_ui_small 10 Regular & pids+=($!)

for pid in "${pids[@]}"; do
  wait "$pid"
done

echo ""
echo "Running compression verification..."
"$PYTHON" verify_compression.py "$OUT/"
