#ifndef MERGE_ENGINE_H
#define MERGE_ENGINE_H

#include <filesystem>
#include <map>
#include <string>
#include <vector>

using namespace std;
namespace fs = filesystem;

struct MergeResult {
    string baseCommit;
    string oursCommit;
    string theirsCommit;

    map<string, string> mergedEntries;
    vector<string> conflicts;
};

class MergeEngine {
private:
    fs::path repositoryPath;

    string getBranchCommit(
        const string& branchName
    ) const;

    string getTreeHash(
        const string& commitId
    ) const;

    map<string, string> readTreeSnapshot(
        const string& treeHash
    ) const;

public:
    MergeEngine(
        const fs::path& repositoryPath
    );

    MergeResult analyzeMerge(
        const string& targetBranch
    ) const;

    void merge(
        const string& targetBranch
    );
};

#endif