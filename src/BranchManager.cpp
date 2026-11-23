#include "BranchManager.h"
#include "HashUtils.h"
#include "ObjectStore.h"
#include "Index.h"
#include "MerkleCache.h"

#include <chrono>
#include <fstream>
#include <sstream>
#include <stdexcept>

using namespace std;


BranchManager::BranchManager(
    const fs::path& repositoryPath
) {
    this->repositoryPath =
        repositoryPath;

    headPath =
        repositoryPath
        / ".minigit"
        / "HEAD";

    headsPath =
        repositoryPath
        / ".minigit"
        / "refs"
        / "heads";
}


string BranchManager::getCurrentBranch() const {

    ifstream headFile(headPath);

    if (!headFile) {
        throw runtime_error(
            "Unable to read HEAD."
        );
    }

    string headContent;

    getline(
        headFile,
        headContent
    );

    string prefix =
        "ref: refs/heads/";

    if (
        headContent.rfind(
            prefix,
            0
        ) != 0
    ) {
        throw runtime_error(
            "Invalid HEAD format."
        );
    }

    return headContent.substr(
        prefix.size()
    );
}


string BranchManager::getCurrentCommit() const {

    string currentBranch =
        getCurrentBranch();

    fs::path branchPath =
        headsPath
        / currentBranch;

    ifstream branchFile(
        branchPath
    );

    if (!branchFile) {
        throw runtime_error(
            "Unable to read branch: "
            + currentBranch
        );
    }

    string commitId;

    getline(
        branchFile,
        commitId
    );

    return commitId;
}


void BranchManager::updateCurrentBranch(
    const string& commitId
) {

    string currentBranch =
        getCurrentBranch();

    fs::path branchPath =
        headsPath
        / currentBranch;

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
}


bool BranchManager::branchExists(
    const string& branchName
) const {

    return fs::exists(
        headsPath
        / branchName
    );
}


void BranchManager::createBranch(
    const string& branchName
) {

    if (branchName.empty()) {
        throw runtime_error(
            "Branch name cannot be empty."
        );
    }

    if (branchExists(branchName)) {
        throw runtime_error(
            "Branch already exists: "
            + branchName
        );
    }

    string currentCommit =
        getCurrentCommit();

    fs::path newBranchPath =
        headsPath
        / branchName;

    ofstream branchFile(
        newBranchPath
    );

    if (!branchFile) {
        throw runtime_error(
            "Unable to create branch."
        );
    }

    if (!currentCommit.empty()) {
        branchFile
            << currentCommit
            << "\n";
    }
}


vector<string>
BranchManager::listBranches() const {

    vector<string> branches;

    if (!fs::exists(headsPath)) {
        return branches;
    }

    for (
        const auto& entry :
        fs::directory_iterator(headsPath)
    ) {

        if (
            entry.is_regular_file()
        ) {
            branches.push_back(
                entry.path()
                     .filename()
                     .string()
            );
        }
    }

    return branches;
}


string BranchManager::getTreeHash(
    const string& commitId
) const {

    if (commitId.empty()) {
        return "";
    }

    fs::path commitPath =
        repositoryPath
        / ".minigit"
        / "commits"
        / commitId;

    ifstream commitFile(
        commitPath
    );

    if (!commitFile) {
        throw runtime_error(
            "Commit not found: "
            + commitId
        );
    }

    string line;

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
            return line.substr(5);
        }
    }

    throw runtime_error(
        "Tree hash not found in commit: "
        + commitId
    );
}


map<string, string>
BranchManager::readTreeSnapshot(
    const string& treeHash
) const {

    map<string, string> entries;

    if (treeHash.empty()) {
        return entries;
    }

    fs::path treePath =
        repositoryPath
        / ".minigit"
        / "trees"
        / treeHash;

    ifstream treeFile(
        treePath
    );

    if (!treeFile) {
        throw runtime_error(
            "Tree snapshot not found: "
            + treeHash
        );
    }

    string line;

    while (
        getline(
            treeFile,
            line
        )
    ) {

        if (line.empty()) {
            continue;
        }

        stringstream ss(line);

        string hash;
        string path;

        ss >> hash;

        getline(
            ss,
            path
        );

        if (
            !path.empty()
            &&
            path[0] == ' '
        ) {
            path.erase(
                0,
                1
            );
        }

        if (
            !hash.empty()
            &&
            !path.empty()
        ) {
            entries[path] =
                hash;
        }
    }

    return entries;
}


