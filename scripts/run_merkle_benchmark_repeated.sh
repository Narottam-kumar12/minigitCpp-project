#!/bin/bash
set -euo pipefail

PROJECT_ROOT="$(cd "$(dirname "$0")/.." && pwd)"

# Optional: TRIALS=20 WARMUPS=3 bash scripts/run_merkle_benchmark_repeated.sh
python3 - "$PROJECT_ROOT" <<'PY'
import csv
import math
import os
import re
import shutil
import statistics as stats
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(sys.argv[1]).resolve()
BINARY = ROOT / "build" / "minigit"
RESULTS = ROOT / "benchmark_results"
SIZES = (100, 1000, 5000)
TRIALS = int(os.environ.get("TRIALS", "10"))
WARMUPS = int(os.environ.get("WARMUPS", "2"))
RAW_FIELDS = [
    "dataset_size", "changed_files", "trial", "roots_match",
    "naive_hashes", "optimized_recomputed", "optimized_reused",
    "hash_reduction_percent", "naive_time_ms", "optimized_time_ms",
    "speedup",
]
SUMMARY_FIELDS = [
    "dataset_size", "changed_files", "trials", "naive_hashes",
    "optimized_recomputed", "optimized_reused", "hash_reduction_percent",
    "naive_mean_ms", "naive_min_ms", "naive_max_ms", "naive_stddev_ms",
    "optimized_mean_ms", "optimized_min_ms", "optimized_max_ms",
    "optimized_stddev_ms", "mean_speedup",
    "naive_median_ms", "optimized_median_ms",
]
NUMBER = r"[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?"


def run(repo, *args):
    result = subprocess.run(
        [str(BINARY), *args], cwd=repo,
        capture_output=True, text=True,
    )
    if result.returncode != 0:
        raise RuntimeError(
            f"Command failed: minigit {' '.join(args)}\n"
            f"{result.stdout}\n{result.stderr}"
        )
    return result.stdout


def read_index(repo, size):
    entries = {}
    for line in (repo / ".minigit" / "index").read_text().splitlines():
        if not line.strip():
            continue
        parts = line.split(maxsplit=1)
        if len(parts) != 2:
            raise RuntimeError(f"Invalid index entry: {line!r}")
        digest, path = parts
        if path in entries:
            raise RuntimeError(f"Duplicate index path: {path}")
        entries[path] = digest
    expected = {f"data/file_{i}.txt" for i in range(1, size + 1)}
    if set(entries) != expected:
        missing = sorted(expected - set(entries))[:5]
        extra = sorted(set(entries) - expected)[:5]
        raise RuntimeError(
            f"Expected exactly {size} dataset entries; found {len(entries)}. "
            f"Missing: {missing}; extra: {extra}"
        )
    return entries


def integer_metric(output, label):
    pattern = rf"^\s*{re.escape(label)}\s*:\s*(\d+)\s*$"
    matches = re.findall(pattern, output, flags=re.MULTILINE)
    if len(matches) != 1:
        raise RuntimeError(f"Expected one integer metric: {label}")
    return int(matches[0])


def expected_hashes(size):
    total = size
    while size > 1:
        size = (size + 1) // 2
        total += size
    return total


def parse_output(output, size):
    clean = re.sub(r"\x1b\[[0-9;]*m", "", output)
    match = re.findall(r"^\s*Roots match\s*:\s*(\S+)\s*$",
                       clean, flags=re.MULTILINE)
    if match != ["YES"]:
        raise RuntimeError("Benchmark did not report Roots match: YES")
    times = {}
    section = None
    for line in clean.splitlines():
        if "Naive Merkle" in line:
            section = "naive"
        elif "Incremental Merkle" in line:
            section = "optimized"
        elif "Build time" in line and section:
            match = re.search(rf"Build time\s*:\s*({NUMBER})\s*ms\s*$", line)
            if not match or section in times:
                raise RuntimeError(f"Unexpected build-time line: {line}")
            times[section] = float(match.group(1))
    if set(times) != {"naive", "optimized"}:
        raise RuntimeError("Missing naive or optimized build time")
    if any(not math.isfinite(t) or t <= 0 for t in times.values()):
        raise RuntimeError("Build times must be finite and greater than zero")
    naive = integer_metric(clean, "Total hashes computed")
    recomputed = integer_metric(clean, "Total recomputed")
    reused = integer_metric(clean, "Total nodes reused")
    if naive != expected_hashes(size):
        raise RuntimeError(
            f"Unexpected full-tree hash count: {naive}; "
            f"expected {expected_hashes(size)} for {size} leaves. "
            "Check staged entries and the benchmark counting convention."
        )
    if recomputed + reused != naive:
        raise RuntimeError("Recomputed + reused does not equal full-tree count")
    return {
        "roots_match": "YES", "naive_hashes": naive,
        "optimized_recomputed": recomputed, "optimized_reused": reused,
        "hash_reduction_percent": 100 * (1 - recomputed / naive),
        "naive_time_ms": times["naive"],
        "optimized_time_ms": times["optimized"],
        "speedup": times["naive"] / times["optimized"],
    }


def summarize(size, changed, rows):
    fixed = ("naive_hashes", "optimized_recomputed", "optimized_reused")
    for key in fixed:
        if len({r[key] for r in rows}) != 1:
            raise RuntimeError(f"Inconsistent {key} across trials")
    result = {"dataset_size": size, "changed_files": changed,
              "trials": len(rows)}
    for key in (*fixed, "hash_reduction_percent"):
        result[key] = rows[0][key]
    for name in ("naive", "optimized"):
        values = [r[f"{name}_time_ms"] for r in rows]
        for metric, value in (
            ("mean", stats.mean(values)), ("median", stats.median(values)),
            ("min", min(values)), ("max", max(values)),
            ("stddev", stats.stdev(values)),
        ):
            result[f"{name}_{metric}_ms"] = value
    # Kept for compatibility: this column is the ratio of mean times.
    result["mean_speedup"] = (
        result["naive_mean_ms"] / result["optimized_mean_ms"]
    )
    return result


