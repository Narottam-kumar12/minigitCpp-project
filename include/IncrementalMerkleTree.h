#ifndef INCREMENTAL_MERKLE_TREE_H
#define INCREMENTAL_MERKLE_TREE_H

#include <filesystem>
#include <map>
#include <string>
#include <vector>

using namespace std;
namespace fs = filesystem;

struct IncrementalMerkleStats {
    long long leavesChecked = 0;

    long long leafNodesReused = 0;
    long long leafNodesRecomputed = 0;

    long long internalNodesReused = 0;
    long long internalNodesRecomputed = 0;

    double buildTimeMs = 0.0;
};

struct CachedMerkleLeaf {
    string path;
    string objectHash;
    string leafHash;
};

class IncrementalMerkleTree {
private:
    fs::path repositoryPath;
    fs::path cachePath;

    vector<CachedMerkleLeaf> cachedLeaves;
    vector<vector<string>> cachedLevels;

    IncrementalMerkleStats stats;

    void loadCache();

    void saveCache(
        const vector<CachedMerkleLeaf>& leaves,
        const vector<vector<string>>& levels
    ) const;

    string createLeafHash(
        const string& path,
        const string& objectHash
    ) const;

    string createParentHash(
        const string& leftHash,
        const string& rightHash
    ) const;

public:
    IncrementalMerkleTree(
        const fs::path& repositoryPath
    );

    string build(
        const map<string, string>& entries
    );

    const IncrementalMerkleStats&
    getStats() const;
};

#endif