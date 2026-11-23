#!/bin/bash

set -e

PROJECT_ROOT="$(cd "$(dirname "$0")/.." && pwd)"

MINIGIT="$PROJECT_ROOT/build/minigit"

WORKSPACE="$PROJECT_ROOT/benchmark_vs_git_workspace"
RESULT_DIR="$PROJECT_ROOT/benchmark_results"

CSV="$RESULT_DIR/git_comparison.csv"

TRIALS=10

mkdir -p "$RESULT_DIR"

echo "files,changed,trial,minigit_ms,git_ms" > "$CSV"


measure_ms() {

    START=$(python3 - <<'PY'
import time
print(time.perf_counter_ns())
PY
)

    "$@" > /dev/null 2>&1

    END=$(python3 - <<'PY'
import time
print(time.perf_counter_ns())
PY
)

    python3 - <<PY
start = $START
end = $END
print((end - start) / 1_000_000)
PY
}


create_files() {

    DIRECTORY="$1"
    COUNT="$2"

    mkdir -p "$DIRECTORY"

    for ((i=1; i<=COUNT; i++))
    do
        printf "MiniGit benchmark file %06d\n" "$i" \
            > "$DIRECTORY/file_$i.txt"
    done
}


modify_files() {

    DIRECTORY="$1"
    COUNT="$2"

    for ((i=1; i<=COUNT; i++))
    do
        echo "changed benchmark content $RANDOM" \
            >> "$DIRECTORY/file_$i.txt"
    done
}


run_case() {

    FILE_COUNT="$1"
    CHANGED="$2"

    echo
    echo "======================================"
    echo "Files   : $FILE_COUNT"
    echo "Changed : $CHANGED"
    echo "======================================"

    CASE_DIR="$WORKSPACE/${FILE_COUNT}_${CHANGED}"

    MINI_REPO="$CASE_DIR/minigit_repo"
    GIT_REPO="$CASE_DIR/git_repo"

    rm -rf "$CASE_DIR"

    mkdir -p "$MINI_REPO"
    mkdir -p "$GIT_REPO"


    # ==========================================
    # Create identical datasets
    # ==========================================

    create_files "$MINI_REPO" "$FILE_COUNT"

    cp -R "$MINI_REPO/." "$GIT_REPO/"


    # ==========================================
    # Initialize MiniGit++
    # ==========================================

    cd "$MINI_REPO"

    "$MINIGIT" init > /dev/null

    "$MINIGIT" add . > /dev/null

    "$MINIGIT" commit -m "initial benchmark commit" \
        > /dev/null


    # ==========================================
    # Initialize Git
    # ==========================================

    cd "$GIT_REPO"

    git init -q

    git config user.email \
        "benchmark@example.com"

    git config user.name \
        "Benchmark"

    git add .

    git commit -q \
        -m "initial benchmark commit"


    # ==========================================
    # Benchmark trials
    # ==========================================

    for ((trial=1; trial<=TRIALS; trial++))
    do

        echo "Trial $trial / $TRIALS"

        # --------------------------------------
        # Restore clean starting state
        # --------------------------------------

        cd "$MINI_REPO"

        # Change requested files
        if [ "$CHANGED" -gt 0 ]
        then
            modify_files \
                "$MINI_REPO" \
                "$CHANGED"
        fi


        cd "$GIT_REPO"

        if [ "$CHANGED" -gt 0 ]
        then
            modify_files \
                "$GIT_REPO" \
                "$CHANGED"
        fi


        # --------------------------------------
        # MiniGit++ add .
        # --------------------------------------

        cd "$MINI_REPO"

        MINI_TIME=$(
            measure_ms \
                "$MINIGIT" \
                add .
        )


        # --------------------------------------
        # Git add .
        # --------------------------------------

        cd "$GIT_REPO"

        GIT_TIME=$(
            measure_ms \
                git \
                add .
        )


        echo \
"$FILE_COUNT,$CHANGED,$trial,$MINI_TIME,$GIT_TIME" \
            >> "$CSV"


        # --------------------------------------
        # Commit so next trial starts consistent
        # --------------------------------------

        cd "$MINI_REPO"

        "$MINIGIT" commit \
            -m "trial $trial" \
            > /dev/null


        cd "$GIT_REPO"

        git commit \
            -q \
            -m "trial $trial" \
            || true

    done
}


rm -rf "$WORKSPACE"

mkdir -p "$WORKSPACE"


# ==============================================
# Benchmark scenarios
# ==============================================

run_case 100 0
run_case 100 1
run_case 100 10

run_case 1000 0
run_case 1000 1
run_case 1000 10
run_case 1000 100

run_case 5000 0
run_case 5000 1
run_case 5000 10
run_case 5000 500


echo
echo "======================================"
echo "Benchmark complete"
echo "======================================"

echo "Results:"
echo "$CSV"