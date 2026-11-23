import csv
import os
from collections import defaultdict

import matplotlib.pyplot as plt


PROJECT_ROOT = os.path.dirname(
    os.path.dirname(
        os.path.abspath(__file__)
    )
)

RESULT_DIR = os.path.join(
    PROJECT_ROOT,
    "benchmark_results"
)

SUMMARY_CSV = os.path.join(
    RESULT_DIR,
    "merkle_summary.csv"
)

PLOT_DIR = os.path.join(
    RESULT_DIR,
    "plots"
)

REPORT_FILE = os.path.join(
    RESULT_DIR,
    "benchmark_report.md"
)

os.makedirs(
    PLOT_DIR,
    exist_ok=True
)


# ============================================================
# Load benchmark summary
# ============================================================

rows = []

with open(
    SUMMARY_CSV,
    newline=""
) as file:

    reader = csv.DictReader(file)

    for row in reader:

        dataset_size = int(
            row["dataset_size"]
        )

        changed_files = int(
            row["changed_files"]
        )

        changed_percent = (
            changed_files
            / dataset_size
        ) * 100.0

        rows.append({
            "dataset_size":
                dataset_size,

            "changed_files":
                changed_files,

            "changed_percent":
                changed_percent,

            "trials":
                int(row["trials"]),

            "naive_hashes":
                int(row["naive_hashes"]),

            "optimized_recomputed":
                int(
                    row[
                        "optimized_recomputed"
                    ]
                ),

            "optimized_reused":
                int(
                    row[
                        "optimized_reused"
                    ]
                ),

            "hash_reduction":
                float(
                    row[
                        "hash_reduction_percent"
                    ]
                ),

            "naive_mean_ms":
                float(
                    row[
                        "naive_mean_ms"
                    ]
                ),

            "optimized_mean_ms":
                float(
                    row[
                        "optimized_mean_ms"
                    ]
                ),

            "naive_stddev_ms":
                float(
                    row[
                        "naive_stddev_ms"
                    ]
                ),

            "optimized_stddev_ms":
                float(
                    row[
                        "optimized_stddev_ms"
                    ]
                ),

            "mean_speedup":
                float(
                    row[
                        "mean_speedup"
                    ]
                )
        })


# ============================================================
# Group by repository size
# ============================================================

groups = defaultdict(list)

for row in rows:

    groups[
        row["dataset_size"]
    ].append(row)


for size in groups:

    groups[size].sort(
        key=lambda x:
            x["changed_percent"]
    )


# ============================================================
# GRAPH 1
# Speedup vs percentage of changed files
# ============================================================

plt.figure(
    figsize=(9, 6)
)

for size in sorted(groups):

    data = groups[size]

    x = [
        row["changed_percent"]
        for row in data
    ]

    y = [
        row["mean_speedup"]
        for row in data
    ]

    plt.plot(
        x,
        y,
        marker="o",
        label=f"{size} files"
    )

plt.xlabel(
    "Changed files (%)"
)

plt.ylabel(
    "Mean speedup (x)"
)

plt.title(
    "Incremental Merkle Speedup vs Change Ratio"
)

plt.legend()

plt.grid(
    True,
    alpha=0.3
)

plt.tight_layout()

plt.savefig(
    os.path.join(
        PLOT_DIR,
        "speedup_vs_change_ratio.png"
    ),
    dpi=200
)

plt.close()


# ============================================================
# GRAPH 2
# Hash recomputation reduction
# ============================================================

plt.figure(
    figsize=(9, 6)
)

for size in sorted(groups):

    data = groups[size]

    x = [
        row["changed_percent"]
        for row in data
    ]

    y = [
        row["hash_reduction"]
        for row in data
    ]

    plt.plot(
        x,
        y,
        marker="o",
        label=f"{size} files"
    )

plt.xlabel(
    "Changed files (%)"
)

plt.ylabel(
    "Hash recomputation reduction (%)"
)

plt.title(
    "Merkle Hash Recomputation Reduction"
)

plt.legend()

plt.grid(
    True,
    alpha=0.3
)

plt.tight_layout()

plt.savefig(
    os.path.join(
        PLOT_DIR,
        "hash_reduction_vs_change_ratio.png"
    ),
    dpi=200
)

plt.close()


# ============================================================
# GRAPH 3
# Naive vs optimized mean time
# Focus on one-file-change scenario
# ============================================================

one_change_rows = [
    row
    for row in rows
    if row["changed_files"] == 1
]

one_change_rows.sort(
    key=lambda x:
        x["dataset_size"]
)

sizes = [
    str(row["dataset_size"])
    for row in one_change_rows
]

naive_times = [
    row["naive_mean_ms"]
    for row in one_change_rows
]

optimized_times = [
    row["optimized_mean_ms"]
    for row in one_change_rows
]

x = list(
    range(
        len(sizes)
    )
)

width = 0.35

plt.figure(
    figsize=(9, 6)
)

plt.bar(
    [
        value - width / 2
        for value in x
    ],
    naive_times,
    width,
    label="Naive"
)

plt.bar(
    [
        value + width / 2
        for value in x
    ],
    optimized_times,
    width,
    label="Incremental"
)

plt.xticks(
    x,
    sizes
)

plt.xlabel(
    "Repository size (files)"
)

plt.ylabel(
    "Average build time (ms)"
)

