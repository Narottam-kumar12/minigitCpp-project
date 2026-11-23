# MiniGit++ / MerkleTrack

**A C++17 version-control experiment comparing MerkleTrack staging performance with Git.**

MiniGit++ is a Git-inspired version-control project. Its MerkleTrack implementation explores content hashing and Merkle-tree-based tracking, with benchmark scripts that compare staging (`add`) time against Git under controlled repository sizes and change counts.

> **Scope of the results:** The six figures supplied for this README report the measured `add`-time comparison between MerkleTrack and Git. They do not establish that MerkleTrack is faster for every workload, nor do they measure every Git operation.

---

## Benchmark results at a glance

The supplied experiment covers repositories containing **100, 1,000, and 5,000 files**, with different numbers of changed files. The trial-distribution figure shows **10 trials per tool and workload**. Timing is reported in milliseconds; lower is better.

The charts support a workload-dependent conclusion:

- **10% changed-file workloads:** MerkleTrack is lower in the plotted mean and median comparisons at all three tested repository sizes. The difference is modest at 5,000 files.
- **No-change and one-file-change workloads:** Git is substantially faster in the 1,000-file and 5,000-file cases shown. At 100 files, MerkleTrack is faster in the no-change case, while the one-file-change timings are relatively close.
- **Larger change counts:** The relative result changes with repository size and changed-file count. The plots should be read workload by workload rather than reduced to one overall winner.
- **Variation matters:** The mean-time chart includes error bars of ±1 sample standard deviation. The trial plot retains individual observations and marks medians, making spread and outliers visible.

These are observations from the supplied plots, not universal performance guarantees. Machine, compiler, filesystem, file sizes, cache state, and benchmark setup can all affect timings.

## Figures

The six supplied figures are:

| Figure | What it shows | How to read it |
|---|---|---|
| 1. Mean `add` time | MerkleTrack and Git mean time for every total-files / changed-files workload, with ±1 sample standard deviation | Compare bar heights; lower is better. Error bars are standard deviations, not confidence intervals. |
| 2. All trials and medians | Individual trial measurements and median marks, grouped by repository size | Dots/squares are raw trial measurements; black horizontal marks are medians. Each panel has its own y-axis scale. |
| 3. Time ratio | Ratio of MerkleTrack time to Git time, shown for means and medians | Below 1 means MerkleTrack took less time; above 1 means Git took less time. The y-axis is logarithmic. |
| 4. No changed files | Mean and median time for the zero-change workload as repository size increases | Shows that the relative staging cost changes with repository size. |
| 5. Exactly 10% changed | Mean and median time for the 10%-changed workload | MerkleTrack is lower in the three displayed repository-size comparisons. |
| 6. Changed-file effect | Median time as changed-file count increases, separately for 100-, 1,000-, and 5,000-file repositories | Lines connect measured workloads only; the panels use different y-axis scales. |

**Figure files:** The six plots were supplied in this ChatGPT conversation, but the PNG files have not yet been added to the GitHub repository. To display them directly on the GitHub README, add the original images under `docs/figures/` using these names, then uncomment or add the corresponding Markdown image links:

```text
docs/figures/figure-1-mean-add-time.png
docs/figures/figure-2-trials-and-medians.png
docs/figures/figure-3-time-ratio.png
docs/figures/figure-4-zero-changes.png
docs/figures/figure-5-ten-percent-changes.png
docs/figures/figure-6-changed-file-effect.png
```

Once those files are committed, use:

```markdown
![Mean add time with standard-deviation error bars](docs/figures/figure-1-mean-add-time.png)
![All trials and medians](docs/figures/figure-2-trials-and-medians.png)
![MerkleTrack to Git time ratio](docs/figures/figure-3-time-ratio.png)
![No changed files](docs/figures/figure-4-zero-changes.png)
![Exactly 10 percent changed](docs/figures/figure-5-ten-percent-changes.png)
![Effect of changed-file count](docs/figures/figure-6-changed-file-effect.png)
```

## What the experiment measures

The comparison focuses on the time required to stage repository changes using:

- **MerkleTrack** — the staging implementation in this project.
- **Git** — the reference Git command used by the controlled benchmark script.

The plotted workload labels are expressed as:

```text
total files / changed files
```

For example, `1,000 / 10` means a repository containing 1,000 files with 10 changed files in the workload.

