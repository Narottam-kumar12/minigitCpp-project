#include "ObjectStore.h"
#include "HashUtils.h"

#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace std;

ObjectStore::ObjectStore(
    const fs::path& repositoryPath
) {
    objectsPath =
        repositoryPath
        / ".minigit"
        / "objects";
}

bool ObjectStore::objectExists(
    const string& hash
) const {
    return fs::exists(
        objectsPath / hash
    );
}

string ObjectStore::storeFile(
    const fs::path& filePath
) {
    if (!fs::exists(filePath)) {
        throw runtime_error(
            "File does not exist: "
            + filePath.string()
        );
    }

    if (!fs::is_regular_file(filePath)) {
        throw runtime_error(
            "Not a regular file: "
            + filePath.string()
        );
    }

    // Compute SHA-256 normally.
    string hash =
        HashUtils::hashFile(
            filePath.string()
        );

    // Reuse common storage logic.
    return storeFileWithHash(
        filePath,
        hash
    );
}

string ObjectStore::storeFileWithHash(
    const fs::path& filePath,
    const string& hash
) {
    if (!fs::exists(filePath)) {
        throw runtime_error(
            "File does not exist: "
            + filePath.string()
        );
    }

    if (!fs::is_regular_file(filePath)) {
        throw runtime_error(
            "Not a regular file: "
            + filePath.string()
        );
    }

    fs::path objectPath =
        objectsPath / hash;

    // Same content already stored.
    if (fs::exists(objectPath)) {
        cout
            << "Object already exists: "
            << hash
            << "\n";

        return hash;
    }

    ifstream inputFile(
        filePath,
        ios::binary
    );

    if (!inputFile) {
        throw runtime_error(
            "Unable to open file: "
            + filePath.string()
        );
    }

    ofstream objectFile(
        objectPath,
        ios::binary
    );

    if (!objectFile) {
        throw runtime_error(
            "Unable to create object file."
        );
    }

    // Directly copy file content.
    // No SHA-256 is recomputed here.
    objectFile
        << inputFile.rdbuf();

    objectFile.close();

    cout
        << "Stored object: "
        << hash
        << "\n";

    return hash;
}

void ObjectStore::restoreObject(
    const string& hash,
    const fs::path& destinationPath
) const {
    fs::path objectPath =
        objectsPath / hash;

    if (!fs::exists(objectPath)) {
        throw runtime_error(
            "Object not found: "
            + hash
        );
    }

    if (destinationPath.has_parent_path()) {
        fs::create_directories(
            destinationPath.parent_path()
        );
    }

    ifstream objectFile(
        objectPath,
        ios::binary
    );

    if (!objectFile) {
        throw runtime_error(
            "Unable to read object: "
            + hash
        );
    }

    ofstream outputFile(
        destinationPath,
        ios::binary
    );

    if (!outputFile) {
        throw runtime_error(
            "Unable to restore file: "
            + destinationPath.string()
        );
    }

    outputFile
        << objectFile.rdbuf();
}