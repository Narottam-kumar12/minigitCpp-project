#ifndef CACHED_HASHER_H
#define CACHED_HASHER_H

#include <filesystem>
#include <string>

#include "MerkleCache.h"

using namespace std;
namespace fs = filesystem;

struct HashResult {
    string hash;
    bool cacheHit;
};

struct CacheStats {
    long long filesChecked = 0;
    long long cacheHits = 0;
    long long cacheMisses = 0;
    long long filesRehashed = 0;
};

class CachedHasher {
private:
    fs::path repositoryPath;


    MerkleCache cache;

    CacheStats stats;

    bool cacheDirty = false;

    long long getModifiedTime(
        const fs::path& filePath
    ) const;

public:
    CachedHasher(
        const fs::path& repositoryPath
    );

    
    HashResult hashFile(
        const fs::path& filePath,
        const string& relativePath
    );

    void saveCache();

    const CacheStats& getStats() const;

    bool isCacheDirty() const;

};

#endif