plt.title(
    "Naive vs Incremental Merkle Build Time\n"
    "One File Changed"
)

plt.legend()

plt.tight_layout()

plt.savefig(
    os.path.join(
        PLOT_DIR,
        "naive_vs_incremental_one_change.png"
    ),
    dpi=200
)

plt.close()


# ============================================================
# Find important benchmark results
# ============================================================

best_speedup = max(
    rows,
    key=lambda row:
        row["mean_speedup"]
)

largest_repo_size = max(
    row["dataset_size"]
    for row in rows
)

largest_repo = [
    row
    for row in rows
    if row["dataset_size"]
       == largest_repo_size
]

largest_one_change = next(
    (
        row
        for row in largest_repo
        if row["changed_files"] == 1
    ),
    None
)

largest_ten_percent = next(
    (
        row
        for row in largest_repo
        if abs(
            row["changed_percent"]
            - 10.0
        ) < 0.001
    ),
    None
)


# ============================================================
# Generate Markdown report
# ============================================================

with open(
    REPORT_FILE,
    "w"
) as report:

    report.write(
        "# MiniGit++ Merkle Optimization Benchmark\n\n"
    )

    report.write(
        "## Experimental Setup\n\n"
    )

    report.write(
        "The benchmark compares a naive Merkle-tree "
        "implementation that recomputes all leaf and "
        "internal hashes with the incremental MiniGit++ "
        "implementation that reuses cached unchanged "
        "Merkle nodes.\n\n"
    )

    report.write(
        "Repository sizes tested: "
        + ", ".join(
            str(size)
            for size in sorted(groups)
        )
        + " files.\n\n"
    )

    report.write(
        "Each benchmark scenario was repeated "
        f"{rows[0]['trials']} times.\n\n"
    )

    report.write(
        "Correctness was verified by requiring the "
        "naive and optimized implementations to "
        "produce identical Merkle roots.\n\n"
    )

    report.write(
        "## Results\n\n"
    )

    report.write(
        "| Files | Changed | Change % | "
        "Naive Avg (ms) | Optimized Avg (ms) | "
        "Speedup | Hash Reduction |\n"
    )

    report.write(
        "|---:|---:|---:|---:|---:|---:|---:|\n"
    )

    for row in sorted(
        rows,
        key=lambda x: (
            x["dataset_size"],
            x["changed_files"]
        )
    ):

        report.write(
            f"| {row['dataset_size']} "
            f"| {row['changed_files']} "
            f"| {row['changed_percent']:.2f}% "
            f"| {row['naive_mean_ms']:.4f} "
            f"| {row['optimized_mean_ms']:.4f} "
            f"| {row['mean_speedup']:.2f}x "
            f"| {row['hash_reduction']:.2f}% |\n"
        )

    report.write(
        "\n## Key Findings\n\n"
    )

    report.write(
        f"- The highest observed average speedup was "
        f"**{best_speedup['mean_speedup']:.2f}x** "
        f"for {best_speedup['dataset_size']} files "
        f"with {best_speedup['changed_files']} "
        f"files changed.\n"
    )

    if largest_one_change:

        report.write(
            f"- For the largest tested repository "
            f"({largest_repo_size} files), changing "
            f"only one file reduced Merkle hash "
            f"recomputation by "
            f"**{largest_one_change['hash_reduction']:.2f}%** "
            f"and produced an average speedup of "
            f"**{largest_one_change['mean_speedup']:.2f}x**.\n"
        )

    if largest_ten_percent:

        report.write(
            f"- Even when 10% of the "
            f"{largest_repo_size}-file repository "
            f"changed, hash recomputation was reduced "
            f"by **{largest_ten_percent['hash_reduction']:.2f}%** "
            f"with an average speedup of "
            f"**{largest_ten_percent['mean_speedup']:.2f}x**.\n"
        )

    report.write(
        "- The benefit decreases as the percentage "
        "of changed files increases because fewer "
        "cached Merkle nodes can be reused.\n"
    )

    report.write(
        "- Timing improvements and hash-computation "
        "reductions measure MiniGit++ against its "
        "naive baseline implementation, not against "
        "Git itself.\n"
    )

    report.write(
        "\n## Conclusion\n\n"
    )

    report.write(
        "The experiments support the hypothesis that "
        "persistent Merkle caching can significantly "
        "reduce cryptographic hash recomputation when "
        "repository changes are sparse. The optimization "
        "preserves snapshot correctness because the naive "
        "and incremental implementations generate the "
        "same Merkle root for the same staged state.\n"
    )


# ============================================================
# Terminal summary
# ============================================================

print()
print(
    "MiniGit++ Benchmark Analysis"
)

print(
    "============================"
)

print()

print(
    "Best average speedup:"
)

print(
    f"{best_speedup['mean_speedup']:.2f}x "
    f"({best_speedup['dataset_size']} files, "
    f"{best_speedup['changed_files']} changed)"
)

if largest_one_change:

    print()

    print(
        f"{largest_repo_size} files / "
        "1 changed:"
    )

    print(
        "Hash reduction : "
        f"{largest_one_change['hash_reduction']:.2f}%"
    )

    print(
        "Mean speedup   : "
        f"{largest_one_change['mean_speedup']:.2f}x"
    )

print()

print(
    "Generated:"
)

print(
    REPORT_FILE
)

print(
    PLOT_DIR
)