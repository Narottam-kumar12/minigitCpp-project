#!/bin/bash

set -e

# ============================================================
# MiniGit++ Large Scale Merkle Benchmark
# ============================================================

PROJECT_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
MINIGIT="$PROJECT_ROOT/build/minigit"

BENCH_ROOT="$PROJECT_ROOT/benchmark_workspace"

# Dataset sizes
SIZES=(100 1000 5000)

echo "=============================================="
echo " MiniGit++ Large Scale Merkle Benchmark"
echo "=============================================="
echo

# ------------------------------------------------------------
# Verify executable
# ------------------------------------------------------------

if [ ! -f "$MINIGIT" ]; then
    echo "Error: MiniGit++ executable not found."
    echo "Expected:"
    echo "$MINIGIT"
    exit 1
fi

# ------------------------------------------------------------
# Fresh benchmark workspace
# ------------------------------------------------------------

rm -rf "$BENCH_ROOT"
mkdir -p "$BENCH_ROOT"

for SIZE in "${SIZES[@]}"
do

    echo
    echo "=============================================="
    echo " Dataset Size: $SIZE files"
    echo "=============================================="

    REPO="$BENCH_ROOT/repo_$SIZE"

    mkdir -p "$REPO"

    cd "$REPO"

    # --------------------------------------------------------
    # Initialize MiniGit++ repository
    # --------------------------------------------------------

    "$MINIGIT" init

    # --------------------------------------------------------
    # Generate dataset
    # --------------------------------------------------------

    echo
    echo "Generating $SIZE files..."

    mkdir -p data

    for ((i=1; i<=SIZE; i++))
    do
        printf "MiniGit benchmark file %d\n" "$i" \
            > "data/file_$i.txt"
    done

    echo "Dataset generated."

    # --------------------------------------------------------
    # Initial staging
    # --------------------------------------------------------

    echo
    echo "Initial staging..."

    "$MINIGIT" add . > /dev/null

    # --------------------------------------------------------
    # Seed incremental Merkle cache
    # --------------------------------------------------------

    echo
    echo "Building initial Merkle cache..."

    "$MINIGIT" write-tree-opt > /dev/null

    # ========================================================
    # Scenario 1: 0 files changed
    # ========================================================

    echo
    echo "----------------------------------------------"
    echo "Scenario 1: 0 files changed"
    echo "----------------------------------------------"

    "$MINIGIT" benchmark-merkle

    # ========================================================
    # Scenario 2: 1 file changed
    # ========================================================

    echo
    echo "----------------------------------------------"
    echo "Scenario 2: 1 file changed"
    echo "----------------------------------------------"

    echo "changed content" \
        >> "data/file_1.txt"

    "$MINIGIT" add . > /dev/null

    "$MINIGIT" benchmark-merkle

    # ========================================================
    # Scenario 3: 10 files changed
    # ========================================================

    echo
    echo "----------------------------------------------"
    echo "Scenario 3: 10 files changed"
    echo "----------------------------------------------"

    LIMIT=10

    if [ "$SIZE" -lt 10 ]; then
        LIMIT="$SIZE"
    fi

    for ((i=1; i<=LIMIT; i++))
    do
        echo "changed again" \
            >> "data/file_$i.txt"
    done

    "$MINIGIT" add . > /dev/null

    "$MINIGIT" benchmark-merkle

    # ========================================================
    # Scenario 4: 10 percent changed
    # ========================================================

    echo
    echo "----------------------------------------------"
    echo "Scenario 4: 10% files changed"
    echo "----------------------------------------------"

    CHANGE_COUNT=$((SIZE / 10))

    if [ "$CHANGE_COUNT" -lt 1 ]; then
        CHANGE_COUNT=1
    fi

    for ((i=1; i<=CHANGE_COUNT; i++))
    do
        echo "ten percent modification" \
            >> "data/file_$i.txt"
    done

    "$MINIGIT" add . > /dev/null

    "$MINIGIT" benchmark-merkle

done

echo
echo "=============================================="
echo " Benchmark completed"
echo "=============================================="