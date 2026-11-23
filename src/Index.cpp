#include "Index.h"

#include <fstream>
#include <sstream>
#include <stdexcept>

using namespace std;

Index::Index(
    const fs::path& repositoryPath
) {
    indexPath =
        repositoryPath
        / ".minigit"
        / "index";

    load();
}

void Index::load() {

    entries.clear();

    ifstream file(
        indexPath
    );

    if (!file) {
        return;
    }

    string line;

    while (
        getline(
            file,
            line
        )
    ) {

        if (line.empty()) {
            continue;
        }

        stringstream ss(
            line
        );

        string hash;
        string path;

        ss >> hash;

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
            entries[path] =
                hash;
        }
    }
}

void Index::add(
    const string& relativePath,
    const string& hash
) {

    entries[relativePath] =
        hash;
}

void Index::replaceEntries(
    const map<string, string>& newEntries
) {

    entries =
        newEntries;

    save();
}

void Index::save() const {

    ofstream file(
        indexPath
    );

    if (!file) {
        throw runtime_error(
            "Unable to write .minigit/index"
        );
    }

    for (
        const auto& entry :
        entries
    ) {

        file
            << entry.second
            << " "
            << entry.first
            << "\n";
    }
}

const map<string, string>&
Index::getEntries() const {

    return entries;
}