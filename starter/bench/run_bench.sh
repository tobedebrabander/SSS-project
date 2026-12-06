#!/usr/bin/env bash
# Build bench.c in four configurations and report the median run time of each.
# Usage: bench/run_bench.sh [runs]     (from the project directory; default 15)
set -euo pipefail

RUNS=${1:-15}
if ! [[ $RUNS =~ ^[0-9]+$ ]] || [ "$RUNS" -lt 10 ]; then
    echo "run_bench.sh: runs must be a number >= 10" >&2
    exit 1
fi

CC=${CC:-gcc}
OUT=build/bench
CFLAGS="-std=gnu11 -Wall -Wextra -O2 -fno-omit-frame-pointer \
-fno-optimize-sibling-calls -falign-functions=16 -pthread -Ilibguard"

names=(none icall shadow-stack both)
flags=("-DGUARD_DISABLE" "-DGUARD_NO_SS" "-DGUARD_NO_ICALL" "")

mkdir -p "$OUT"
# libguard is the same for all; separate compilation, so no inlining.
$CC $CFLAGS -c libguard/guard.c -o "$OUT/guard.o"
for i in "${!names[@]}"; do
    $CC $CFLAGS ${flags[$i]} bench/bench.c "$OUT/guard.o" -o "$OUT/${names[$i]}" -ldl
    : > "$OUT/${names[$i]}.times"
done

# Interleave the configurations so that drift affects all of them equally.
for ((run = 0; run < RUNS; run++)); do
    for name in "${names[@]}"; do
        "$OUT/$name" >> "$OUT/$name.times"
    done
done

median() {
    sort -n "$1" | awk '{ v[NR] = $1 }
        END { print (NR % 2) ? v[(NR + 1) / 2] : (v[NR / 2] + v[NR / 2 + 1]) / 2 }'
}

echo "machine: $(uname -m), $($CC --version | head -1), $RUNS runs each"
base=$(median "$OUT/none.times")
printf '%-14s %10s %10s\n' configuration "median (s)" overhead
for name in "${names[@]}"; do
    m=$(median "$OUT/$name.times")
    awk -v n="$name" -v m="$m" -v b="$base" \
        'BEGIN { printf "%-14s %10.4f %9.1f%%\n", n, m, (m / b - 1) * 100 }'
done
