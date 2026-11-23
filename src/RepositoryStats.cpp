#include "RepositoryStats.h"

#include <fstream>
#include <iostream>
#include <sstream>

using namespace std;

RepositoryStats::RepositoryStats(
    const fs::path& repositoryPath
) {
    this->repositoryPath =
        repositoryPath;
}

long long RepositoryStats::countFiles(
    const fs::path& directory
) const {
    if (!fs::exists(directory)) {
        return 0;
    }

    long long count = 0;

    for (
        const auto& entry :
        fs::directory_iterator(directory)
    ) {
        if (entry.is_regular_file()) {
            count++;
        }
    }

    return count;
}

uintmax_t RepositoryStats::directorySize(
    const fs::path& directory
) const {
    if (!fs::exists(directory)) {
        return 0;
    }

    uintmax_t total = 0;

    for (
        const auto& entry :
        fs::recursive_directory_iterator(
            directory
        )
    ) {
        if (entry.is_regular_file()) {
            total += entry.file_size();
        }
    }

    return total;
}

string RepositoryStats::formatBytes(
    uintmax_t bytes
) const {
    const char* units[] = {
        "B",
        "KB",
        "MB",
        "GB"
    };

    double size =
        static_cast<double>(bytes);

    int unit = 0;

    while (
        size >= 1024.0
        &&
        unit < 3
    ) {
        size /= 1024.0;
        unit++;
    }

    ostringstream out;

    out.precision(2);
    out << fixed
        << size
        << " "
        << units[unit];

    return out.str();
}

void RepositoryStats::show() const {

    fs::path minigit =
        repositoryPath
        / ".minigit";

    if (!fs::exists(minigit)) {
        cerr
            << "Not a MiniGit++ repository.\n";

        return;
    }

    // =====================================
    // Current branch
    // =====================================

    string currentBranch =
        "unknown";

    fs::path headPath =
        minigit
        / "HEAD";

    ifstream headFile(
        headPath
    );

    string headLine;

    if (
        headFile
        &&
        getline(
            headFile,
            headLine
        )
    ) {
        const string prefix =
            "ref: refs/heads/";

        if (
            headLine.rfind(
                prefix,
                0
            ) == 0
        ) {
            currentBranch =
                headLine.substr(
                    prefix.size()
                );
        }
    }

    // =====================================
    // Current commit
    // =====================================

    string currentCommit =
        "(none)";

    fs::path branchPath =
        minigit
        / "refs"
        / "heads"
        / currentBranch;

    if (
        fs::exists(branchPath)
    ) {
        ifstream branchFile(
            branchPath
        );

        string commit;

        getline(
            branchFile,
            commit
        );

        if (!commit.empty()) {
            currentCommit =
                commit;
        }
    }

    // =====================================
    // Index entries
    // =====================================

    long long stagedFiles = 0;

    fs::path indexPath =
        minigit
        / "index";

    ifstream indexFile(
        indexPath
    );

    string line;

    while (
        getline(
            indexFile,
            line
        )
    ) {
        if (!line.empty()) {
            stagedFiles++;
        }
    }

    // =====================================
    // Repository counts
    // =====================================

    long long objects =
        countFiles(
            minigit
            / "objects"
        );

    long long trees =
        countFiles(
            minigit
            / "trees"
        );

    long long commits =
        countFiles(
            minigit
            / "commits"
        );

    long long branches =
        countFiles(
            minigit
            / "refs"
            / "heads"
        );

    // =====================================
    // Cache information
    // =====================================

    long long fileCacheEntries =
        0;

    fs::path cacheFile =
        minigit
        / "cache"
        / "merkle_cache";

    ifstream cacheInput(
        cacheFile
    );

    while (
        getline(
            cacheInput,
            line
        )
    ) {
        if (!line.empty()) {
            fileCacheEntries++;
        }
    }

    bool incrementalCache =
        fs::exists(
            minigit
            / "cache"
            / "incremental_merkle"
        );

    // =====================================
    // Disk usage
    // =====================================

    uintmax_t objectSize =
        directorySize(
            minigit
            / "objects"
        );

    uintmax_t treeSize =
        directorySize(
            minigit
            / "trees"
        );

    uintmax_t commitSize =
        directorySize(
            minigit
            / "commits"
        );

    uintmax_t cacheSize =
        directorySize(
            minigit
            / "cache"
        );

    // =====================================
    // Output
    // =====================================

    cout
        << "\nMiniGit++ Repository Statistics\n"
        << "===============================\n\n";

    cout
        << "Current branch        : "
        << currentBranch
        << "\n";

    cout
        << "Current commit        : "
        << currentCommit
        << "\n";

    cout
        << "Staged files          : "
        << stagedFiles
        << "\n";

    cout
        << "Stored objects        : "
        << objects
        << "\n";

    cout
        << "Tree snapshots        : "
        << trees
        << "\n";

    cout
        << "Commits               : "
        << commits
        << "\n";

    cout
        << "Branches              : "
        << branches
        << "\n";

    cout
        << "\nCache\n"
        << "-----\n";

    cout
        << "File hash entries     : "
        << fileCacheEntries
        << "\n";

    cout
        << "Incremental Merkle    : "
        << (
            incrementalCache
            ? "available"
            : "not available"
        )
        << "\n";

    cout
        << "\nStorage\n"
        << "-------\n";

    cout
        << "Objects size          : "
        << formatBytes(
            objectSize
        )
        << "\n";

    cout
        << "Trees size            : "
        << formatBytes(
            treeSize
        )
        << "\n";

    cout
        << "Commits size          : "
        << formatBytes(
            commitSize
        )
        << "\n";

    cout
        << "Cache size            : "
        << formatBytes(
            cacheSize
        )
        << "\n";
}