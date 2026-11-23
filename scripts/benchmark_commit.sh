#!/bin/bash

set -euo pipefail

PROJECT_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
MINIGIT="$PROJECT_ROOT/build/minigit"

WORKSPACE="$PROJECT_ROOT/benchmark_commit_workspace"
RESULT_DIR="$PROJECT_ROOT/benchmark_results"

CSV="$RESULT_DIR/commit_benchmark.csv"

TRIALS=10

mkdir -p "$RESULT_DIR"

echo "files,changed,trial,commit_ms" > "$CSV"

rm -rf "$WORKSPACE"
mkdir -p "$WORKSPACE"

create_files() {

    local repo="$1"
    local count="$2"

    mkdir -p "$repo"

    for ((i=1; i<=count; i++)); do
        printf \
            "benchmark-file-%06d\n" \
            "$i" \
            > "$repo/file_$(printf "%06d" "$i").txt"
    done
}

modify_files() {

    local repo="$1"
    local changed="$2"

    for ((i=1; i<=changed; i++)); do
        printf \
            "\nchanged-%06d\n" \
            "$i" \
            >> "$repo/file_$(printf "%06d" "$i").txt"
    done
}

time_commit() {

    local repo="$1"
    local message="$2"

    python3 - "$MINIGIT" "$repo" "$message" <<'PY'
import subprocess
import sys
import time

binary = sys.argv[1]
repo = sys.argv[2]
message = sys.argv[3]

start = time.perf_counter_ns()

subprocess.run(
    [binary, "commit", "-m", message],
    cwd=repo,
    stdout=subprocess.DEVNULL,
    stderr=subprocess.DEVNULL,
    check=True
)

end = time.perf_counter_ns()

print((end - start) / 1_000_000.0)
PY
}

run_trial() {

    local files="$1"
    local changed="$2"
    local trial="$3"

    local repo="$WORKSPACE/${files}_${changed}_${trial}"

    create_files "$repo" "$files"

    (
        cd "$repo"

        "$MINIGIT" init \
            > /dev/null 2>&1

        "$MINIGIT" add . --quiet \
            > /dev/null 2>&1

        "$MINIGIT" commit -m "baseline" \
            > /dev/null 2>&1
    )

    modify_files "$repo" "$changed"

    (
        cd "$repo"

        "$MINIGIT" add . --quiet \
            > /dev/null 2>&1
    )

    commit_ms="$(
        time_commit \
            "$repo" \
            "benchmark-$trial"
    )"

    echo \
        "$files,$changed,$trial,$commit_ms" \
        >> "$CSV"

    printf \
        "%5d files | %4d changed | trial %2d | commit %9.3f ms\n" \
        "$files" \
        "$changed" \
        "$trial" \
        "$commit_ms"

    rm -rf "$repo"
}

run_scenario() {

    local files="$1"
    local changed="$2"

    echo
    echo "========================================"
    echo "Files   : $files"
    echo "Changed : $changed"
    echo "========================================"

    for ((trial=1; trial<=TRIALS; trial++)); do

        run_trial \
            "$files" \
            "$changed" \
            "$trial"
    done
}

run_scenario 100 1
run_scenario 100 10

run_scenario 1000 1
run_scenario 1000 10
run_scenario 1000 100

run_scenario 5000 1
run_scenario 5000 10
run_scenario 5000 500

echo
echo "Benchmark complete."
echo "CSV:"
echo "$CSV"