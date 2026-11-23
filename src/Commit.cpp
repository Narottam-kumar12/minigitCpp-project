#include "Commit.h"
#include "HashUtils.h"
#include "MerkleTree.h"
#include "BranchManager.h"
#include "MerkleTree.h"
#include "IncrementalMerkleTree.h"

#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <vector>

using namespace std;

Commit::Commit(
    const fs::path& repositoryPath
) {
    this->repositoryPath =
        repositoryPath;
}

string Commit::createTreeSnapshot(
    const map<string, string>& entries
) {
    if (entries.empty()) {
        throw runtime_error(
            "Cannot create tree snapshot from empty index."
        );
    }

    // ----------------------------------
    // Build optimized incremental Merkle tree
    // ----------------------------------

    IncrementalMerkleTree tree(
        repositoryPath
    );

    string rootHash =
        tree.build(
            entries
        );

    // ----------------------------------
    // Persist path -> object hash snapshot
    // ----------------------------------

    fs::path treePath =
        repositoryPath
        / ".minigit"
        / "trees"
        / rootHash;

    if (!fs::exists(treePath)) {

        ofstream file(
            treePath
        );

        if (!file) {
            throw runtime_error(
                "Unable to create tree snapshot."
            );
        }

        for (
            const auto& entry :
            entries
        ) {
            file
                << entry.second
                << " "
                << entry.first
                << "\n";
        }
    }

    // ----------------------------------
    // Show optimization statistics
    // ----------------------------------

    const IncrementalMerkleStats& stats =
        tree.getStats();

    cout
        << "\nIncremental Merkle Snapshot\n"
        << "---------------------------\n";

    cout
        << "Merkle root              : "
        << rootHash
        << "\n";

    cout
        << "Leaves checked           : "
        << stats.leavesChecked
        << "\n";

    cout
        << "Leaf nodes reused        : "
        << stats.leafNodesReused
        << "\n";

    cout
        << "Leaf nodes recomputed    : "
        << stats.leafNodesRecomputed
        << "\n";

    cout
        << "Internal nodes reused    : "
        << stats.internalNodesReused
        << "\n";

    cout
        << "Internal nodes recomputed: "
        << stats.internalNodesRecomputed
        << "\n";

    cout
        << "Build time               : "
        << stats.buildTimeMs
        << " ms\n";

    return rootHash;
}


string Commit::getParentCommit() const {
    BranchManager branchManager(
        repositoryPath
    );

    return branchManager.getCurrentCommit();
}

string Commit::getCurrentTimestamp() const {
    auto now =
        chrono::system_clock::now();

    time_t time =
        chrono::system_clock::to_time_t(
            now
        );

    stringstream ss;

    ss
        << put_time(
            localtime(&time),
            "%Y-%m-%d %H:%M:%S"
        );

    return ss.str();
}

string Commit::create(
    const string& message,
    const map<string, string>& entries
) {
    if (entries.empty()) {
        throw runtime_error(
            "Nothing to commit."
        );
    }

    string treeHash =
        createTreeSnapshot(entries);

    string parentCommit =
        getParentCommit();

    string timestamp =
        getCurrentTimestamp();

    stringstream commitData;

    commitData
        << "tree "
        << treeHash
        << "\n";

    commitData
        << "parent "
        << parentCommit
        << "\n";

    commitData
        << "timestamp "
        << timestamp
        << "\n";

    commitData
        << "message "
        << message
        << "\n";

    string commitContent =
        commitData.str();

    string commitId =
        HashUtils::hashString(
            commitContent
        );

    fs::path commitPath =
        repositoryPath
        / ".minigit"
        / "commits"
        / commitId;

    ofstream commitFile(
        commitPath
    );

    if (!commitFile) {
        throw runtime_error(
            "Unable to create commit."
        );
    }

    commitFile
        << commitContent;

    commitFile.close();

    BranchManager branchManager(
        repositoryPath
    );

    branchManager.updateCurrentBranch(
        commitId
    );

    return commitId;
}

void Commit::showLog() const {
    BranchManager branchManager(
        repositoryPath
    );

    string currentCommit =
        branchManager.getCurrentCommit();

    if (currentCommit.empty()) {
        cout
            << "No commits found.\n";
        return;
    }

    while (!currentCommit.empty()) {
        fs::path commitPath =
            repositoryPath
            / ".minigit"
            / "commits"
            / currentCommit;

        ifstream commitFile(
            commitPath
        );

        if (!commitFile) {
            throw runtime_error(
                "Commit file not found: "
                + currentCommit
            );
        }

        string line;
        string treeHash;
        string parentCommit;
        string timestamp;
        string message;

        while (
            getline(
                commitFile,
                line
            )
        ) {
            if (
                line.rfind(
                    "tree ",
                    0
                ) == 0
            ) {
                treeHash =
                    line.substr(5);
            }

            else if (
               line.rfind("parent ", 0) == 0
               && parentCommit.empty()
            ) {
                  parentCommit =
                   line.substr(7);
            }

            else if (
                line.rfind(
                    "timestamp ",
                    0
                ) == 0
            ) {
                timestamp =
                    line.substr(10);
            }

            else if (
                line.rfind(
                    "message ",
                    0
                ) == 0
            ) {
                message =
                    line.substr(8);
            }
        }

        cout
            << "commit "
            << currentCommit
            << "\n";

        cout
            << "Tree: "
            << treeHash
            << "\n";

        cout
            << "Date: "
            << timestamp
            << "\n";

        cout
            << "Message: "
            << message
            << "\n";

        if (!parentCommit.empty()) {
            cout
                << "Parent: "
                << parentCommit
                << "\n";
        }

        cout
            << "----------------------------------------\n";

        currentCommit =
            parentCommit;
    }
}

string Commit::createMergeCommit(
    const string& message,
    const map<string, string>& entries,
    const string& firstParent,
    const string& secondParent
) {
    if (entries.empty()) {
        throw runtime_error(
            "Cannot create empty merge commit."
        );
    }

    string treeHash =
        createTreeSnapshot(
            entries
        );

    string timestamp =
        getCurrentTimestamp();

    stringstream commitData;

    commitData
        << "tree "
        << treeHash
        << "\n";

    if (!firstParent.empty()) {
        commitData
            << "parent "
            << firstParent
            << "\n";
    }

    if (!secondParent.empty()) {
        commitData
            << "parent "
            << secondParent
            << "\n";
    }

    commitData
        << "timestamp "
        << timestamp
        << "\n";

    commitData
        << "message "
        << message
        << "\n";

    string commitContent =
        commitData.str();

    string commitId =
        HashUtils::hashString(
            commitContent
        );

    fs::path commitPath =
        repositoryPath
        / ".minigit"
        / "commits"
        / commitId;

    ofstream commitFile(
        commitPath
    );

    if (!commitFile) {
        throw runtime_error(
            "Unable to create merge commit."
        );
    }

    commitFile
        << commitContent;

    commitFile.close();

    BranchManager branchManager(
        repositoryPath
    );

    branchManager.updateCurrentBranch(
        commitId
    );

    return commitId;
}