The supplied figures describe the `add` operation only. They should not be interpreted as a comparison of commit creation, checkout, merge, storage size, end-to-end developer workflow, or all Git internals.

## Project capabilities

The project code and CLI include Git-inspired repository operations and Merkle-tree experiments, including:

- Repository initialization.
- File staging and content hashing.
- Content-addressed object storage.
- Commit and branch operations.
- Commit history traversal.
- Checkout and merge functionality.
- Merkle-tree generation.
- Optimized / incremental Merkle-tree operations.
- Benchmark and repository-statistics commands.

## Build

### Requirements

- C++17 compiler
- CMake
- OpenSSL development libraries
- Git and Bash for the Git-comparison benchmark
- Python 3 and Matplotlib for plotting

### macOS

Install dependencies:

```bash
brew install cmake openssl
```

Configure and build:

```bash
cmake -S . -B build -DOPENSSL_ROOT_DIR="$(brew --prefix openssl)"
cmake --build build -j
```

### Ubuntu / Debian

```bash
sudo apt update
sudo apt install -y build-essential cmake libssl-dev git python3 python3-pip
cmake -S . -B build
cmake --build build -j
```

The executable is expected at:

```text
build/minigit
```

## CLI quick reference

Run the executable from the directory you want to manage. The project CLI includes these operations:

```bash
minigit init
minigit add .
minigit add path/to/file.txt
minigit commit -m "Commit message"
minigit log
minigit branch
minigit checkout <branch-or-commit>
minigit merge <branch>
minigit write-tree
minigit write-tree-opt
minigit benchmark-merkle
minigit stats
```

If the executable is not on your `PATH`, invoke it as `./build/minigit` (or use its absolute path). Refer to the current CLI implementation for exact argument requirements.

## Running the Git comparison benchmark

The controlled Git comparison script is:

```bash
bash scripts/benchmark_vs_git_controlled.sh
```

The plotting script is:

```bash
python3 -m pip install matplotlib
python3 scripts/plot_git_vs_merkletrack.py
```

The plotting script expects a CSV with these columns:

```text
files,changed,trial,minigit_ms,git_ms
```

It produces six plots corresponding to the figure descriptions above, including mean and standard-deviation comparisons, trial distributions, time ratios, zero-change workloads, 10%-change workloads, and changed-file effects. It can also be directed to a specific input CSV and output directory using its command-line options.

## Running the Merkle-tree benchmark

The repository also contains scripts for the Merkle-tree benchmark and analysis. Build the executable first, then run the repeated benchmark script:

```bash
bash scripts/run_merkle_benchmark_repeated.sh
```

Generate its analysis report and plots:

```bash
python3 -m pip install matplotlib
python3 scripts/analyze_benchmark.py
```

The analysis script reads the Merkle summary CSV produced by the benchmark runner and generates a report and visualizations under `benchmark_results/`. Run the benchmark before running the analysis script; generated output files are not source-controlled unless explicitly added.

## Repository structure

```text
.
├── CMakeLists.txt
├── include/
├── src/
├── scripts/
│   ├── analyze_benchmark.py
│   ├── benchmark_vs_git_controlled.sh
│   ├── plot_git_vs_merkletrack.py
│   ├── run_merkle_benchmark.sh
│   └── run_merkle_benchmark_repeated.sh
├── demo/
└── LICENSE
```

## Interpretation and limitations

- The benchmark is a controlled experiment, not a general-purpose performance certification.
- Error bars in Figure 1 represent **±1 sample standard deviation**, not confidence intervals.
- Figure 2 shows the individual trials; outliers are retained.
- Figure 3 uses a logarithmic ratio axis. A ratio of 1 represents equal time.
- The trial-distribution panels use different y-axis scales; compare values within each panel.
- The changed-file-effect lines connect only the measured workloads. They do not prove a complexity bound or identify a bottleneck.
- Results depend on the tested machine and environment. Re-run the scripts on the target system before drawing conclusions about another machine.
- The figures focus on staging time; they do not establish overall superiority over Git.

## Future work

- Commit raw benchmark CSV files and generated plots alongside the scripts.
- Record machine, operating-system, compiler, and filesystem details with each run.
- Add automated correctness tests for repository operations and Merkle-root equivalence.
- Repeat benchmarks across additional file sizes and workload distributions.
- Add confidence intervals or other statistical analysis where appropriate.
- Add CI builds and regression tests.

## License

This project is distributed under the license in [LICENSE](LICENSE).
