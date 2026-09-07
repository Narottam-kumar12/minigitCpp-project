#include "ObjectStore.h"
#include "HashUtils.h"

#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

using namespace std;

ObjectStore::ObjectStore(const fs::path& repositoryPath) {
    objectsPath = repositoryPath / ".minigit" / "objects";
}

bool ObjectStore::objectExists(const string& hash) const {
    return fs::exists(objectsPath / hash);
}

string ObjectStore::storeFile(const fs::path& filePath) {

    if (!fs::exists(filePath)) {
        throw runtime_error(
            "File does not exist: " + filePath.string()
        );
    }

    if (!fs::is_regular_file(filePath)) {
        throw runtime_error(
            "Not a regular file: " + filePath.string()
        );
    }

    ifstream inputFile(
        filePath,
        ios::binary
    );

    if (!inputFile) {
        throw runtime_error(
            "Unable to open file: " + filePath.string()
        );
    }

    stringstream buffer;

    buffer << inputFile.rdbuf();

    string content = buffer.str();

    string hash =
        HashUtils::hashString(content);

    fs::path objectPath =
        objectsPath / hash;

    // Same object already stored
    if (fs::exists(objectPath)) {

        cout
            << "Object already exists: "
            << hash
            << "\n";

        return hash;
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

    objectFile.write(
        content.data(),
        content.size()
    );

    objectFile.close();

    cout
        << "Stored object: "
        << hash
        << "\n";

    return hash;
}