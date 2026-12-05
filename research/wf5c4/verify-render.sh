#!/usr/bin/env bash
set -euo pipefail
exe=$1
models=$2
work=$3
for kind in full lite a1 plexi switch; do
    for suffix in '' '.repeat'; do
        "$exe" render "$kind" "$models/A2.nam" "$models/wavenet_a1_standard.nam" "$work/sample.f32" "$work/$kind$suffix.f32"
    done
    cmp "$work/$kind.f32" "$work/$kind.repeat.f32"
done
