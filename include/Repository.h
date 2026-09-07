#ifndef REPOSITORY_H
#define REPOSITORY_H

#include <filesystem>

using namespace std;

namespace fs = filesystem;

class Repository {
private:
    fs::path rootPath;
    fs::path miniGitPath;

public:
    Repository(const fs::path& path);

    bool init();
    bool isRepository() const;
};

#endif