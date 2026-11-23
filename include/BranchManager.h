#ifndef BRANCH_MANAGER_H
#define BRANCH_MANAGER_H

#include <filesystem>
#include <map>
#include <string>
#include <vector>

using namespace std;
namespace fs = filesystem;

class BranchManager {
private:
    fs::path repositoryPath;
    fs::path headPath;
    fs::path headsPath;

    string getTreeHash(
        const string& commitId
    ) const;

    map<string, string> readTreeSnapshot(
        const string& treeHash
    ) const;

    void restoreWorkingTree(
        const string& commitId
    );

    void ensureWorkingTreeClean() const;

public:
    BranchManager(
        const fs::path& repositoryPath
    );

    string getCurrentBranch() const;

    string getCurrentCommit() const;

    void updateCurrentBranch(
        const string& commitId
    );

    void createBranch(
        const string& branchName
    );

    vector<string> listBranches() const;

    void checkout(
        const string& branchName
    );

    bool branchExists(
        const string& branchName
    ) const;
};

#endif