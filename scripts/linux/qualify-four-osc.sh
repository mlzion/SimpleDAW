#!/usr/bin/env bash
# Run in the same Linux environment for both builds, with no concurrent build.
set -euo pipefail

baseline=$(realpath "${1:?Path to accepted source binary with B1Q harness}")
candidate=$(realpath "${2:?Path to versioned source binary with B1Q harness}")
output=$(realpath -m "${3:?Output directory}")
mkdir -p "$output"
lscpu > "$output/lscpu.txt"
if [[ -r /sys/fs/cgroup/cpu.max ]]; then
    cat /sys/fs/cgroup/cpu.max > "$output/cpu-quota.txt"
fi

for run in 1 2 3 4 5; do
    order=(baseline candidate)
    if (( run % 2 == 0 )); then
        order=(candidate baseline)
    fi
    for build in "${order[@]}"; do
        executable=${!build}
        for path in direct graph; do
            graph=0
            if [[ "$path" == graph ]]; then
                graph=1
            fi
            for edit in 0 1; do
                key="$build-$run-$path-edit$edit"
                xvfb-run -a env SIMPLEDAW_B1Q_GRAPH="$graph" SIMPLEDAW_B1Q_EDIT="$edit" \
                    SIMPLEDAW_B1Q_TRACE="$output/$key.trace.csv" \
                    "$executable" --4osc-qualify-benchmark > "$output/$key.log" 2>&1
                awk '/^path,|^(direct|graph),/' "$output/$key.log" > "$output/$key.csv"
                expected=28
                if (( edit == 1 )); then
                    expected=4
                fi
                test "$(wc -l < "$output/$key.csv")" -eq "$expected"
            done
        done
    done
done
