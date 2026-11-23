#include "CliUtils.h"

#include <iostream>

using namespace std;

void CliUtils::printHelp() {

    cout
        << "\nMiniGit++ - Educational Version Control System\n"
        << "==============================================\n\n"

        << "Usage:\n"
        << "  minigit <command> [options]\n\n"

        << "Repository Commands\n"
        << "-------------------\n"
        << "  init [directory]          Initialize a repository\n"
        << "  add <path>                Stage a file or directory\n"
        << "  add .                     Stage all project files\n"
        << "  commit -m <message>       Create a commit\n"
        << "  log                        Show commit history\n\n"

        << "Branching & Merging\n"
        << "-------------------\n"
        << "  branch                     List branches\n"
        << "  branch <name>              Create a branch\n"
        << "  checkout <branch>          Switch branch\n"
        << "  merge <branch>             Merge branch into current branch\n\n"

        << "Merkle / Optimization\n"
        << "---------------------\n"
        << "  write-tree                 Build baseline Merkle tree\n"
        << "  write-tree-opt             Build incremental Merkle tree\n"
        << "  benchmark-merkle           Compare baseline and optimized trees\n\n"

        << "Repository Analytics\n"
        << "--------------------\n"
        << "  stats                      Show repository statistics\n\n"

        << "General\n"
        << "-------\n"
        << "  --help, -h                 Show this help\n"
        << "  --version, -v              Show version\n\n";
}

void CliUtils::printVersion() {

    cout
        << "MiniGit++ version 1.0.0\n";
}

bool CliUtils::isRepository(
    const fs::path& path
) {

    return fs::exists(
        path / ".minigit"
    );
}

void CliUtils::printNotRepositoryError() {

    cerr
        << "Error: not a MiniGit++ repository.\n"
        << "Run 'minigit init' first.\n";
}

string CliUtils::shortHash(
    const string& hash,
    size_t length
) {

    if (hash.size() <= length) {
        return hash;
    }

    return hash.substr(
        0,
        length
    );
}