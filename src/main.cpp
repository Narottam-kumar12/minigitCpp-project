#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "Repository.h"
#include "HashUtils.h"
#include "ObjectStore.h"
#include "Index.h"
#include "MerkleTree.h"
#include "Commit.h"
#include "BranchManager.h"
#include "CommitGraph.h"
#include "MergeEngine.h"
#include "CachedHasher.h"
#include "IncrementalMerkleTree.h"
#include "MerkleBenchmark.h"
#include "RepositoryStats.h"
#include "CliUtils.h"

using namespace std;
namespace fs = filesystem;

int main(int argc, char* argv[]) {

    // =========================================================
    // GENERAL
    // =========================================================

    if (argc < 2) {
        CliUtils::printHelp();
        return 0;
    }

    string command = argv[1];

    if (
        command == "--help" ||
        command == "-h" ||
        command == "help"
    ) {
        CliUtils::printHelp();
        return 0;
    }

    if (
        command == "--version" ||
        command == "-v"
    ) {
        CliUtils::printVersion();
        return 0;
    }

    // =========================================================
    // INIT
    // =========================================================

    if (command == "init") {

        if (argc > 3) {
            cerr << "Usage: minigit init [directory]\n";
            return 1;
        }

        fs::path targetDirectory =
            (argc == 3)
                ? fs::path(argv[2])
                : fs::current_path();

        if (!fs::exists(targetDirectory)) {

            error_code error;

            if (!fs::create_directories(targetDirectory, error)) {
                cerr
                    << "Error: failed to create directory: "
                    << targetDirectory
                    << "\n";
                return 1;
            }
        }

        Repository repo(targetDirectory);
        return repo.init() ? 0 : 1;
    }

    // All remaining public/debug commands operate inside a repository.
    fs::path repositoryPath = fs::current_path();

    // =========================================================
    // HASH OBJECT
    // =========================================================

    if (command == "hash-object") {

        if (argc != 3) {
            cerr << "Usage: minigit hash-object <file>\n";
            return 1;
        }

        if (!CliUtils::isRepository(repositoryPath)) {
            CliUtils::printNotRepositoryError();
            return 1;
        }

        try {
            ObjectStore store(repositoryPath);

            string hash =
                store.storeFile(fs::path(argv[2]));

            cout
                << "Object ID: "
                << hash
                << "\n";

            return 0;
        }
        catch (const exception& error) {
            cerr
                << "Error: "
                << error.what()
                << "\n";
            return 1;
        }
    }

    // =========================================================
    // INTERNAL HASH TEST (developer/debug command)
    // =========================================================

    if (command == "--hash-test") {

        string text = "hello";

        cout
            << "Input: "
            << text
            << "\n";

        cout
            << "SHA-256: "
            << HashUtils::hashString(text)
            << "\n";

        return 0;
    }

    // =========================================================
    // ADD
    // =========================================================

if (command == "add") {

    // ---------------------------------------------------------
    // Argument validation
    // ---------------------------------------------------------

    if (argc != 3 && argc != 4) {
        cerr
            << "Usage: minigit add <file|directory|.> [--quiet|-q]\n";
        return 1;
    }

    bool quiet = false;

    if (argc == 4) {

        string option = argv[3];

        if (
            option != "--quiet"
            &&
            option != "-q"
        ) {
            cerr
                << "Unknown option: "
                << option
                << "\n";

            cerr
                << "Usage: minigit add <file|directory|.> [--quiet|-q]\n";

            return 1;
        }

        quiet = true;
    }

    // ---------------------------------------------------------
    // Repository validation
    // ---------------------------------------------------------

    if (!CliUtils::isRepository(repositoryPath)) {
        CliUtils::printNotRepositoryError();
        return 1;
    }

    fs::path inputPath = argv[2];

    try {

        CachedHasher cachedHasher(
            repositoryPath
        );

        ObjectStore objectStore(
            repositoryPath
        );

        Index index(
            repositoryPath
        );

        long long filesProcessed = 0;
        long long filesSkipped = 0;

        bool indexChanged = false;

        // =====================================================
        // CASE 1: directory or "."
        // =====================================================

        if (
            inputPath == "."
            ||
            fs::is_directory(inputPath)
        ) {

            fs::path scanRoot =
                fs::absolute(inputPath);

            for (
                auto it =
                    fs::recursive_directory_iterator(scanRoot);

                it != fs::recursive_directory_iterator();

                ++it
            ) {

                const fs::directory_entry& entry = *it;

                fs::path currentPath =
                    entry.path();

                // -------------------------------------------------
                // Skip internal/generated directories
                // -------------------------------------------------

                if (entry.is_directory()) {

                    string dirName =
                        currentPath
                            .filename()
                            .string();

                    if (
                        dirName == ".minigit"
                        ||
                        dirName == ".git"
                        ||
                        dirName == "build"
                        ||
                        dirName == ".benchmark-venv"
                        ||
                        dirName == "benchmark_workspace"
                        ||
                        dirName == "benchmark_repeated_workspace"
                        ||
                        dirName == "benchmark_vs_git_workspace"
                        ||
                        dirName == "__pycache__"
                    ) {

                        it.disable_recursion_pending();
                        continue;
                    }
                }

                // -------------------------------------------------
                // Only regular files
                // -------------------------------------------------

                if (!entry.is_regular_file()) {
                    continue;
                }

                // -------------------------------------------------
                // PATH OPTIMIZATION
                //
                // entry.path() is already usable.
                // Avoid fs::absolute() for every file.
                //
                // lexically_relative() performs lexical path
                // manipulation instead of filesystem resolution.
                // -------------------------------------------------

                fs::path absoluteFile =
                    currentPath;

                string relativePath =
                    currentPath
                        .lexically_relative(repositoryPath)
                        .generic_string();

                filesProcessed++;

                // -------------------------------------------------
                // Cached hashing
                // -------------------------------------------------

                HashResult hashResult =
                    cachedHasher.hashFile(
                        absoluteFile,
                        relativePath
                    );

                // -------------------------------------------------
                // Existing index lookup
                // -------------------------------------------------

                const auto& currentEntries =
                    index.getEntries();

                auto existing =
                    currentEntries.find(relativePath);

                // =================================================
                // FAST PATH 1
                //
                // Metadata unchanged + same hash already in index
                // =================================================

                if (
                    hashResult.cacheHit
                    &&
                    existing != currentEntries.end()
                    &&
                    existing->second == hashResult.hash
                ) {

                    filesSkipped++;

                    if (!quiet) {
                        cout
                            << "Added: "
                            << relativePath
                            << " [CACHE-SKIP]\n";
                    }

                    continue;
                }

                // =================================================
                // FAST PATH 2
                //
                // Metadata changed, file got rehashed,
                // but content hash is still identical
                // =================================================

                if (
                    existing != currentEntries.end()
                    &&
                    existing->second == hashResult.hash
                ) {

                    filesSkipped++;

                    if (!quiet) {
                        cout
                            << "Added: "
                            << relativePath
                            << " [HASH-SAME]\n";
                    }

                    continue;
                }

                // =================================================
                // New / actually changed file
                // =================================================

                string storedHash =
                    objectStore.storeFileWithHash(
                        absoluteFile,
                        hashResult.hash
                    );

                index.add(
                    relativePath,
                    storedHash
                );

                indexChanged = true;

                if (!quiet) {

                    cout
                        << "Added: "
                        << relativePath
                        << (
                            hashResult.cacheHit
                                ? " [CACHE]"
                                : " [HASHED]"
                        )
                        << "\n";
                }
            }
        }

        // =====================================================
        // CASE 2: single file
        // =====================================================

        else {

            if (!fs::exists(inputPath)) {

                cerr
                    << "Error: file does not exist: "
                    << inputPath
                    << "\n";

                return 1;
            }

            if (!fs::is_regular_file(inputPath)) {

                cerr
                    << "Error: only regular files are supported.\n";

                return 1;
            }

            // -------------------------------------------------
            // For a single file we still need fs::absolute()
            // because inputPath may be relative.
            // -------------------------------------------------

            fs::path absoluteFile =
                fs::absolute(inputPath);

            string relativePath =
                absoluteFile
                    .lexically_relative(repositoryPath)
                    .generic_string();

            filesProcessed++;

            // -------------------------------------------------
            // Cached hashing
            // -------------------------------------------------

            HashResult hashResult =
                cachedHasher.hashFile(
                    absoluteFile,
                    relativePath
                );

            // -------------------------------------------------
            // Existing index lookup
            // -------------------------------------------------

            const auto& currentEntries =
                index.getEntries();

            auto existing =
                currentEntries.find(relativePath);

            // =================================================
            // FAST PATH 1
            // =================================================

            if (
                hashResult.cacheHit
                &&
                existing != currentEntries.end()
                &&
                existing->second == hashResult.hash
            ) {

                filesSkipped++;

                if (!quiet) {

                    cout
                        << "Added: "
                        << relativePath
                        << " [CACHE-SKIP]\n";
                }
            }

            // =================================================
            // FAST PATH 2
            // =================================================

            else if (
                existing != currentEntries.end()
                &&
                existing->second == hashResult.hash
            ) {

                filesSkipped++;

                if (!quiet) {

                    cout
                        << "Added: "
                        << relativePath
                        << " [HASH-SAME]\n";
                }
            }

            // =================================================
            // New / changed file
            // =================================================

            else {

                string storedHash =
                    objectStore.storeFileWithHash(
                        absoluteFile,
                        hashResult.hash
                    );

                index.add(
                    relativePath,
                    storedHash
                );

                indexChanged = true;

                if (!quiet) {

                    cout
                        << "Added: "
                        << relativePath
                        << (
                            hashResult.cacheHit
                                ? " [CACHE]"
                                : " [HASHED]"
                        )
                        << "\n";
                }
            }
        }

        // =====================================================
        // Save index only when changed
        // =====================================================

        if (indexChanged) {
            index.save();
        }

        // =====================================================
        // Save cache only when changed
        // =====================================================

        bool cacheWasDirty =
            cachedHasher.isCacheDirty();

        if (cacheWasDirty) {
            cachedHasher.saveCache();
        }

        // =====================================================
        // Statistics
        // =====================================================

        const CacheStats& stats =
            cachedHasher.getStats();

        double hitRate = 0.0;

        if (stats.filesChecked > 0) {

            hitRate =
                (
                    static_cast<double>(
                        stats.cacheHits
                    )
                    /
                    stats.filesChecked
                )
                * 100.0;
        }

        // =====================================================
        // Output only in normal mode
        // =====================================================

        if (!quiet) {

            cout
                << "\nStaging Summary\n"
                << "---------------\n"

                << "Files processed : "
                << filesProcessed
                << "\n"

                << "Fast-path skips  : "
                << filesSkipped
                << "\n"

                << "Files checked    : "
                << stats.filesChecked
                << "\n"

                << "Cache hits       : "
                << stats.cacheHits
                << "\n"

                << "Cache misses     : "
                << stats.cacheMisses
                << "\n"

                << "Files rehashed   : "
                << stats.filesRehashed
                << "\n"

                << "Cache hit rate   : "
                << hitRate
                << "%\n"

                << "Index rewritten  : "
                << (
                    indexChanged
                        ? "YES"
                        : "NO"
                )
                << "\n"

                << "Cache rewritten  : "
                << (
                    cacheWasDirty
                        ? "YES"
                        : "NO"
                )
                << "\n";
        }

        return 0;
    }

    catch (const exception& error) {

        cerr
            << "Error: "
            << error.what()
            << "\n";

        return 1;
    }
}
     
       
              

    // =========================================================
    // COMMIT
    // =========================================================

    if (command == "commit") {

        if (
            argc != 4 ||
            string(argv[2]) != "-m"
        ) {
            cerr
                << "Usage: minigit commit -m \"message\"\n";
            return 1;
        }

        if (!CliUtils::isRepository(repositoryPath)) {
            CliUtils::printNotRepositoryError();
            return 1;
        }

        string message = argv[3];

        try {
            Index index(repositoryPath);
            const auto& entries = index.getEntries();

            if (entries.empty()) {
                cerr
                    << "Error: staging area is empty.\n"
                    << "Use 'minigit add <path>' first.\n";
                return 1;
            }

            Commit commit(repositoryPath);

            string commitId =
                commit.create(
                    message,
                    entries
                );

            cout
                << "Created commit: "
                << commitId
                << "\n";

            return 0;
        }
        catch (const exception& error) {
            cerr
                << "Error: "
                << error.what()
                << "\n";
            return 1;
        }
    }

    // =========================================================
    // LOG
    // =========================================================

    if (command == "log") {

        if (argc != 2) {
            cerr << "Usage: minigit log\n";
            return 1;
        }

        if (!CliUtils::isRepository(repositoryPath)) {
            CliUtils::printNotRepositoryError();
            return 1;
        }

        try {
            Commit commit(repositoryPath);
            commit.showLog();
            return 0;
        }
        catch (const exception& error) {
            cerr
                << "Error: "
                << error.what()
                << "\n";
            return 1;
        }
    }

    // =========================================================
    // BRANCH
    // =========================================================

    if (command == "branch") {

        if (argc > 3) {
            cerr
                << "Usage:\n"
                << "  minigit branch\n"
                << "  minigit branch <name>\n";
            return 1;
        }

        if (!CliUtils::isRepository(repositoryPath)) {
            CliUtils::printNotRepositoryError();
            return 1;
        }

        try {
            BranchManager branchManager(repositoryPath);

            if (argc == 2) {
                string currentBranch =
                    branchManager.getCurrentBranch();

                vector<string> branches =
                    branchManager.listBranches();

                for (const string& branch : branches) {
                    cout
                        << (
                            branch == currentBranch
                                ? "* "
                                : "  "
                        )
                        << branch
                        << "\n";
                }

                return 0;
            }

            string branchName = argv[2];

            branchManager.createBranch(branchName);

            cout
                << "Created branch: "
                << branchName
                << "\n";

            return 0;
        }
        catch (const exception& error) {
            cerr
                << "Error: "
                << error.what()
                << "\n";
            return 1;
        }
    }

    // =========================================================
    // CHECKOUT
    // =========================================================

    if (command == "checkout") {

        if (argc != 3) {
            cerr
                << "Usage: minigit checkout <branch>\n";
            return 1;
        }

        if (!CliUtils::isRepository(repositoryPath)) {
            CliUtils::printNotRepositoryError();
            return 1;
        }

        try {
            string branchName = argv[2];

            BranchManager branchManager(repositoryPath);
            branchManager.checkout(branchName);

            cout
                << "Switched to branch: "
                << branchName
                << "\n";

            return 0;
        }
        catch (const exception& error) {
            cerr
                << "Error: "
                << error.what()
                << "\n";
            return 1;
        }
    }

    // =========================================================
    // MERGE
    // =========================================================

    if (command == "merge") {

        if (argc != 3) {
            cerr
                << "Usage: minigit merge <branch>\n";
            return 1;
        }

        if (!CliUtils::isRepository(repositoryPath)) {
            CliUtils::printNotRepositoryError();
            return 1;
        }

        try {
            MergeEngine mergeEngine(repositoryPath);
            mergeEngine.merge(argv[2]);
            return 0;
        }
        catch (const exception& error) {
            cerr
                << "Error: "
                << error.what()
                << "\n";
            return 1;
        }
    }

    // =========================================================
    // WRITE TREE - LEGACY BASELINE
    // =========================================================

    if (command == "write-tree") {

        if (argc != 2) {
            cerr << "Usage: minigit write-tree\n";
            return 1;
        }

        if (!CliUtils::isRepository(repositoryPath)) {
            CliUtils::printNotRepositoryError();
            return 1;
        }

        try {
            Index index(repositoryPath);
            const auto& entries = index.getEntries();

            if (entries.empty()) {
                cerr
                    << "Staging area is empty.\n"
                    << "Use 'minigit add <path>' first.\n";
                return 1;
            }

            vector<string> hashes;

            cout
                << "\nStaged Files\n"
                << "------------\n";

            for (const auto& entry : entries) {
                cout
                    << entry.first
                    << " -> "
                    << CliUtils::shortHash(entry.second)
                    << "...\n";

                hashes.push_back(entry.second);
            }

            MerkleTree tree;
            string rootHash = tree.build(hashes);

            cout
                << "\nMerkle Root: "
                << rootHash
                << "\n";

            tree.print();
            return 0;
        }
        catch (const exception& error) {
            cerr
                << "Error: "
                << error.what()
                << "\n";
            return 1;
        }
    }

    // =========================================================
    // WRITE TREE - OPTIMIZED
    // =========================================================

    if (command == "write-tree-opt") {

        if (argc != 2) {
            cerr << "Usage: minigit write-tree-opt\n";
            return 1;
        }

        if (!CliUtils::isRepository(repositoryPath)) {
            CliUtils::printNotRepositoryError();
            return 1;
        }

        try {
            Index index(repositoryPath);
            const auto& entries = index.getEntries();

            if (entries.empty()) {
                cerr
                    << "Staging area is empty.\n"
                    << "Use 'minigit add <path>' first.\n";
                return 1;
            }

            IncrementalMerkleTree tree(repositoryPath);
            string rootHash = tree.build(entries);

            const IncrementalMerkleStats& stats =
                tree.getStats();

            cout
                << "\nOptimized Merkle Tree\n"
                << "---------------------\n"
                << "Merkle Root              : "
                << rootHash
                << "\n"
                << "Leaves checked           : "
                << stats.leavesChecked
                << "\n"
                << "Leaf nodes reused        : "
                << stats.leafNodesReused
                << "\n"
                << "Leaf nodes recomputed    : "
                << stats.leafNodesRecomputed
                << "\n"
                << "Internal nodes reused    : "
                << stats.internalNodesReused
                << "\n"
                << "Internal nodes recomputed: "
                << stats.internalNodesRecomputed
                << "\n"
                << "Build time               : "
                << stats.buildTimeMs
                << " ms\n";

            return 0;
        }
        catch (const exception& error) {
            cerr
                << "Error: "
                << error.what()
                << "\n";
            return 1;
        }
    }

    // =========================================================
    // MERKLE BENCHMARK
    // =========================================================

    if (command == "benchmark-merkle") {

        if (argc != 2) {
            cerr << "Usage: minigit benchmark-merkle\n";
            return 1;
        }

        if (!CliUtils::isRepository(repositoryPath)) {
            CliUtils::printNotRepositoryError();
            return 1;
        }

        try {
            Index index(repositoryPath);
            const auto& entries = index.getEntries();

            if (entries.empty()) {
                cerr
                    << "Staging area is empty.\n"
                    << "Use 'minigit add <path>' first.\n";
                return 1;
            }

            MerkleBenchmark benchmark(repositoryPath);

            NaiveMerkleResult naive =
                benchmark.buildNaive(entries);

            IncrementalMerkleTree optimizedTree(repositoryPath);

            string optimizedRoot =
                optimizedTree.build(entries);

            const IncrementalMerkleStats& optimized =
                optimizedTree.getStats();

            bool rootsMatch =
                naive.rootHash == optimizedRoot;

            long long naiveTotalHashes =
                naive.leafNodesComputed +
                naive.internalNodesComputed;

            long long optimizedRecomputed =
                optimized.leafNodesRecomputed +
                optimized.internalNodesRecomputed;

            long long optimizedReused =
                optimized.leafNodesReused +
                optimized.internalNodesReused;

            double hashReduction = 0.0;

            if (naiveTotalHashes > 0) {
                hashReduction =
                    (
                        1.0 -
                        (
                            static_cast<double>(optimizedRecomputed)
                            / naiveTotalHashes
                        )
                    )
                    * 100.0;
            }

            double speedup = 0.0;

            if (optimized.buildTimeMs > 0.0) {
                speedup =
                    naive.buildTimeMs /
                    optimized.buildTimeMs;
            }

            cout
                << "\nMerkle Benchmark\n"
                << "================\n"
                << "Files / leaves        : "
                << entries.size()
                << "\n"
                << "Roots match           : "
                << (rootsMatch ? "YES" : "NO")
                << "\n"

                << "\nNaive Merkle\n"
                << "------------\n"
                << "Leaf hashes computed  : "
                << naive.leafNodesComputed
                << "\n"
                << "Internal hashes       : "
                << naive.internalNodesComputed
                << "\n"
                << "Total hashes computed : "
                << naiveTotalHashes
                << "\n"
                << "Build time            : "
                << naive.buildTimeMs
                << " ms\n"

                << "\nIncremental Merkle\n"
                << "------------------\n"
                << "Leaf nodes reused     : "
                << optimized.leafNodesReused
                << "\n"
                << "Leaf nodes recomputed : "
                << optimized.leafNodesRecomputed
                << "\n"
                << "Internal nodes reused : "
                << optimized.internalNodesReused
                << "\n"
                << "Internal recomputed   : "
                << optimized.internalNodesRecomputed
                << "\n"
                << "Total nodes reused    : "
                << optimizedReused
                << "\n"
                << "Total recomputed      : "
                << optimizedRecomputed
                << "\n"
                << "Build time            : "
                << optimized.buildTimeMs
                << " ms\n"

                << "\nOptimization\n"
                << "------------\n"
                << "Hash recomputation reduction: "
                << hashReduction
                << "%\n"
                << "Observed speedup             : "
                << speedup
                << "x\n";

            return rootsMatch ? 0 : 1;
        }
        catch (const exception& error) {
            cerr
                << "Error: "
                << error.what()
                << "\n";
            return 1;
        }
    }

    // =========================================================
    // REPOSITORY STATS
    // =========================================================

    if (command == "stats") {

        if (argc != 2) {
            cerr << "Usage: minigit stats\n";
            return 1;
        }

        if (!CliUtils::isRepository(repositoryPath)) {
            CliUtils::printNotRepositoryError();
            return 1;
        }

        RepositoryStats stats(repositoryPath);
        stats.show();
        return 0;
    }

    // =========================================================
    // DEVELOPER / DEBUG COMMANDS
    // Hidden from normal help output.
    // =========================================================

    if (command == "merge-base") {

        if (argc != 4) {
            cerr
                << "Usage: minigit merge-base <commitA> <commitB>\n";
            return 1;
        }

        if (!CliUtils::isRepository(repositoryPath)) {
            CliUtils::printNotRepositoryError();
            return 1;
        }

        try {
            CommitGraph graph(repositoryPath);

            string base =
                graph.findMergeBase(
                    argv[2],
                    argv[3]
                );

            if (base.empty()) {
                cout << "No merge base found.\n";
            }
            else {
                cout
                    << "Merge Base: "
                    << base
                    << "\n";
            }

            return 0;
        }
        catch (const exception& error) {
            cerr
                << "Error: "
                << error.what()
                << "\n";
            return 1;
        }
    }

    if (command == "merge-check") {

        if (argc != 3) {
            cerr
                << "Usage: minigit merge-check <branch>\n";
            return 1;
        }

        if (!CliUtils::isRepository(repositoryPath)) {
            CliUtils::printNotRepositoryError();
            return 1;
        }

        try {
            string targetBranch = argv[2];

            MergeEngine mergeEngine(repositoryPath);

            MergeResult result =
                mergeEngine.analyzeMerge(targetBranch);

            cout
                << "Merge Analysis\n"
                << "--------------\n"
                << "Base   : "
                << result.baseCommit
                << "\n"
                << "Ours   : "
                << result.oursCommit
                << "\n"
                << "Theirs : "
                << result.theirsCommit
                << "\n"
                << "\nMerged files: "
                << result.mergedEntries.size()
                << "\n";

            if (result.conflicts.empty()) {
                cout
                    << "Conflicts: 0\n"
                    << "Merge can proceed safely.\n";
            }
            else {
                cout
                    << "Conflicts: "
                    << result.conflicts.size()
                    << "\n";

                for (const string& path : result.conflicts) {
                    cout
                        << "CONFLICT: "
                        << path
                        << "\n";
                }
            }

            return 0;
        }
        catch (const exception& error) {
            cerr
                << "Error: "
                << error.what()
                << "\n";
            return 1;
        }
    }

    // =========================================================
    // UNKNOWN COMMAND
    // =========================================================

    cerr
        << "Error: unknown command '"
        << command
        << "'.\n\n"
        << "Run 'minigit --help' to see available commands.\n";

    return 1;
}
