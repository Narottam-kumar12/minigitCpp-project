#include "IncrementalMerkleTree.h"
#include "HashUtils.h"

#include <chrono>
#include <fstream>
#include <sstream>
#include <stdexcept>

using namespace std;

IncrementalMerkleTree::IncrementalMerkleTree(
    const fs::path& repositoryPath
) {
    this->repositoryPath =
        repositoryPath;

    cachePath =
        repositoryPath
        / ".minigit"
        / "cache"
        / "incremental_merkle";

    loadCache();
}

string IncrementalMerkleTree::createLeafHash(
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

string IncrementalMerkleTree::createParentHash(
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

void IncrementalMerkleTree::loadCache() {

    cachedLeaves.clear();
    cachedLevels.clear();

    ifstream file(
        cachePath
    );

    if (!file) {
        return;
    }

    string line;

    while (getline(file, line)) {

        if (line.empty()) {
            continue;
        }

        stringstream ss(line);

        string type;

        getline(
            ss,
            type,
            '\t'
        );

        // ----------------------------------
        // Leaf cache entry
        // ----------------------------------

        if (type == "LEAF") {

            string indexText;
            string objectHash;
            string leafHash;
            string path;

            getline(
                ss,
                indexText,
                '\t'
            );

            getline(
                ss,
                objectHash,
                '\t'
            );

            getline(
                ss,
                leafHash,
                '\t'
            );

            getline(
                ss,
                path
            );

            if (
                indexText.empty()
                || objectHash.empty()
                || leafHash.empty()
                || path.empty()
            ) {
                continue;
            }

            size_t index =
                stoull(
                    indexText
                );

            if (
                cachedLeaves.size()
                <= index
            ) {
                cachedLeaves.resize(
                    index + 1
                );
            }

            cachedLeaves[index] = {
                path,
                objectHash,
                leafHash
            };
        }

        // ----------------------------------
        // Merkle node
        // ----------------------------------

        else if (type == "NODE") {

            string levelText;
            string indexText;
            string hash;

            getline(
                ss,
                levelText,
                '\t'
            );

            getline(
                ss,
                indexText,
                '\t'
            );

            getline(
                ss,
                hash
            );

            if (
                levelText.empty()
                || indexText.empty()
                || hash.empty()
            ) {
                continue;
            }

            size_t level =
                stoull(
                    levelText
                );

            size_t index =
                stoull(
                    indexText
                );

            if (
                cachedLevels.size()
                <= level
            ) {
                cachedLevels.resize(
                    level + 1
                );
            }

            if (
                cachedLevels[level].size()
                <= index
            ) {
                cachedLevels[level].resize(
                    index + 1
                );
            }

            cachedLevels[level][index] =
                hash;
        }
    }
}

void IncrementalMerkleTree::saveCache(
    const vector<CachedMerkleLeaf>& leaves,
    const vector<vector<string>>& levels
) const {
    fs::create_directories(
        cachePath.parent_path()
    );

    ofstream file(
        cachePath
    );

    if (!file) {
        throw runtime_error(
            "Unable to write incremental Merkle cache."
        );
    }

    for (
        size_t i = 0;
        i < leaves.size();
        i++
    ) {
        file
            << "LEAF"
            << "\t"
            << i
            << "\t"
            << leaves[i].objectHash
            << "\t"
            << leaves[i].leafHash
            << "\t"
            << leaves[i].path
            << "\n";
    }

    for (
        size_t level = 0;
        level < levels.size();
        level++
    ) {
        for (
            size_t index = 0;
            index < levels[level].size();
            index++
        ) {
            file
                << "NODE"
                << "\t"
                << level
                << "\t"
                << index
                << "\t"
                << levels[level][index]
                << "\n";
        }
    }
}

string IncrementalMerkleTree::build(
    const map<string, string>& entries
) {
    auto startTime =
        chrono::high_resolution_clock::now();

    stats =
        IncrementalMerkleStats();

    if (entries.empty()) {
        return "";
    }

    vector<CachedMerkleLeaf>
        newLeaves;

    vector<string>
        currentLevel;

    size_t leafIndex = 0;

    // =====================================================
    // Build / reuse leaf nodes
    // =====================================================

    for (
        const auto& entry :
        entries
    ) {
        const string& path =
            entry.first;

        const string& objectHash =
            entry.second;

        stats.leavesChecked++;

        string leafHash;

        bool canReuse = false;

        if (
            leafIndex
            < cachedLeaves.size()
        ) {
            const CachedMerkleLeaf&
                cached =
                    cachedLeaves[
                        leafIndex
                    ];

            if (
                cached.path == path
                &&
                cached.objectHash
                    == objectHash
                &&
                !cached.leafHash.empty()
            ) {
                canReuse =
                    true;

                leafHash =
                    cached.leafHash;
            }
        }

        if (canReuse) {

            stats.leafNodesReused++;
        }
        else {

            leafHash =
                createLeafHash(
                    path,
                    objectHash
                );

            stats.leafNodesRecomputed++;
        }

        newLeaves.push_back({
            path,
            objectHash,
            leafHash
        });

        currentLevel.push_back(
            leafHash
        );

        leafIndex++;
    }

    vector<vector<string>>
        newLevels;

    // Level 0 = leaf hashes.
    newLevels.push_back(
        currentLevel
    );

    size_t level = 1;

    // =====================================================
    // Build / reuse internal nodes
    // =====================================================

    while (
        currentLevel.size() > 1
    ) {
        vector<string>
            nextLevel;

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

            size_t parentIndex =
                i / 2;

            bool canReuse =
                false;

            string parentHash;

            /*
                To reuse an old parent node,
                both of its child hashes must
                be unchanged.
            */

            if (
                level
                    < cachedLevels.size()
                &&
                level - 1
                    < cachedLevels.size()
                &&
                parentIndex
                    < cachedLevels[level].size()
            ) {
                const vector<string>&
                    oldChildren =
                        cachedLevels[
                            level - 1
                        ];

                bool leftMatches =
                    (
                        i
                        < oldChildren.size()
                        &&
                        oldChildren[i]
                            == leftHash
                    );

                bool rightMatches =
                    false;

                if (
                    i + 1
                    < currentLevel.size()
                ) {
                    rightMatches =
                        (
                            i + 1
                                < oldChildren.size()
                            &&
                            oldChildren[i + 1]
                                == rightHash
                        );
                }
                else {
                    rightMatches =
                        leftMatches;
                }

                if (
                    leftMatches
                    && rightMatches
                    && !cachedLevels[level]
                            [parentIndex]
                            .empty()
                ) {
                    canReuse =
                        true;

                    parentHash =
                        cachedLevels[level]
                            [parentIndex];
                }
            }

            if (canReuse) {

                stats.internalNodesReused++;
            }
            else {

                parentHash =
                    createParentHash(
                        leftHash,
                        rightHash
                    );

                stats.internalNodesRecomputed++;
            }

            nextLevel.push_back(
                parentHash
            );
        }

        newLevels.push_back(
            nextLevel
        );

        currentLevel =
            nextLevel;

        level++;
    }

    string rootHash =
        currentLevel.front();

    saveCache(
        newLeaves,
        newLevels
    );

    auto endTime =
        chrono::high_resolution_clock::now();

    stats.buildTimeMs =
        chrono::duration<
            double,
            milli
        >(
            endTime - startTime
        ).count();

    // New cache becomes active cache.
    cachedLeaves =
        newLeaves;

    cachedLevels =
        newLevels;

    return rootHash;
}

const IncrementalMerkleStats&
IncrementalMerkleTree::getStats() const {
    return stats;
}