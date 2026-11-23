#include "MergeEngine.h"

#include "BranchManager.h"
#include "CommitGraph.h"
#include "ObjectStore.h"
#include "Index.h"
#include "Commit.h"

#include <fstream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <iostream>

using namespace std;

MergeEngine::MergeEngine(
    const fs::path& repositoryPath
) : repositoryPath(repositoryPath) {
}

string MergeEngine::getBranchCommit(
    const string& branchName
) const {
    fs::path branchPath =
        repositoryPath
        / ".minigit"
        / "refs"
        / "heads"
        / branchName;

    ifstream branchFile(branchPath);

    if (!branchFile) {
        throw runtime_error(
            "Branch does not exist: "
            + branchName
        );
    }

    string commitId;
    getline(branchFile, commitId);

    return commitId;
}

string MergeEngine::getTreeHash(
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

    ifstream commitFile(commitPath);

    if (!commitFile) {
        throw runtime_error(
            "Commit not found: "
            + commitId
        );
    }

    string line;

    while (getline(commitFile, line)) {
        if (line.rfind("tree ", 0) == 0) {
            return line.substr(5);
        }
    }

    throw runtime_error(
        "Tree hash not found in commit: "
        + commitId
    );
}

map<string, string>
MergeEngine::readTreeSnapshot(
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

    ifstream treeFile(treePath);

    if (!treeFile) {
        throw runtime_error(
            "Tree snapshot not found: "
            + treeHash
        );
    }

    string line;

    while (getline(treeFile, line)) {
        if (line.empty()) {
            continue;
        }

        stringstream ss(line);

        string hash;
        string path;

        ss >> hash;
        getline(ss, path);

        if (
            !path.empty()
            && path[0] == ' '
        ) {
            path.erase(0, 1);
        }

        if (
            !hash.empty()
            && !path.empty()
        ) {
            entries[path] = hash;
        }
    }

    return entries;
}

MergeResult MergeEngine::analyzeMerge(
    const string& targetBranch
) const {
    BranchManager branchManager(
        repositoryPath
    );

    string currentBranch =
        branchManager.getCurrentBranch();

    if (currentBranch == targetBranch) {
        throw runtime_error(
            "Cannot merge branch into itself."
        );
    }

    if (
        !branchManager.branchExists(
            targetBranch
        )
    ) {
        throw runtime_error(
            "Branch does not exist: "
            + targetBranch
        );
    }

    string oursCommit =
        branchManager.getCurrentCommit();

    string theirsCommit =
        getBranchCommit(
            targetBranch
        );

    if (
        oursCommit.empty()
        || theirsCommit.empty()
    ) {
        throw runtime_error(
            "Cannot merge branches without commits."
        );
    }

    CommitGraph graph(
        repositoryPath
    );

    string baseCommit =
        graph.findMergeBase(
            oursCommit,
            theirsCommit
        );

    if (baseCommit.empty()) {
        throw runtime_error(
            "No common ancestor found."
        );
    }

    string baseTree =
        getTreeHash(baseCommit);

    string oursTree =
        getTreeHash(oursCommit);

    string theirsTree =
        getTreeHash(theirsCommit);

    map<string, string> baseEntries =
        readTreeSnapshot(baseTree);

    map<string, string> oursEntries =
        readTreeSnapshot(oursTree);

    map<string, string> theirsEntries =
        readTreeSnapshot(theirsTree);

    set<string> allPaths;

    for (const auto& entry : baseEntries) {
        allPaths.insert(
            entry.first
        );
    }

    for (const auto& entry : oursEntries) {
        allPaths.insert(
            entry.first
        );
    }

    for (const auto& entry : theirsEntries) {
        allPaths.insert(
            entry.first
        );
    }

    MergeResult result;

    result.baseCommit =
        baseCommit;

    result.oursCommit =
        oursCommit;

    result.theirsCommit =
        theirsCommit;

    for (const string& path : allPaths) {

        string baseHash = "";
        string oursHash = "";
        string theirsHash = "";

        auto baseIt =
            baseEntries.find(path);

        if (
            baseIt
            != baseEntries.end()
        ) {
            baseHash =
                baseIt->second;
        }

        auto oursIt =
            oursEntries.find(path);

        if (
            oursIt
            != oursEntries.end()
        ) {
            oursHash =
                oursIt->second;
        }

        auto theirsIt =
            theirsEntries.find(path);

        if (
            theirsIt
            != theirsEntries.end()
        ) {
            theirsHash =
                theirsIt->second;
        }

        // Same in both branches.
        if (oursHash == theirsHash) {

            if (!oursHash.empty()) {
                result.mergedEntries[path] =
                    oursHash;
            }

            continue;
        }

        // Ours unchanged -> take theirs.
        if (oursHash == baseHash) {

            if (!theirsHash.empty()) {
                result.mergedEntries[path] =
                    theirsHash;
            }

            continue;
        }

        // Theirs unchanged -> keep ours.
        if (theirsHash == baseHash) {

            if (!oursHash.empty()) {
                result.mergedEntries[path] =
                    oursHash;
            }

            continue;
        }

        // Both changed differently.
        result.conflicts.push_back(
            path
        );
    }

    return result;
}

