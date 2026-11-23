#ifndef INDEX_H
#define INDEX_H

#include <filesystem>
#include <map>
#include <string>

using namespace std;
namespace fs = filesystem;

class Index {
private:
    fs::path indexPath;

    map<string, string> entries;

    void load();

public:
    Index(
        const fs::path& repositoryPath
    );

    void add(
        const string& relativePath,
        const string& hash
    );

    void replaceEntries(
        const map<string, string>& newEntries
    );

    void save() const;

    const map<string, string>&
    getEntries() const;
};

#endif