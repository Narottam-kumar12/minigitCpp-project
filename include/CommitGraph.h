#ifndef COMMIT_GRAPH_H
#define COMMIT_GRAPH_H

#include <filesystem>
#include <string>
#include <vector>

using namespace std;
namespace fs = filesystem;

class CommitGraph {
private:
    fs::path repositoryPath;

public:
    CommitGraph(
        const fs::path& repositoryPath
    );

    vector<string> getParents(
        const string& commitId
    ) const;

    string findMergeBase(
        const string& commitA,
        const string& commitB
    ) const;
};

#endif