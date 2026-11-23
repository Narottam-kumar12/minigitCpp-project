#include "MerkleBenchmark.h"
#include "HashUtils.h"

#include <chrono>
#include <stdexcept>
#include <vector>

using namespace std;

MerkleBenchmark::MerkleBenchmark(
    const fs::path& repositoryPath
) {
    this->repositoryPath =
        repositoryPath;
}

string MerkleBenchmark::createLeafHash(
    const string& path,
    const string& objectHash
) const {
    string data =
        "leaf"
        + string(1, '\0')
        + path
        + string(1, '\0')
        + objectHash;

    return HashUtils::hashString(
        data
    );
}

string MerkleBenchmark::createParentHash(
    const string& leftHash,
    const string& rightHash
) const {
    string data =
        "node"
        + string(1, '\0')
        + leftHash
        + string(1, '\0')
        + rightHash;

    return HashUtils::hashString(
        data
    );
}

NaiveMerkleResult
MerkleBenchmark::buildNaive(
    const map<string, string>& entries
) const {
    NaiveMerkleResult result;

    if (entries.empty()) {
        return result;
    }

    auto startTime =
        chrono::high_resolution_clock::now();

    vector<string> currentLevel;

    // -----------------------------------
    // Always recompute EVERY leaf
    // -----------------------------------

    for (
        const auto& entry :
        entries
    ) {
        string leafHash =
            createLeafHash(
                entry.first,
                entry.second
            );

        currentLevel.push_back(
            leafHash
        );

        result.leafNodesComputed++;
    }

    // -----------------------------------
    // Always recompute EVERY parent
    // -----------------------------------

    while (
        currentLevel.size() > 1
    ) {
        vector<string> nextLevel;

        for (
            size_t i = 0;
            i < currentLevel.size();
            i += 2
        ) {
            string leftHash =
                currentLevel[i];

            string rightHash =
                (
                    i + 1
                    < currentLevel.size()
                )
                ? currentLevel[i + 1]
                : leftHash;

            string parentHash =
                createParentHash(
                    leftHash,
                    rightHash
                );

            nextLevel.push_back(
                parentHash
            );

            result.internalNodesComputed++;
        }

        currentLevel =
            nextLevel;
    }

    result.rootHash =
        currentLevel.front();

    auto endTime =
        chrono::high_resolution_clock::now();

    result.buildTimeMs =
        chrono::duration<
            double,
            milli
        >(
            endTime - startTime
        ).count();

    return result;
}