#!/bin/bash

set -euo pipefail

# ============================================================
# PATHS
# ============================================================

PROJECT_ROOT="$(cd "$(dirname "$0")/.." && pwd)"

MINIGIT="$PROJECT_ROOT/build/minigit"

WORKSPACE="$PROJECT_ROOT/benchmark_controlled_workspace"

RESULT_DIR="$PROJECT_ROOT/benchmark_results"

CSV="$RESULT_DIR/git_comparison_controlled.csv"

SUMMARY="$RESULT_DIR/git_comparison_controlled_summary.csv"

# ============================================================
# BENCHMARK CONFIG
# ============================================================

TRIALS=10

# These are independent warm-up trials.
# They are NOT included in final CSV.
WARMUPS=2

mkdir -p "$RESULT_DIR"

# ============================================================
# Validate MiniGit++
# ============================================================

if [ ! -x "$MINIGIT" ]; then
    echo "Error: MiniGit++ binary not found:"
    echo "$MINIGIT"
    exit 1
fi

echo "MiniGit++ binary:"
"$MINIGIT" --version

echo

# ============================================================
# Clean previous controlled workspace
# ============================================================

rm -rf "$WORKSPACE"

mkdir -p "$WORKSPACE"

# ============================================================
# CSV HEADER
# ============================================================

echo \
"files,changed,trial,minigit_ms,git_ms" \
> "$CSV"

# ============================================================
# CREATE IDENTICAL TEST FILES
# ============================================================

create_files() {

    local repo="$1"
    local file_count="$2"

    mkdir -p "$repo"

    local i

    for ((i=1; i<=file_count; i++)); do

        printf \
            "MiniGit benchmark file %06d\n" \
            "$i" \
            > "$repo/file_$(printf "%06d" "$i").txt"

    done
}

# ============================================================
# APPLY DETERMINISTIC CHANGES
# ============================================================

modify_files() {

    local repo="$1"
    local changed="$2"

    if [ "$changed" -eq 0 ]; then
        return
    fi

    local i

    for ((i=1; i<=changed; i++)); do

        printf \
            "\ncontrolled-change-%06d\n" \
            "$i" \
            >> "$repo/file_$(printf "%06d" "$i").txt"

    done
}

# ============================================================
# PREPARE MINIGIT++ REPOSITORY
# ============================================================

prepare_minigit_repo() {

    local repo="$1"
    local file_count="$2"

    create_files \
        "$repo" \
        "$file_count"

    (
        cd "$repo"

        "$MINIGIT" init \
            > /dev/null 2>&1

        # Initial staging populates:
        # - object store
        # - index
        # - metadata cache
        "$MINIGIT" add . --quiet \
            > /dev/null 2>&1

        "$MINIGIT" commit -m "baseline" \
            > /dev/null 2>&1

        # Run once more so baseline state is fully cached.
        "$MINIGIT" add . --quiet \
            > /dev/null 2>&1
    )
}

# ============================================================
# PREPARE GIT REPOSITORY
# ============================================================

prepare_git_repo() {

    local repo="$1"
    local file_count="$2"

    create_files \
        "$repo" \
        "$file_count"

    (
        cd "$repo"

        git init -q

        git config user.name \
            "Benchmark User"

        git config user.email \
            "benchmark@example.com"

        git add .

        git commit \
            -q \
            -m "baseline"

        # Warm baseline index/state.
        git add . \
            > /dev/null 2>&1
    )
}

# ============================================================
# TIME MINIGIT++
# ============================================================

time_minigit() {

    local repo="$1"

    python3 - "$MINIGIT" "$repo" <<'PY'
import subprocess
import sys
import time

binary = sys.argv[1]
repo = sys.argv[2]

start = time.perf_counter_ns()

subprocess.run(
    [binary, "add", ".", "--quiet"],
    cwd=repo,
    stdout=subprocess.DEVNULL,
    stderr=subprocess.DEVNULL,
    check=True
)

end = time.perf_counter_ns()

print((end - start) / 1_000_000.0)
PY
}

# ============================================================
# TIME REAL GIT
# ============================================================

time_git() {

    local repo="$1"

    python3 - "$repo" <<'PY'
import subprocess
import sys
import time

repo = sys.argv[1]

start = time.perf_counter_ns()

subprocess.run(
    ["git", "add", "."],
    cwd=repo,
    stdout=subprocess.DEVNULL,
    stderr=subprocess.DEVNULL,
    check=True
)

end = time.perf_counter_ns()

print((end - start) / 1_000_000.0)
PY
}

# ============================================================
# RUN ONE INDEPENDENT TRIAL
# ============================================================

