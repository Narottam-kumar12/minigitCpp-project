#include "Repository.h"

#include <fstream>
#include <iostream>

using namespace std;

Repository::Repository(const fs::path& path) {
    rootPath = path;
    miniGitPath = rootPath / ".minigit";
}

bool Repository::isRepository() const {
    return fs::exists(miniGitPath);
}

bool Repository::init() {

    if (isRepository()) {
        cout << "MiniGit++ repository already exists.\n";
        return false;
    }

    try {

        // Main internal folders
        fs::create_directories(
            miniGitPath / "objects"
        );

        fs::create_directories(
            miniGitPath / "refs" / "heads"
        );

        fs::create_directories(
            miniGitPath / "cache"
        );
        
        fs::create_directories(miniGitPath / "trees");
        fs::create_directories(miniGitPath / "commits");

        // HEAD file
        ofstream headFile(
            miniGitPath / "HEAD"
        );

        

        if (!headFile) {
            cerr << "Failed to create HEAD file.\n";
            return false;
        }

        headFile << "ref: refs/heads/main\n";
        headFile.close();

        // Main branch
        ofstream mainBranch(
            miniGitPath / "refs" / "heads" / "main"
        );

        if (!mainBranch) {
            cerr << "Failed to create main branch.\n";
            return false;
        }

        mainBranch.close();

        // Empty staging index
        ofstream indexFile(
            miniGitPath / "index"
        );

        if (!indexFile) {
            cerr << "Failed to create index file.\n";
            return false;
        }

        indexFile.close();

        cout
            << "Initialized empty MiniGit++ repository in "
            << miniGitPath
            << "\n";

        return true;
    }

    catch (const fs::filesystem_error& error) {

        cerr
            << "Initialization failed: "
            << error.what()
            << "\n";

        return false;
    }
}