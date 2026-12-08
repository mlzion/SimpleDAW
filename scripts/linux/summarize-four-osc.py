#!/usr/bin/env python3
"""Collate independent B1Q runs and summarize scenario-level variability."""
import argparse
import csv
from collections import defaultdict
from pathlib import Path
from statistics import median


def write_csv(path, rows):
    with path.open("w", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(rows[0]), lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("benchmark_directory", type=Path)
    parser.add_argument("output_directory", type=Path)
    args = parser.parse_args()
    rows = []
    for file in sorted(args.benchmark_directory.glob("*-*-*-edit[01].csv")):
        build, run, _, _ = file.stem.split("-")
        with file.open(newline="") as stream:
            rows.extend(dict(build=build, run=run, **row) for row in csv.DictReader(stream))
    if not rows:
        parser.error("no benchmark CSVs found")
    groups = defaultdict(list)
    keys = ("build", "path", "editing", "block", "instances", "lfos")
    for row in rows:
        groups[tuple(row[key] for key in keys)].append(row)
    expected = {
        (build, path, str(edit), str(block), str(instances), str(lfos))
        for build in ("baseline", "candidate")
        for path in ("direct", "graph")
        for edit in (0, 1)
        for block in (128, 256, 512)
        for instances in (1, 2, 4)
        for lfos in (0, 1, 2)
        if not edit or (instances, lfos) == (4, 2)
    }
    if set(groups) != expected:
        raise ValueError(f"missing scenarios {sorted(expected - groups.keys())}; unexpected {sorted(groups.keys() - expected)}")
    summary = []
    for group, samples in sorted(groups.items()):
        runs = {sample["run"] for sample in samples}
        if len(runs) != 5 or len(samples) != 5:
            raise ValueError(f"{group} has {len(samples)} rows from runs {sorted(runs)}")
        result = dict(zip(keys, group))
        for field in ("p50_us", "p95_us", "p99_us", "cpu_p99_us"):
            values = [float(sample[field]) for sample in samples]
            result[f"median_{field}"] = round(median(values), 3)
            if field == "p99_us":
                result["lowest_run_p99_us"] = min(values)
                result["highest_run_p99_us"] = max(values)
        result["max_us"] = max(float(sample["max_us"]) for sample in samples)
        result["cpu_max_us"] = max(float(sample["cpu_max_us"]) for sample in samples)
        for field in ("callbacks", "misses", "edit_batches"):
            result[field] = sum(int(sample[field]) for sample in samples)
        summary.append(result)
    args.output_directory.mkdir(parents=True, exist_ok=True)
    write_csv(args.output_directory / "callback-runs.csv", rows)
    write_csv(args.output_directory / "callback-summary.csv", summary)


if __name__ == "__main__":
    main()
