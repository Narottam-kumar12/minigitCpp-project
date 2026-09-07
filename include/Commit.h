#ifndef COMMIT_H
#define COMMIT_H

#include <filesystem>
#include <map>
#include <string>

using namespace std;

namespace fs = filesystem;

class Commit {

private:

    fs::path repositoryPath;

    string createTreeSnapshot(
        const map<string, string>& entries
    );

    string getParentCommit() const;

    string getCurrentTimestamp() const;

public:

    Commit(
        const fs::path& repositoryPath
    );

    string create(
        const string& message,
        const map<string, string>& entries
    );

    void showLog() const;
};

#endif