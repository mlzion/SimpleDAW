#!/usr/bin/env bash
set -euo pipefail
exe=$1
printf 'kind,rate,frames,channels,instances,oversampling_factor,sweep,p95_us,p99_us,max_us,latency_samples,rss_delta_kib,allocations,frees,locks\n'
for rate in 44100 48000 96000; do
    for frames in 64 128 512; do
        for channels in 1 2; do
            for kind in ts rat native-mid native-hard; do
                "$exe" bench "$kind" "$rate" "$frames" "$channels" 1 1 0
            done
        done
    done
    for kind in ts rat; do
        for stage in 0 1 2; do
            for sweep in 0 1; do
                "$exe" bench "$kind" "$rate" 128 2 8 "$stage" "$sweep"
            done
        done
    done
    for kind in native-mid native-hard; do
        for sweep in 0 1; do
            "$exe" bench "$kind" "$rate" 128 2 8 1 "$sweep"
        done
    done
done
