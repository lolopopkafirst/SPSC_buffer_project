#!/usr/bin/env bash
# Run the benchmark suite several times and summarize medians across runs.
#
# Usage: scripts/bench.sh <label> [runs=3] [filter=.]
#   label   short name for this measurement, e.g. baseline-seqcst
#   runs    separate process runs (thread placement changes between runs on macOS)
#   filter  --benchmark_filter regex
#
# Variants run in random interleaved order: without it the first-registered
# variant was up to ~30% faster in an A/A test (results.md, 2026-12-10).
#
# Output: results/csv/<timestamp>_<label>_run<N>.csv and a summary on stdout.
set -euo pipefail
cd "$(dirname "$0")/.."

label=${1:?usage: scripts/bench.sh <label> [runs] [filter]}
runs=${2:-3}
filter=${3:-.}

hash=$(git rev-parse --short HEAD)
if ! git diff --quiet HEAD -- include bench tests CMakeLists.txt; then
    hash="${hash}-dirty"
fi
stamp=$(date +%Y%m%d-%H%M%S)
prefix="results/csv/${stamp}_${label}"
mkdir -p results/csv

cmake -B build -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build build -j --target spsc_bench >/dev/null

for r in $(seq 1 "$runs"); do
    ./build/spsc_bench \
        --benchmark_filter="$filter" \
        --benchmark_repetitions=10 \
        --benchmark_enable_random_interleaving=true \
        --benchmark_report_aggregates_only=true \
        --benchmark_min_warmup_time=0.5 \
        --benchmark_out="${prefix}_run${r}.csv" \
        --benchmark_out_format=csv >/dev/null 2>&1
done

python3 - "$prefix" "$runs" "$hash" "$label" <<'EOF'
import csv, sys

prefix, runs, commit, label = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4]

def load(path):
    with open(path) as f:
        lines = f.read().splitlines()
    start = next(i for i, l in enumerate(lines) if l.startswith("name,"))
    return list(csv.DictReader(lines[start:]))

medians, cvs = {}, {}
for r in range(1, runs + 1):
    for row in load(f"{prefix}_run{r}.csv"):
        name = row["name"].strip('"')
        if name.endswith("_median"):
            base = name[: -len("_median")]
            ips = float(row["items_per_second"]) / 1e6
            ns = float(row["real_time"]) if row["time_unit"] == "ns" else None
            medians.setdefault(base, []).append((ips, ns))
        elif name.endswith("_cv"):
            base = name[: -len("_cv")]
            cvs.setdefault(base, []).append(float(row["items_per_second"]) * 100)

print(f"label: {label}   commit: {commit}   runs: {runs}   csv: {prefix}_run*.csv")
print(f"{'benchmark':52} {'median per run (M items/s)':34} {'range':>15} {'max cv':>7}")
for base, vals in medians.items():
    ips = [v[0] for v in vals]
    per_run = "  ".join(f"{x:7.1f}" for x in ips)
    rng = f"{min(ips):.1f}–{max(ips):.1f}"
    cv = f"{max(cvs.get(base, [0])):.1f}%"
    extra = ""
    if vals[0][1] is not None:
        extra = "   ns: " + "  ".join(f"{v[1]:.2f}" for v in vals)
    print(f"{base:52} {per_run:34} {rng:>15} {cv:>7}{extra}")
EOF
