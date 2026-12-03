#!/usr/bin/env python3
"""Plot naive and incremental Merkle benchmark timings from the summary CSV."""

from __future__ import annotations

import argparse
import csv
import math
from collections import defaultdict
from pathlib import Path

import matplotlib.pyplot as plt


REQUIRED_COLUMNS = {
    "dataset_size",
    "changed_files",
    "naive_mean_ms",
    "naive_stddev_ms",
    "optimized_mean_ms",
    "optimized_stddev_ms",
}


def load_summary(csv_path: Path) -> list[dict[str, float | int]]:
    """Load and validate benchmark summary rows."""
    try:
        stream = csv_path.open(newline="", encoding="utf-8")
    except OSError as exc:
        raise ValueError(f"Cannot open summary CSV '{csv_path}': {exc}") from exc

    with stream:
        reader = csv.DictReader(stream)
        columns = set(reader.fieldnames or ())
        missing = REQUIRED_COLUMNS - columns
        if missing:
            raise ValueError(
                "Summary CSV is missing required column(s): "
                + ", ".join(sorted(missing))
            )

        rows = []
        for line_number, row in enumerate(reader, start=2):
            try:
                size = int(row["dataset_size"])
                changed = int(row["changed_files"])
                naive_mean = float(row["naive_mean_ms"])
                naive_stddev = float(row["naive_stddev_ms"])
                optimized_mean = float(row["optimized_mean_ms"])
                optimized_stddev = float(row["optimized_stddev_ms"])
            except (TypeError, ValueError) as exc:
                raise ValueError(
                    f"Invalid numeric value on CSV line {line_number}"
                ) from exc

            values = (
                naive_mean,
                naive_stddev,
                optimized_mean,
                optimized_stddev,
            )
            if size <= 0 or changed < 0 or changed > size:
                raise ValueError(
                    f"Invalid dataset/change counts on CSV line {line_number}"
                )
            if not all(math.isfinite(value) for value in values):
                raise ValueError(
                    f"Non-finite timing value on CSV line {line_number}"
                )
            if naive_mean < 0 or optimized_mean < 0:
                raise ValueError(
                    f"Negative mean timing on CSV line {line_number}"
                )
            if naive_stddev < 0 or optimized_stddev < 0:
                raise ValueError(
                    f"Negative standard deviation on CSV line {line_number}"
                )

            rows.append(
                {
                    "dataset_size": size,
                    "changed_files": changed,
                    "changed_percent": changed / size * 100,
                    "naive_mean_ms": naive_mean,
                    "naive_stddev_ms": naive_stddev,
                    "optimized_mean_ms": optimized_mean,
                    "optimized_stddev_ms": optimized_stddev,
                }
            )

    if not rows:
        raise ValueError(f"No benchmark rows found in '{csv_path}'")
    return rows


def create_plot(rows: list[dict[str, float | int]], output_path: Path) -> None:
    """Create an error-bar plot grouped by repository size."""
    grouped = defaultdict(list)
    for row in rows:
        grouped[row["dataset_size"]].append(row)

    figure, axis = plt.subplots(figsize=(9, 6))
    for size in sorted(grouped):
        data = sorted(grouped[size], key=lambda item: item["changed_percent"])
        x_values = [row["changed_percent"] for row in data]

        axis.errorbar(
            x_values,
            [row["naive_mean_ms"] for row in data],
            yerr=[row["naive_stddev_ms"] for row in data],
            marker="o",
            capsize=3,
            linestyle="-",
            label=f"Naive · {size:,} files",
        )
        axis.errorbar(
            x_values,
            [row["optimized_mean_ms"] for row in data],
            yerr=[row["optimized_stddev_ms"] for row in data],
            marker="s",
            capsize=3,
            linestyle="--",
            label=f"Incremental · {size:,} files",
        )

    axis.set_xlabel("Changed files (%)")
    axis.set_ylabel("Mean build time (ms)")
    axis.set_title("Naive vs Incremental Merkle Build Time")
    axis.grid(True, alpha=0.3)
    axis.legend()
    figure.tight_layout()

    try:
        output_path.parent.mkdir(parents=True, exist_ok=True)
        figure.savefig(output_path, dpi=200, bbox_inches="tight")
    except OSError as exc:
        raise ValueError(f"Cannot write plot to '{output_path}': {exc}") from exc
    finally:
        plt.close(figure)


def main() -> int:
    project_root = Path(__file__).resolve().parent.parent
    parser = argparse.ArgumentParser(
        description=(
            "Plot naive and incremental Merkle build times from "
            "benchmark_results/merkle_summary.csv."
        )
    )
    parser.add_argument(
        "--input",
        type=Path,
        default=project_root / "benchmark_results" / "merkle_summary.csv",
        help="Path to merkle_summary.csv",
    )
    parser.add_argument(
        "--output",
        type=Path,
        default=project_root
        / "benchmark_results"
        / "plots"
        / "merkle_build_times.png",
        help="Destination PNG path",
    )
    args = parser.parse_args()

    try:
        rows = load_summary(args.input)
        create_plot(rows, args.output)
    except ValueError as exc:
        parser.error(str(exc))

    print(f"Plot saved to: {args.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
