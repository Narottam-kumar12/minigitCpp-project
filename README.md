# MiniGit++ / MerkleTrack

**A Git-inspired version control system in C++17, with a Merkle-tree staging engine benchmarked head-to-head against Git.**

MiniGit++ implements content-addressed storage, commits, branches, checkout and merge from scratch. **MerkleTrack** is its staging engine: it tracks files with a Merkle tree so that change detection can be incremental instead of rescanning everything. I benchmarked `add` against real Git across 100 / 1,000 / 5,000-file repositories and several change counts, with 10 trials per workload.

**TL;DR of the findings**
- MerkleTrack beats Git on `add` when about 10% of files changed, at all three repository sizes (modest margin at 5,000 files).
- Git is substantially faster on no-change and one-file-change workloads at 1,000 and 5,000 files. At 100 files MerkleTrack wins the no-change case.
- There is no single winner. The result depends on the workload, and the plots below show where each tool wins.

<!-- TODO: add one headline number, e.g. "X ms vs Y ms at 5,000 files / 500 changed" -->

---

## Contents

[Why this project](#why-this-project) · [Architecture](#architecture) · [Benchmarks](#benchmarks) · [Quick start](#quick-start) · [CLI](#cli) · [Reproducing results](#reproducing-results) · [Limitations](#limitations) · [Roadmap](#roadmap)

## Why this project

Git's internals are simple in principle (hash content, store objects, link them in a DAG), but the performance engineering is subtle. I built the core pieces myself to answer a concrete question: **does Merkle-tree-based change tracking make staging faster than Git's approach, and for which workloads?**

## Architecture

```mermaid
flowchart LR
    CLI[CLI] --> REPO[Repository]
    REPO --> OBJ[(Object store<br/>content-addressed, SHA)]
    REPO --> STAGE[Staging: MerkleTrack]
    STAGE --> MT[Merkle tree<br/>full + incremental update]
    REPO --> REFS[Branches / HEAD]
    REPO --> OPS[Commit · Log · Checkout · Merge]
```

| Component | Responsibility |
|---|---|
| Object store | Content-addressed blobs/trees/commits hashed with OpenSSL |
| MerkleTrack | Merkle tree over the working set; `write-tree` (full) and `write-tree-opt` (incremental) |
| Repository ops | init, add, commit, log, branch, checkout, merge |
| Benchmarks | Git comparison harness, Merkle full-vs-incremental benchmark, plotting/analysis scripts |

<!-- TODO: add a short "Design decisions" section: why Merkle tree, how incremental updates avoid rehashing unchanged subtrees, merge strategy -->

## Benchmarks

**Setup:** repositories of 100, 1,000 and 5,000 files; varying changed-file counts; 10 trials per tool per workload; `add` time in ms (lower is better). Workloads are labelled `total files / changed files`.

| Workload | Winner | Notes |
|---|---|---|
| No changes, 100 files | MerkleTrack | |
| No changes, 1,000 and 5,000 files | Git | Substantially faster |
| 1 changed file, 1,000 and 5,000 files | Git | Substantially faster; roughly close at 100 files |
| 10% changed, 100 / 1,000 / 5,000 files | MerkleTrack | Modest margin at 5,000 |

<!-- TODO: replace with a real table of mean / median ms and the MerkleTrack:Git ratio per workload -->

### Figures

![Mean add time with ±1 SD error bars](docs/figures/figure-1-mean-add-time.png)
*Mean `add` time per workload. Error bars are ±1 sample standard deviation.*

![All trials and medians](docs/figures/figure-2-trials-and-medians.png)
*Every raw trial plus medians. Each panel has its own y-axis scale.*

![MerkleTrack to Git time ratio](docs/figures/figure-3-time-ratio.png)
*Ratio of MerkleTrack to Git time (log axis). Below 1 means MerkleTrack is faster.*

![No changed files](docs/figures/figure-4-zero-changes.png)
*Zero-change workload as repository size grows.*

![Exactly 10 percent changed](docs/figures/figure-5-ten-percent-changes.png)
*10%-changed workload: MerkleTrack is lower at all three sizes.*

![Effect of changed-file count](docs/figures/figure-6-changed-file-effect.png)
*Median time vs changed-file count, per repository size.*

### What I take from this

Git is faster when almost nothing changed, and MerkleTrack is faster when a moderate fraction changed. **Hypothesis (not yet tested):** Git's index lets it skip unchanged files cheaply via cached metadata, while MerkleTrack pays tree-maintenance overhead that only pays off when there is more real work to share. Profiling the no-change path is the next experiment.

## Quick start

```bash
# macOS
brew install cmake openssl
cmake -S . -B build -DOPENSSL_ROOT_DIR="$(brew --prefix openssl)"

# Ubuntu / Debian
sudo apt install -y build-essential cmake libssl-dev git python3 python3-pip
cmake -S . -B build

cmake --build build -j
```

```bash
mkdir demo-repo && cd demo-repo
../build/minigit init
echo "hello" > a.txt
../build/minigit add .
../build/minigit commit -m "first commit"
../build/minigit log
```

<!-- TODO: paste real terminal output of the demo above -->

## CLI

| Command | Purpose |
|---|---|
| `minigit init` | Create a repository |
| `minigit add <path>` | Stage files (MerkleTrack) |
| `minigit commit -m "msg"` | Create a commit |
| `minigit log` | Walk commit history |
| `minigit branch` / `checkout <ref>` / `merge <branch>` | Branching and merging |
| `minigit write-tree` / `write-tree-opt` | Full vs incremental Merkle-tree generation |
| `minigit benchmark-merkle` / `stats` | Benchmarks and repository statistics |

Refer to the CLI source for exact argument requirements.

## Reproducing results

```bash
# Git comparison (needs Git, Bash)
bash scripts/benchmark_vs_git_controlled.sh
python3 -m pip install matplotlib
python3 scripts/plot_git_vs_merkletrack.py   # CSV columns: files,changed,trial,minigit_ms,git_ms

# Merkle full-vs-incremental benchmark
bash scripts/run_merkle_benchmark_repeated.sh
python3 scripts/analyze_benchmark.py          # output in benchmark_results/
```

## Limitations

- Measures **`add` only**, not commit, checkout, merge, storage size or end-to-end workflow.
- Results depend on machine, compiler, filesystem, file sizes and cache state. Re-run on your hardware.
- Ten trials per workload; no confidence intervals yet.
- Line plots connect measured points only and do not establish complexity bounds.

## Roadmap

- [ ] Commit raw CSVs and figures to `docs/`
- [ ] Record hardware, OS, compiler and filesystem with each run
- [ ] Correctness tests, including Merkle-root equivalence between full and incremental builds
- [ ] Profile the no-change path to explain Git's advantage
- [ ] Vary file sizes and change distributions; add confidence intervals
- [ ] CI builds and regression tests

## License

See [LICENSE](LICENSE).
