#!/usr/bin/env bash
set -euo pipefail
exe=$1
models=$2
output=$3
a2="$models/A2.nam"
a1="$models/wavenet_a1_standard.nam"

printf 'kind,rate,block,channels,tracks,p95_us,p99_us,max_us,first_model_latency_samples,rss_delta_kib,prepare_ms,allocations,frees,locks\n' >"$output"
for rate in 44100 48000 96000; do
    for frames in 64 128 256 512; do
        for channels in 1 2; do
            for kind in full lite a1 plexi modern; do
                "$exe" "$kind" "$rate" "$frames" "$channels" 1 "$a2" "$a1" >>"$output"
            done
        done
    done
    for tracks in 8 16; do
        for kind in mixed-full mixed-lite mixed-plexi; do
            "$exe" "$kind" "$rate" 128 2 "$tracks" "$a2" "$a1" >>"$output"
        done
    done
done
for kind in full lite a1 plexi modern; do
    "$exe" "$kind" 48000 128 2 8 "$a2" "$a1" >>"$output"
done
