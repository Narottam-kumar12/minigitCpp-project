#ifndef MERKLE_CACHE_H
#define MERKLE_CACHE_H

#include <filesystem>
#include <map>
#include <string>

using namespace std;
namespace fs = filesystem;

struct CachedFileEntry {
    string hash;
    uintmax_t fileSize;
    long long modifiedTime;
};

class MerkleCache {
private:
    fs::path repositoryPath;
    fs::path cachePath;

    map<string, CachedFileEntry> entries;

public:
    MerkleCache(
        const fs::path& repositoryPath
    );

    void load();

    void save() const;

    bool hasEntry(
        const string& path
    ) const;

    CachedFileEntry getEntry(
        const string& path
    ) const;

    void updateEntry(
        const string& path,
        const string& hash,
        uintmax_t fileSize,
        long long modifiedTime
    );

    void removeEntry(
        const string& path
    );

    const map<string, CachedFileEntry>&
    getEntries() const;
};

#endif