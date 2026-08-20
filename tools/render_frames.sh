#!/usr/bin/env bash
# Regenerate the frame previews in docs/ from Core/Inc/bongo_frames.h.
# Run from the project root:  ./tools/render_frames.sh
set -euo pipefail

mkdir -p docs
cc -std=c11 -I Core/Inc -o /tmp/render_frames tools/render_frames.c
/tmp/render_frames

# Convert the BMPs to PNG (macOS `sips`) and drop the intermediates.
for bmp in docs/frame_*.bmp; do
    png="${bmp%.bmp}.png"
    sips -s format png "$bmp" --out "$png" >/dev/null
    rm -f "$bmp"
    echo "wrote $png"
done
