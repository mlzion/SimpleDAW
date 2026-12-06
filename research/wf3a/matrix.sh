#!/usr/bin/env bash
set -euo pipefail
if [[ "$#" != 2 ]]; then
    echo "Usage: bash matrix.sh /path/to/FluidR3_GM.sf2 /path/to/new-result-directory" >&2
    exit 2
fi
bank=$(realpath "$1")
output=$(realpath -m "$2")
mkdir "$output"
cd "$(dirname "$0")"
c++ -O3 -std=c++17 -Wall -Wextra bench.cpp $(pkg-config --cflags --libs fluidsynth) -o "$output/bench"
header='rate,frames,tracks,callbacks,mean_us,p95_us,p99_us,max_us,deadline_us,overruns,baseline_rss_kib,preload_rss_kib,loaded_rss_kib,active_rss_kib,load_us,switch_us,peak_voices,tail_voices,nonfinite'
printf '%s\n' "$header" > "$output/fluidr3.csv"
printf '%s\n' "$header" > "$output/fluidr3-mixed.csv"
printf '%s\n' "$header" > "$output/fluidr3-musical.csv"
for rate in 44100 48000 96000; do
    for frames in 64 128 256 512; do
        for tracks in 1 4 8 16 24; do
            "$output/bench" "$bank" "$rate" "$frames" "$tracks" >> "$output/fluidr3.csv"
        done
        "$output/bench" "$bank" "$rate" "$frames" 8 mixed >> "$output/fluidr3-mixed.csv"
        "$output/bench" "$bank" "$rate" "$frames" 8 musical >> "$output/fluidr3-musical.csv"
    done
done
