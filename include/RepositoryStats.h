#ifndef REPOSITORY_STATS_H
#define REPOSITORY_STATS_H

#include <filesystem>
#include <string>

using namespace std;
namespace fs = filesystem;

class RepositoryStats {
private:
    fs::path repositoryPath;

    long long countFiles(
        const fs::path& directory
    ) const;

    uintmax_t directorySize(
        const fs::path& directory
    ) const;

    string formatBytes(
        uintmax_t bytes
    ) const;

public:
    RepositoryStats(
        const fs::path& repositoryPath
    );

    void show() const;
};

#endif