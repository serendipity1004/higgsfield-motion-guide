#!/usr/bin/env bash
# Mac and Linux: builds the renderer once, then makes guide.mp4 and one still per shot.
# Usage: ./make_guide.sh examples/perfume.shots
set -euo pipefail
cd "$(dirname "$0")"
FILM="${1:-examples/starter.shots}"
NAME="$(basename "$FILM" .shots)"
OUT="out/$NAME"
command -v ffmpeg >/dev/null || { echo "FFmpeg is missing. Ask Claude: 'Help me install FFmpeg'."; exit 1; }
if [ ! -x bin/motionguide ] || [ src/motionguide.cpp -nt bin/motionguide ]; then
  mkdir -p bin
  echo "Building the renderer..."
  c++ -O2 -std=c++17 -pthread src/motionguide.cpp -o bin/motionguide
fi
mkdir -p "$OUT/stills"
bin/motionguide "$FILM" --plan | tee "$OUT/plan.txt"
SIZE=$(awk '/^total:/{print $NF}' "$OUT/plan.txt")
FPS=$(awk '/^total:/{print $(NF-2)}' "$OUT/plan.txt")
bin/motionguide "$FILM" | ffmpeg -loglevel error -y -f rawvideo -pix_fmt rgb24 -s "$SIZE" -r "$FPS" -i - \
  -c:v libx264 -pix_fmt yuv420p -crf 16 "$OUT/guide.mp4"
awk 'NR>1 && !/^total:/{print $1, $5}' "$OUT/plan.txt" | while read -r shot mid; do
  ffmpeg -loglevel error -y -ss "$mid" -i "$OUT/guide.mp4" -frames:v 1 "$OUT/stills/$shot.png" </dev/null
done
echo "Done: $OUT/guide.mp4, $OUT/plan.txt and one still per shot in $OUT/stills/"