def write_csv(path, fields, rows):
    with path.open("w", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=fields)
        writer.writeheader()
        for row in rows:
            writer.writerow({
                key: f"{value:.9f}" if isinstance(value, float) else value
                for key, value in row.items()
            })


def main():
    if TRIALS < 2 or WARMUPS < 0:
        raise RuntimeError("TRIALS must be >= 2 and WARMUPS >= 0")
    if not BINARY.is_file() or not os.access(BINARY, os.X_OK):
        raise RuntimeError(f"Executable not found: {BINARY}")
    RESULTS.mkdir(parents=True, exist_ok=True)
    # A unique directory retains logs and prevents old run data being mixed in.
    runs = RESULTS / "merkle_runs"
    runs.mkdir(exist_ok=True)
    run_dir = Path(tempfile.mkdtemp(prefix="run_", dir=runs))
    print(f"Run directory: {run_dir}", flush=True)
    print(f"Measured trials: {TRIALS}; warmups: {WARMUPS}", flush=True)
    (run_dir / "run_info.txt").write_text(
        f"Binary: {BINARY}\nSizes: {SIZES}\nTrials: {TRIALS}\n"
        f"Warmups: {WARMUPS}\n"
        "One prepared repository per scenario; pre-change Merkle cache "
        "restored before every invocation.\n"
        "Warmups excluded; internal timing order is owned by benchmark-merkle.\n"
        "mean_speedup = naive mean time / optimized mean time.\n"
    )
    all_rows, summaries = [], []
    # Backups live beside the tested repo, never inside its working directory.
    with tempfile.TemporaryDirectory(prefix="minigit_merkle_") as temp:
        workspace = Path(temp)
        for size in SIZES:
            counts = sorted({0, 1, min(10, size), max(1, size // 10)})
            for changed in counts:
                repo = workspace / f"repo_{size}_{changed}"
                repo.mkdir()
                run(repo, "init")
                (repo / "data").mkdir()
                for i in range(1, size + 1):
                    (repo / "data" / f"file_{i}.txt").write_text(
                        f"MiniGit benchmark file {i}\n"
                    )
                run(repo, "add", "data", "--quiet")
                before = read_index(repo, size)
                run(repo, "write-tree-opt")
                cache = repo / ".minigit" / "cache" / "incremental_merkle"
                backup = workspace / f"cache_{size}_{changed}"
                shutil.copyfile(cache, backup)
                for i in range(1, changed + 1):
                    with (repo / "data" / f"file_{i}.txt").open("a") as f:
                        f.write(f"benchmark modification file={i}\n")
                # Execute the same staging command even in the zero-change case.
                run(repo, "add", "data", "--quiet")
                after = read_index(repo, size)
                changed_paths = {p for p in before if before[p] != after[p]}
                expected = {f"data/file_{i}.txt" for i in range(1, changed + 1)}
                if changed_paths != expected:
                    raise RuntimeError("Staged content changes differ from requested changes")
                print(f"\n{size} files | {changed} changed | index verified", flush=True)
                rows = []
                for iteration in range(WARMUPS + TRIALS):
                    warmup = iteration < WARMUPS
                    trial = iteration + 1 if warmup else iteration - WARMUPS + 1
                    kind = "warmup" if warmup else "trial"
                    shutil.copyfile(backup, cache)
                    output = run(repo, "benchmark-merkle")
                    log = run_dir / f"{size}_{changed}_{kind}_{trial}.txt"
                    log.write_text(output)
                    metrics = parse_output(output, size)
                    if changed == 0 and metrics["optimized_recomputed"] != 0:
                        raise RuntimeError("Unchanged snapshot unexpectedly recomputed nodes")
                    if not warmup:
                        row = {"dataset_size": size, "changed_files": changed,
                               "trial": trial, **metrics}
                        rows.append(row)
                        all_rows.append(row)
                        print(f"  Trial {trial:2d}/{TRIALS}: "
                              f"naive={metrics['naive_time_ms']:.4f} ms, "
                              f"optimized={metrics['optimized_time_ms']:.4f} ms", flush=True)
                summaries.append(summarize(size, changed, rows))
                # Checkpoint completed scenarios in this unique run directory.
                write_csv(run_dir / "merkle_trials.csv", RAW_FIELDS, all_rows)
                write_csv(run_dir / "merkle_summary.csv", SUMMARY_FIELDS, summaries)
    expected_rows = sum(len({0, 1, min(10, n), max(1, n // 10)}) for n in SIZES) * TRIALS
    if len(all_rows) != expected_rows:
        raise RuntimeError("Unexpected measured row count")
    # Publish conventional filenames only after the entire run succeeds.
    for name in ("merkle_trials.csv", "merkle_summary.csv"):
        destination = RESULTS / name
        if destination.exists():
            shutil.copy2(destination, run_dir / ("previous_" + name))
        temporary = run_dir / ("publish_" + name)
        shutil.copyfile(run_dir / name, temporary)
        os.replace(temporary, destination)
    print(f"\nCompleted: {len(summaries)} scenarios, {len(all_rows)} measured rows.")
    print(f"Raw CSV: {RESULTS / 'merkle_trials.csv'}")
    print(f"Summary: {RESULTS / 'merkle_summary.csv'}")
    print(f"Logs and previous CSV copies: {run_dir}")


try:
    main()
except Exception as error:
    print(f"ERROR: {error}", file=sys.stderr)
    sys.exit(1)
PY
