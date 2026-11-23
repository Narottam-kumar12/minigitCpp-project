#ifndef MERKLE_BENCHMARK_H
#define MERKLE_BENCHMARK_H

#include <filesystem>
#include <map>
#include <string>

using namespace std;
namespace fs = filesystem;

struct NaiveMerkleResult {
    string rootHash;

    long long leafNodesComputed = 0;
    long long internalNodesComputed = 0;

    double buildTimeMs = 0.0;
};

class MerkleBenchmark {
private:
    fs::path repositoryPath;

    string createLeafHash(
        const string& path,
        const string& objectHash
    ) const;

    string createParentHash(
        const string& leftHash,
        const string& rightHash
    ) const;

public:
    MerkleBenchmark(
        const fs::path& repositoryPath
    );

    NaiveMerkleResult buildNaive(
        const map<string, string>& entries
    ) const;
};

#endif