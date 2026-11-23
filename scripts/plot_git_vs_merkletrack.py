#!/usr/bin/env python3
"""Git vs MerkleTrack: descriptive plots of measured add . timings.

Install: python3 -m pip install matplotlib
Run from project root:
    python3 scripts/plot_git_vs_merkletrack.py --show
Custom input:
    python3 plot_git_vs_merkletrack.py --csv path/to/git_comparison_controlled.csv

Required CSV columns: files,changed,trial,minigit_ms,git_ms
The existing minigit_ms field is displayed as MerkleTrack by default.
All rows are retained; summaries are calculated from raw trials.
This script does not establish fairness of the benchmark's experimental setup.
"""

import argparse
import csv
import math
import statistics as stats
from collections import defaultdict
from pathlib import Path


def load_data(path):
    groups, seen = defaultdict(list), set()
    with path.open(newline="", encoding="utf-8-sig") as handle:
        reader = csv.DictReader(handle)
        missing = {"files", "changed", "trial", "minigit_ms", "git_ms"} - set(reader.fieldnames or [])
        if missing:
            raise ValueError(f"Missing columns: {', '.join(sorted(missing))}. Use the RAW trial CSV.")
        for line, row in enumerate(reader, 2):
            try:
                n, k, trial = (int(row[f]) for f in ("files", "changed", "trial"))
                mini, git = float(row["minigit_ms"]), float(row["git_ms"])
                if n <= 0 or not 0 <= k <= n or trial < 1:
                    raise ValueError("invalid file count, changed count, or trial")
                if not all(math.isfinite(t) and t > 0 for t in (mini, git)):
                    raise ValueError("times must be finite and greater than zero")
                if (n, k, trial) in seen:
                    raise ValueError("duplicate workload/trial key")
                seen.add((n, k, trial))
                groups[n, k].append({"trial": trial, "mini": mini, "git": git})
            except (ValueError, TypeError) as exc:
                raise ValueError(f"Line {line}: {exc}") from exc
    if not groups:
        raise ValueError("CSV has no trial rows")
    for key, rows in groups.items():
        rows.sort(key=lambda r: r["trial"])
        if len(rows) < 2:
            raise ValueError(f"Workload {key} needs at least two trials for sample SD")
    return dict(sorted(groups.items()))


