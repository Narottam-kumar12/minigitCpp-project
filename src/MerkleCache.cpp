#include "MerkleCache.h"

#include <fstream>
#include <sstream>
#include <stdexcept>

using namespace std;

MerkleCache::MerkleCache(
    const fs::path& repositoryPath
) {
    this->repositoryPath =
        repositoryPath;

    cachePath =
        repositoryPath
        / ".minigit"
        / "cache"
        / "merkle_cache";
}

void MerkleCache::load() {

    entries.clear();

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

        string hash;
        uintmax_t fileSize;
        long long modifiedTime;
        string path;

        ss
            >> hash
            >> fileSize
            >> modifiedTime;

        getline(
            ss,
            path
        );

        if (
            !path.empty()
            && path[0] == ' '
        ) {
            path.erase(
                0,
                1
            );
        }

        if (
            !hash.empty()
            && !path.empty()
        ) {
            entries[path] = {
                hash,
                fileSize,
                modifiedTime
            };
        }
    }
}

void MerkleCache::save() const {

    fs::create_directories(
        cachePath.parent_path()
    );

    ofstream file(
        cachePath
    );

    if (!file) {
        throw runtime_error(
            "Unable to write Merkle cache."
        );
    }

    for (
        const auto& entry :
        entries
    ) {
        file
            << entry.second.hash
            << " "
            << entry.second.fileSize
            << " "
            << entry.second.modifiedTime
            << " "
            << entry.first
            << "\n";
    }
}

bool MerkleCache::hasEntry(
    const string& path
) const {
    return (
        entries.find(path)
        != entries.end()
    );
}

CachedFileEntry MerkleCache::getEntry(
    const string& path
) const {
    auto it =
        entries.find(path);

    if (it == entries.end()) {
        throw runtime_error(
            "Cache entry not found: "
            + path
        );
    }

    return it->second;
}

void MerkleCache::updateEntry(
    const string& path,
    const string& hash,
    uintmax_t fileSize,
    long long modifiedTime
) {
    entries[path] = {
        hash,
        fileSize,
        modifiedTime
    };
}

void MerkleCache::removeEntry(
    const string& path
) {
    entries.erase(
        path
    );
}

const map<string, CachedFileEntry>&
MerkleCache::getEntries() const {
    return entries;
}