#!/bin/sh
# tools/sheet.sh out.jpg columns width a.jpg b.jpg ...   pictures side by side, for a look at many at once
out=$1; cols=$2; w=$3; shift 3
n=$#; rows=$(( (n + cols - 1) / cols )); in=""; f=""; i=0
for p in "$@"; do in="$in -i $p"; f="$f[$i:v]scale=$w:-2,setsar=1[s$i];"; i=$((i+1)); done
c=""; i=0; while [ $i -lt $n ]; do c="$c[s$i]"; i=$((i+1)); done
l=""; i=0; h=$(ffprobe -v error -select_streams v -show_entries stream=width,height -of csv=p=0 "$1" | awk -F, -v w=$w '{h=int(w*$2/$1); if (h%2) h++; print h}')
while [ $i -lt $n ]; do x=$(( (i % cols) * w )); y=$(( (i / cols) * h )); l="$l${l:+|}${x}_${y}"; i=$((i+1)); done
if [ $n -eq 1 ]; then ffmpeg -hide_banner -loglevel error -y $in -vf "scale=$w:-2" -q:v 3 $out; else ffmpeg -hide_banner -loglevel error -y $in -filter_complex "$f${c}xstack=inputs=$n:layout=$l:fill=black" -q:v 3 $out; fi