void MergeEngine::merge(
    const string& targetBranch
) {
    BranchManager branchManager(
        repositoryPath
    );

    string currentBranch =
        branchManager.getCurrentBranch();

    if (currentBranch == targetBranch) {
        throw runtime_error(
            "Cannot merge branch into itself."
        );
    }

    MergeResult result =
        analyzeMerge(
            targetBranch
        );

    // ----------------------------------
    // CASE 1: Already up to date
    // ----------------------------------

    if (
        result.baseCommit
        == result.theirsCommit
    ) {
        cout
            << "Already up to date.\n";

        return;
    }

    // ----------------------------------
    // CASE 2: Fast-forward
    // ----------------------------------

    if (
        result.baseCommit
        == result.oursCommit
    ) {
        string targetTreeHash =
            getTreeHash(
                result.theirsCommit
            );

        map<string, string> targetEntries =
            readTreeSnapshot(
                targetTreeHash
            );

        string currentTreeHash =
            getTreeHash(
                result.oursCommit
            );

        map<string, string> currentEntries =
            readTreeSnapshot(
                currentTreeHash
            );

        for (
            const auto& entry :
            currentEntries
        ) {
            if (
                targetEntries.find(
                    entry.first
                )
                == targetEntries.end()
            ) {
                fs::path filePath =
                    repositoryPath
                    / entry.first;

                if (
                    fs::exists(filePath)
                    && fs::is_regular_file(
                        filePath
                    )
                ) {
                    fs::remove(
                        filePath
                    );
                }
            }
        }

        ObjectStore objectStore(
            repositoryPath
        );

        for (
            const auto& entry :
            targetEntries
        ) {
            fs::path destination =
                repositoryPath
                / entry.first;

            objectStore.restoreObject(
                entry.second,
                destination
            );
        }

        Index index(
            repositoryPath
        );

        index.replaceEntries(
            targetEntries
        );

        branchManager.updateCurrentBranch(
            result.theirsCommit
        );

        cout
            << "Fast-forward merge completed.\n";

        cout
            << currentBranch
            << " -> "
            << result.theirsCommit
            << "\n";

        return;
    }

    // ----------------------------------
    // CASE 3: Conflicts
    // ----------------------------------

    if (
        !result.conflicts.empty()
    ) {
        cout
            << "Merge conflicts detected:\n";

        for (
            const string& path :
            result.conflicts
        ) {
            cout
                << "CONFLICT: "
                << path
                << "\n";
        }

        cout
            << "Merge aborted.\n";

        return;
    }

    // ----------------------------------
    // CASE 4: True three-way merge
    // ----------------------------------

    string oursTreeHash =
        getTreeHash(
            result.oursCommit
        );

    map<string, string> oursEntries =
        readTreeSnapshot(
            oursTreeHash
        );

    /*
        Remove files that existed in ours
        but are deleted in final merge.
    */

    for (
        const auto& entry :
        oursEntries
    ) {
        if (
            result.mergedEntries.find(
                entry.first
            )
            == result.mergedEntries.end()
        ) {
            fs::path filePath =
                repositoryPath
                / entry.first;

            if (
                fs::exists(filePath)
                && fs::is_regular_file(
                    filePath
                )
            ) {
                fs::remove(
                    filePath
                );
            }
        }
    }

    ObjectStore objectStore(
        repositoryPath
    );

    /*
        Restore merged snapshot.
    */

    for (
        const auto& entry :
        result.mergedEntries
    ) {
        fs::path destination =
            repositoryPath
            / entry.first;

        objectStore.restoreObject(
            entry.second,
            destination
        );
    }

    /*
        Update staging index.
    */

    Index index(
        repositoryPath
    );

    index.replaceEntries(
        result.mergedEntries
    );

    /*
        Create true merge commit
        with TWO parents.
    */

    Commit commit(
        repositoryPath
    );

    string message =
        "Merge branch "
        + targetBranch;

    string mergeCommitId =
        commit.createMergeCommit(
            message,
            result.mergedEntries,
            result.oursCommit,
            result.theirsCommit
        );

    cout
        << "Merge completed successfully.\n";

    cout
        << "Merge commit: "
        << mergeCommitId
        << "\n";
}