def summarize(groups):
    result = []
    for (n, k), rows in groups.items():
        item = {"files": n, "changed": k, "trials": len(rows)}
        for prefix in ("mini", "git"):
            values = [r[prefix] for r in rows]
            item[prefix + "_mean"] = stats.mean(values)
            item[prefix + "_median"] = stats.median(values)
            item[prefix + "_sd"] = stats.stdev(values)
        item["mean_time_ratio"] = item["mini_mean"] / item["git_mean"]
        item["median_time_ratio"] = item["mini_median"] / item["git_median"]
        result.append(item)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--csv", type=Path,
                        default=Path("benchmark_results/git_comparison_controlled.csv"))
    parser.add_argument("--output-dir", type=Path,
                        default=Path("benchmark_results/git_comparison_plots"))
    parser.add_argument("--project-name", default="MerkleTrack")
    parser.add_argument("--show", action="store_true", help="Display figures as well as saving them")
    args = parser.parse_args()
    try:
        groups = load_data(args.csv)
    except (OSError, ValueError) as exc:
        parser.error(str(exc))

    import matplotlib
    if not args.show:
        matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    plt.rcParams.update({"font.size": 10, "axes.spines.top": False,
                         "axes.spines.right": False})
    summary = summarize(groups)
    sizes = sorted({r["files"] for r in summary})
    series = (("mini", args.project_name, "#0072B2", "o"),
              ("git", "Git", "#D55E00", "s"))
    args.output_dir.mkdir(parents=True, exist_ok=True)
    labels = [f"{r['files']:,} / {r['changed']:,}" for r in summary]
    xs = list(range(len(summary)))

    def save(fig, name, note):
        fig.text(.5, .015, note, ha="center", fontsize=9)
        fig.tight_layout(rect=(0, .055, 1, .96))
        for extension in ("png", "pdf"):
            path = args.output_dir / f"{name}.{extension}"
            fig.savefig(path, dpi=300, bbox_inches="tight")
            print(f"Saved: {path}")
        if not args.show:
            plt.close(fig)

    def style(ax, ylabel):
        ax.set_ylabel(ylabel)
        ax.grid(axis="y", alpha=.25)
        ax.set_axisbelow(True)

    # 1: All workloads, one shared linear time axis. Show full SD error bars.
    fig, ax = plt.subplots(figsize=(max(11, len(summary) * .85), 6))
    for (prefix, name, color, _), offset in zip(series, (-.19, .19)):
        ax.bar([x + offset for x in xs], [r[prefix + "_mean"] for r in summary],
               width=.36, yerr=[r[prefix + "_sd"] for r in summary],
               capsize=3, color=color, label=name)
    ax.set_xticks(xs, labels, rotation=40, ha="right")
    ax.set_xlabel("Total files / changed files")
    ax.set_title(f"{args.project_name} vs Git: mean add . time")
    ax.axhline(0, color="gray", linewidth=.7)
    style(ax, "Mean time (ms; lower is better)")
    ax.legend()
    save(fig, "01_mean_and_sd", "Error bars = ±1 sample standard deviation, not confidence intervals. All workloads included.")

    # 2: Every trial and median. Panels make smaller repositories readable.
    fig, axes = plt.subplots(len(sizes), 1, figsize=(11, 3.4 * len(sizes)), squeeze=False)
    fig.suptitle(f"{args.project_name} vs Git: all trials and medians", fontsize=15)
    for ax, n in zip(axes[:, 0], sizes):
        workloads = [(k, rows) for (size, k), rows in groups.items() if size == n]
        for i, (k, rows) in enumerate(workloads):
            for (prefix, name, color, marker), offset in zip(series, (-.19, .19)):
                values = [r[prefix] for r in rows]
                jitter = [.16 * (j / (len(rows) - 1) - .5) for j in range(len(rows))]
                ax.scatter([i + offset + j for j in jitter], values, color=color,
                           marker=marker, alpha=.75, label=name if i == 0 else None)
                ax.hlines(stats.median(values), i + offset - .12,
                          i + offset + .12, color="black", linewidth=2)
        ax.set_xticks(range(len(workloads)), [f"{k}\n(n={len(rows)})" for k, rows in workloads])
        ax.set_xlabel("Changed files (categorical spacing); n = trials per tool")
        ax.set_title(f"{n:,} total files")
        ax.set_ylim(bottom=0)
        style(ax, "Time (ms; lower is better)")
        ax.legend()
    save(fig, "02_trials_and_medians", "Dots = raw measurements; black marks = medians. Y scales differ between panels; outliers retained.")

    # 3: Ratios on a log scale: reciprocal performance differences get equal space.
    fig, ax = plt.subplots(figsize=(max(11, len(summary) * .85), 6))
    for key, label, offset, color, marker in (
        ("mean_time_ratio", "Ratio of means", -.09, "#0072B2", "o"),
        ("median_time_ratio", "Ratio of medians", .09, "#D55E00", "s"),
    ):
        ax.scatter([x + offset for x in xs], [r[key] for r in summary],
                   label=label, color=color, marker=marker, s=45)
    ax.axhline(1, color="black", linestyle="--", label="Equal time")
    extent = max(abs(math.log2(r[key])) for r in summary
                 for key in ("mean_time_ratio", "median_time_ratio"))
    limit = max(1, math.ceil(extent + .2))
    ax.set_yscale("log", base=2)
    ax.set_ylim(2 ** -limit, 2 ** limit)
    ticks = [2 ** i for i in range(-limit, limit + 1)]
    ax.set_yticks(ticks, [f"{t:g}×" for t in ticks])
    ax.set_xticks(xs, labels, rotation=40, ha="right")
    ax.set_xlabel("Total files / changed files")
    ax.set_title(f"add . time ratio: {args.project_name} / Git")
    style(ax, "Execution-time ratio (log scale)")
    ax.legend()
    save(fig, "03_time_ratio", f"Below 1: {args.project_name} takes less time. Above 1: Git takes less time. Descriptive comparisons only.")

    # 4/5: Exact workload subsets. No floor rounding for the 10% condition.
    for name, title, predicate in (
        ("04_zero_changes", "No changed files", lambda r: r["changed"] == 0),
        ("05_ten_percent_changes", "Exactly 10% of files changed",
         lambda r: 10 * r["changed"] == r["files"]),
    ):
        subset = [r for r in summary if predicate(r)]
        if not subset:
            print(f"Skipped {name}: no matching workloads")
            continue
        fig, axes = plt.subplots(1, 2, figsize=(12, 5))
        fig.suptitle(f"{args.project_name} vs Git: {title}")
        for ax, metric in zip(axes, ("mean", "median")):
            for prefix, label, color, marker in series:
                ax.plot([r["files"] for r in subset], [r[prefix + "_" + metric] for r in subset],
                        marker=marker, color=color, label=label)
            ax.set_ylim(bottom=0)
            ax.set_xlabel("Total files")
            style(ax, f"{metric.title()} add . time (ms)")
            ax.legend()
        save(fig, name, "Lines connect measured repository sizes; they do not establish a complexity bound or bottleneck cause.")

    # 6: Changed-file effect at each fixed repository size, using numeric spacing.
    fig, axes = plt.subplots(len(sizes), 1, figsize=(11, 3.4 * len(sizes)), squeeze=False)
    fig.suptitle(f"{args.project_name} vs Git: changed-file effect", fontsize=15)
    for ax, n in zip(axes[:, 0], sizes):
        subset = [r for r in summary if r["files"] == n]
        for prefix, label, color, marker in series:
            ax.plot([r["changed"] for r in subset], [r[prefix + "_median"] for r in subset],
                    marker=marker, color=color, label=label)
        ax.set_title(f"{n:,} total files")
        ax.set_xlabel("Changed files")
        ax.set_ylim(bottom=0)
        style(ax, "Median add . time (ms)")
        ax.legend()
    save(fig, "06_changed_file_effect", "Y scales differ between panels. Lines connect measured workloads only.")

    with (args.output_dir / "recomputed_summary.csv").open("w", newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, fieldnames=list(summary[0]))
        writer.writeheader()
        writer.writerows(summary)
    print(f"\nValidated {sum(map(len, groups.values()))} trial rows across {len(summary)} workloads.")
    print(f"{'Files':>7} {'Changed':>8} {args.project_name + ' ms':>18} {'Git ms':>12} {'Mean ratio':>12}")
    for r in summary:
        print(f"{r['files']:7d} {r['changed']:8d} {r['mini_mean']:18.3f} {r['git_mean']:12.3f} {r['mean_time_ratio']:12.3f}")
    print("Results describe measured add . timings, not overall VCS performance or statistical significance.")
    if args.show:
        if matplotlib.get_backend().lower() == "agg":
            print("No interactive display available; open the saved PNG/PDF files.")
        plt.show()


if __name__ == "__main__":
    main()
