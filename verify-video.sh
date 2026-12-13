#!/usr/bin/env bash
set -euo pipefail
dimensions=(200x120 160x120 200x240 360x120)
for i in 0 1 2 3; do
    file="build/layout$i.ts"
    result=$(ffprobe -v error -count_frames -select_streams v -show_entries stream=width,height,nb_read_frames -of csv=p=0:s=x "$file" | sed -n '1p')
    [[ "$result" = "${dimensions[$i]}x40" ]]
    ffmpeg -v error -xerror -i "$file" -f null -
    echo "Layout $i decoded 40 frames at ${dimensions[$i]}"
done
