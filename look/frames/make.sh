#!/bin/sh
# Stills for a slow slideshow: make.sh OUTDIR [WIDTH HEIGHT [PER_PATTERN]]. Mixed, so two in a row are never the same pattern.
# Run it where there is time to spare. Needs epoxy, EGL (Mesa) and ImageMagick.
set -eu
out=$1 w=${2:-1366} h=${3:-768} n=${4:-8}; here=$(cd "$(dirname "$0")" && pwd); mkdir -p "$out"; t=$(mktemp -d)
cc -O2 -Wall -Wextra "$here/frost-frame.c" -o "$t/ff" $(pkg-config --cflags --libs epoxy egl)
i=0
for k in $(seq "$n"); do
  for s in motion-halftone aurora-ribbons qr-cube-maze boku-city kaleidoscope-tunnel motion-halftone tie-dye red-forest plasma ricky plasma-lava sky-water-wave; do
    i=$((i + 1))
    "$t/ff" "$here/../../runtime/tie-dye-wallpaper/shaders/$s.fs" $((i * 37 + 11)).3 "$w" "$h" > "$t/f.ppm" || { echo "$s: skipped" >&2; continue; }
    convert "$t/f.ppm" -quality 90 "$out/$(printf %03d $i)-$s.jpg"
  done
done
rm -r "$t"; ls "$out" | wc -l
