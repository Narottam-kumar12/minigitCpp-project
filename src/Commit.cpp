#include "Commit.h"
#include "HashUtils.h"
#include "MerkleTree.h"

#include <chrono>
#include <fstream>
#include <iomanip>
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

    vector<string> hashes;

    stringstream snapshot;

    for (const auto& entry : entries) {

        hashes.push_back(
            entry.second
        );

        snapshot
            << entry.second
            << " "
            << entry.first
            << "\n";
    }

    MerkleTree tree;

    string rootHash =
        tree.build(hashes);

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

        file << snapshot.str();
    }

    return rootHash;
}

string Commit::getParentCommit() const {

    fs::path branchPath =
        repositoryPath
        / ".minigit"
        / "refs"
        / "heads"
        / "main";

    ifstream file(
        branchPath
    );

    if (!file) {
        return "";
    }

    string parentCommit;

    getline(
        file,
        parentCommit
    );

    return parentCommit;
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

    fs::path branchPath =
        repositoryPath
        / ".minigit"
        / "refs"
        / "heads"
        / "main";

    ofstream branchFile(
        branchPath
    );

    if (!branchFile) {

        throw runtime_error(
            "Unable to update branch."
        );
    }

    branchFile
        << commitId
        << "\n";

    return commitId;
}