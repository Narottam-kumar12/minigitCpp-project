#ifndef OBJECT_STORE_H
#define OBJECT_STORE_H

#include <filesystem>
#include <string>

using namespace std;
namespace fs = filesystem;

class ObjectStore {
private:
    fs::path objectsPath;

public:
    ObjectStore(
        const fs::path& repositoryPath
    );

    string storeFile(
        const fs::path& filePath
    );

    bool objectExists(
        const string& hash
    ) const;

    void restoreObject(
        const string& hash,
        const fs::path& destinationPath
    ) const;

    string storeFileWithHash(
        const fs::path& filePath,
        const string& hash
    );
};

#endif