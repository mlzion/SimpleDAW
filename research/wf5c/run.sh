#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
source=$(realpath "$1")
out=$(realpath -m "$2")
mkdir -p "$out"
printf 'model,p95_ms,max_ms,object_bytes\n' > "$out/amps.csv"
for model in FireAmp LeadAmp MidAmp GrindAmp BassAmp Tube Drive BassDrive; do
    g++ -O3 -std=c++20 -Wno-multichar -I"$here" -I"$source" \
        "-DEFFECT=$model" "-DEFFECT_HEADER=\"$model.h\"" \
        "$here/probe.cpp" "$source/$model.cpp" "$source/${model}Proc.cpp" -o "$out/$model"
    printf '%s,' "$model" >> "$out/amps.csv"
    "$out/$model" "$out/$model.f32" >> "$out/amps.csv"
done
