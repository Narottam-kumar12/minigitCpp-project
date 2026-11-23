#include "CachedHasher.h"
#include "HashUtils.h"

#include <chrono>
#include <stdexcept>

using namespace std;

CachedHasher::CachedHasher(
    const fs::path& repositoryPath
) : repositoryPath(repositoryPath),
    cache(repositoryPath) {

    cache.load();
}

long long CachedHasher::getModifiedTime(
    const fs::path& filePath
) const {
    auto fileTime =
        fs::last_write_time(
            filePath
        );

    auto duration =
        fileTime.time_since_epoch();

    return chrono::duration_cast<
        chrono::nanoseconds
    >(duration).count();
}

HashResult CachedHasher::hashFile(
    const fs::path& filePath,
    const string& relativePath
) {
    // One file is being checked.
    stats.filesChecked++;

    if (
        !fs::exists(filePath)
        || !fs::is_regular_file(filePath)
    ) {
        throw runtime_error(
            "File does not exist: "
            + filePath.string()
        );
    }

    uintmax_t currentSize =
        fs::file_size(
            filePath
        );

    long long currentModifiedTime =
        getModifiedTime(
            filePath
        );

    // -----------------------------
    // Check persistent cache
    // -----------------------------
    if (
        cache.hasEntry(
            relativePath
        )
    ) {
        CachedFileEntry cached =
            cache.getEntry(
                relativePath
            );

        if (
            cached.fileSize
                == currentSize
            &&
            cached.modifiedTime
                == currentModifiedTime
        ) {
            stats.cacheHits++;

            return {
                cached.hash,
                true
            };
        }
    }

    // -----------------------------
    // Cache miss
    // SHA-256 needs recomputation
    // -----------------------------
    stats.cacheMisses++;
    stats.filesRehashed++;

    string hash =
        HashUtils::hashFile(
            filePath.string()
        );

    cache.updateEntry(
        relativePath,
        hash,
        currentSize,
        currentModifiedTime
    );

    cacheDirty = true;

    return {
        hash,
        false
    };
}

bool CachedHasher::isCacheDirty() const {
    return cacheDirty;
}

void CachedHasher::saveCache() {
    if (!cacheDirty) {
        return;
    }
    cache.save();

    cacheDirty = false;
}

const CacheStats&
CachedHasher::getStats() const {
    return stats;
}