run_trial() {

    local files="$1"
    local changed="$2"
    local trial="$3"
    local record="$4"

    local trial_root="$WORKSPACE/${files}_${changed}_${trial}"

    local minigit_repo="$trial_root/minigit_repo"
    local git_repo="$trial_root/git_repo"

    # --------------------------------------------------------
    # Create completely fresh repositories
    # --------------------------------------------------------

    prepare_minigit_repo \
        "$minigit_repo" \
        "$files"

    prepare_git_repo \
        "$git_repo" \
        "$files"

    # --------------------------------------------------------
    # Apply EXACT SAME changes outside timed region
    # --------------------------------------------------------

    modify_files \
        "$minigit_repo" \
        "$changed"

    modify_files \
        "$git_repo" \
        "$changed"

    local minigit_ms
    local git_ms

    # --------------------------------------------------------
    # Alternate execution order to reduce order bias
    # --------------------------------------------------------

    if (( trial % 2 == 1 )); then

        minigit_ms="$(
            time_minigit \
                "$minigit_repo"
        )"

        git_ms="$(
            time_git \
                "$git_repo"
        )"

    else

        git_ms="$(
            time_git \
                "$git_repo"
        )"

        minigit_ms="$(
            time_minigit \
                "$minigit_repo"
        )"

    fi

    # --------------------------------------------------------
    # Record measured trials only
    # --------------------------------------------------------

    if [ "$record" = "yes" ]; then

        echo \
"$files,$changed,$trial,$minigit_ms,$git_ms" \
            >> "$CSV"

        printf \
            "  Trial %2d | MiniGit++ %9.3f ms | Git %9.3f ms\n" \
            "$trial" \
            "$minigit_ms" \
            "$git_ms"

    fi

    # Remove this trial immediately.
    # Workspace does not grow to hundreds of MB.
    rm -rf "$trial_root"
}

# ============================================================
# RUN SCENARIO
# ============================================================

run_scenario() {

    local files="$1"
    local changed="$2"

    echo
    echo "============================================================"
    echo "Files   : $files"
    echo "Changed : $changed"
    echo "============================================================"

    # --------------------------------------------------------
    # Independent warmups
    # --------------------------------------------------------

    echo "Warm-up trials..."

    local w

    for ((w=1; w<=WARMUPS; w++)); do

        echo "  Warm-up $w/$WARMUPS"

        run_trial \
            "$files" \
            "$changed" \
            "$w" \
            "no"

    done

    # --------------------------------------------------------
    # Independent measured trials
    # --------------------------------------------------------

    echo "Measured trials..."

    local trial

    for ((trial=1; trial<=TRIALS; trial++)); do

        run_trial \
            "$files" \
            "$changed" \
            "$trial" \
            "yes"

    done
}

# ============================================================
# SCENARIOS
# ============================================================

run_scenario 100 0
run_scenario 100 1
run_scenario 100 10

run_scenario 1000 0
run_scenario 1000 1
run_scenario 1000 10
run_scenario 1000 100

run_scenario 5000 0
run_scenario 5000 1
run_scenario 5000 10
run_scenario 5000 500

# ============================================================
# CALCULATE SUMMARY
# ============================================================

python3 - "$CSV" "$SUMMARY" <<'PY'
import csv
import statistics
import sys
from collections import defaultdict

input_csv = sys.argv[1]
output_csv = sys.argv[2]

groups = defaultdict(
    lambda: {
        "minigit": [],
        "git": []
    }
)

with open(input_csv, newline="") as f:
    reader = csv.DictReader(f)

    for row in reader:

        key = (
            int(row["files"]),
            int(row["changed"])
        )

        groups[key]["minigit"].append(
            float(row["minigit_ms"])
        )

        groups[key]["git"].append(
            float(row["git_ms"])
        )

with open(
    output_csv,
    "w",
    newline=""
) as f:

    writer = csv.writer(f)

    writer.writerow([
        "files",
        "changed",

        "minigit_mean_ms",
        "minigit_median_ms",
        "minigit_stddev_ms",

        "git_mean_ms",
        "git_median_ms",
        "git_stddev_ms",

        "minigit_over_git_ratio"
    ])

    for key in sorted(groups):

        files, changed = key

        mg = groups[key]["minigit"]
        git = groups[key]["git"]

        mg_mean = statistics.mean(mg)
        mg_median = statistics.median(mg)
        mg_std = (
            statistics.stdev(mg)
            if len(mg) > 1
            else 0.0
        )

        git_mean = statistics.mean(git)
        git_median = statistics.median(git)
        git_std = (
            statistics.stdev(git)
            if len(git) > 1
            else 0.0
        )

        ratio = (
            mg_mean / git_mean
            if git_mean > 0
            else 0.0
        )

        writer.writerow([
            files,
            changed,

            f"{mg_mean:.3f}",
            f"{mg_median:.3f}",
            f"{mg_std:.3f}",

            f"{git_mean:.3f}",
            f"{git_median:.3f}",
            f"{git_std:.3f}",

            f"{ratio:.3f}"
        ])

print()
print("Controlled benchmark summary")
print("============================")

for key in sorted(groups):

    files, changed = key

    mg = groups[key]["minigit"]
    git = groups[key]["git"]

    mg_mean = statistics.mean(mg)
    mg_median = statistics.median(mg)

    git_mean = statistics.mean(git)
    git_median = statistics.median(git)

    print(
        f"{files:5d} files | "
        f"{changed:4d} changed | "
        f"MiniGit++ mean {mg_mean:8.2f} ms "
        f"median {mg_median:8.2f} ms | "
        f"Git mean {git_mean:8.2f} ms "
        f"median {git_median:8.2f} ms"
    )
PY

# ============================================================
# CLEAN EMPTY WORKSPACE
# ============================================================

rm -rf "$WORKSPACE"

echo
echo "============================================================"
echo "Benchmark complete"
echo "============================================================"
echo
echo "Raw CSV:"
echo "$CSV"
echo
echo "Summary CSV:"
echo "$SUMMARY"