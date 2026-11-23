#ifndef CLI_UTILS_H
#define CLI_UTILS_H

#include <filesystem>
#include <string>

using namespace std;

namespace fs = filesystem;

class CliUtils {
public:
    static void printHelp();

    static void printVersion();

    static bool isRepository(
        const fs::path& path
    );

    static void printNotRepositoryError();

    static string shortHash(
        const string& hash,
        size_t length = 12
    );
};

#endif