#!/bin/bash
# Regenerates every built-in font from Literata: the reader family (2-bit,
# compressed, four styles per size) and the 1-bit UI faces.

set -e

cd "$(dirname "$0")"

SRC=../builtinFonts/source/Literata
OUT=../builtinFonts

for size in 12 14 16 18; do
  for style in Regular Italic Bold BoldItalic; do
    font_name="literata_${size}_$(echo $style | tr '[:upper:]' '[:lower:]')"
    python fontconvert.py $font_name $size $SRC/Literata-${style}.ttf --2bit --compress --pnum --zopfli > $OUT/${font_name}.h
    echo "Generated $OUT/${font_name}.h"
  done
done

ui() { python fontconvert.py "serif_ui_$1" "$2" "$SRC/Literata-$3.ttf" > "$OUT/serif_ui_$1.h"; echo "Generated $OUT/serif_ui_$1.h"; }
ui body 15 Regular
ui body_bold 15 Bold
ui subtitle 13 Regular
ui subtitle_bold 13 Bold
ui small 10 Regular

echo ""
echo "Running compression verification..."
python verify_compression.py $OUT/