void BranchManager::ensureWorkingTreeClean() const {

    string currentCommit =
        getCurrentCommit();

    if (currentCommit.empty()) {
        return;
    }

    string treeHash =
        getTreeHash(
            currentCommit
        );

    map<string, string> entries =
        readTreeSnapshot(
            treeHash
        );

    for (
        const auto& entry :
        entries
    ) {

        fs::path filePath =
            repositoryPath
            / entry.first;

        if (!fs::exists(filePath)) {
            throw runtime_error(
                "Local changes detected. Missing file: "
                + entry.first
            );
        }

        if (
            !fs::is_regular_file(
                filePath
            )
        ) {
            throw runtime_error(
                "Local changes detected: "
                + entry.first
            );
        }

        string currentHash =
            HashUtils::hashFile(
                filePath.string()
            );

        if (
            currentHash
            !=
            entry.second
        ) {
            throw runtime_error(
                "Local changes detected in "
                + entry.first
                + ". Commit them before checkout."
            );
        }
    }
}


void BranchManager::restoreWorkingTree(
    const string& commitId
) {

    if (commitId.empty()) {
        return;
    }

    string targetTreeHash =
        getTreeHash(
            commitId
        );

    map<string, string> targetEntries =
        readTreeSnapshot(
            targetTreeHash
        );

    string currentCommit =
        getCurrentCommit();

    map<string, string> currentEntries;

    if (!currentCommit.empty()) {

        string currentTreeHash =
            getTreeHash(
                currentCommit
            );

        currentEntries =
            readTreeSnapshot(
                currentTreeHash
            );
    }

    // ==========================================
    // Load persistent hash cache
    // ==========================================

    MerkleCache cache(
        repositoryPath
    );

    cache.load();

    // ==========================================
    // Remove files absent in target branch
    // ==========================================

    for (
        const auto& entry :
        currentEntries
    ) {

        if (
            targetEntries.find(
                entry.first
            )
            ==
            targetEntries.end()
        ) {

            fs::path filePath =
                repositoryPath
                / entry.first;

            if (
                fs::exists(filePath)
                &&
                fs::is_regular_file(
                    filePath
                )
            ) {
                fs::remove(
                    filePath
                );
            }

            cache.removeEntry(
                entry.first
            );
        }
    }

    // ==========================================
    // Restore target files
    // ==========================================

    ObjectStore objectStore(
        repositoryPath
    );

    for (
        const auto& entry :
        targetEntries
    ) {

        const string& relativePath =
            entry.first;

        const string& objectHash =
            entry.second;

        fs::path destinationPath =
            repositoryPath
            / relativePath;

        objectStore.restoreObject(
            objectHash,
            destinationPath
        );

        // ======================================
        // Refresh cache metadata after checkout
        // ======================================

        uintmax_t fileSize =
            fs::file_size(
                destinationPath
            );

        auto writeTime =
            fs::last_write_time(
                destinationPath
            );

        long long modifiedTime =
            chrono::duration_cast<
                chrono::nanoseconds
            >(
                writeTime
                    .time_since_epoch()
            ).count();

        cache.updateEntry(
            relativePath,
            objectHash,
            fileSize,
            modifiedTime
        );
    }

    // ==========================================
    // Save cache once
    // ==========================================

    cache.save();

    // ==========================================
    // Reset index to target snapshot
    // ==========================================

    Index index(
        repositoryPath
    );

    index.replaceEntries(
        targetEntries
    );
}


void BranchManager::checkout(
    const string& branchName
) {

    if (!branchExists(branchName)) {
        throw runtime_error(
            "Branch does not exist: "
            + branchName
        );
    }

    string currentBranch =
        getCurrentBranch();

    if (
        currentBranch ==
        branchName
    ) {
        throw runtime_error(
            "Already on branch: "
            + branchName
        );
    }

    // Protect tracked local changes.
    ensureWorkingTreeClean();

    fs::path targetBranchPath =
        headsPath
        / branchName;

    ifstream branchFile(
        targetBranchPath
    );

    if (!branchFile) {
        throw runtime_error(
            "Unable to read branch: "
            + branchName
        );
    }

    string targetCommit;

    getline(
        branchFile,
        targetCommit
    );

    // Restore before changing HEAD.
    restoreWorkingTree(
        targetCommit
    );

    ofstream headFile(
        headPath
    );

    if (!headFile) {
        throw runtime_error(
            "Unable to update HEAD."
        );
    }

    headFile
        << "ref: refs/heads/"
        << branchName
        << "\n";
}