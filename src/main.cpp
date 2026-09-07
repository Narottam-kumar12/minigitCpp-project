#include <filesystem>
#include <iostream>
#include <string>

#include "Repository.h"
#include "HashUtils.h"
#include "ObjectStore.h"
#include "Index.h"
#include "MerkleTree.h"
#include "Commit.h"

using namespace std;

namespace fs = filesystem;

void printHelp() {

    cout
        << "MiniGit++ - Optimized Version Control System\n\n"

        << "Usage:\n"

        << "  minigit init [directory]\n"
        << "  minigit add <file>\n"
        << "  minigit hash-object <file>\n"
        << "  minigit write-tree\n"
        << "  minigit commit -m \"message\"\n"
        << "  minigit log\n"
        << "  minigit --help\n";
}

int main(int argc, char* argv[]) {

    if (argc < 2) {
        printHelp();
        return 1;
    }

    string command = argv[1];

    // Help command
    if (command == "--help" || command == "-h") {
             printHelp();
             return 0;
    }


    if (command == "hash-object") {

         if (argc != 3) {

             cerr
                << "Usage: minigit hash-object <file>\n";

            return 1;
         }

        fs::path filePath = argv[2];

       try {

           ObjectStore store(
               fs::current_path()
           );

          string hash =
              store.storeFile(filePath);

           cout
               << "Object ID: "
               << hash
               << "\n";

            return 0;
        }

        catch (const exception& error) {

          cerr
              << "Error: "
              << error.what()
              << "\n";

              return 1;
            }
        }
    
    //--hash-test camand

     if (command == "--hash-test") {

        string text = "hello";

        cout << "Input: " << text << "\n";

        cout
            << "SHA-256: "
            << HashUtils::hashString(text)
            << "\n";

          return 0;
        }

    //add cammand
    if (command == "add") {

        if (argc != 3) {

           cerr
              << "Usage: minigit add <file>\n";

            return 1;
       }

       fs::path repositoryPath =
          fs::current_path();

       fs::path miniGitPath =
           repositoryPath / ".minigit";

       if (!fs::exists(miniGitPath)) {

            cerr
              << "Not a MiniGit++ repository.\n"
              << "Run 'minigit init' first.\n";

            return 1;
       }

       fs::path filePath = argv[2];

       if (!fs::exists(filePath)) {

          cerr
              << "File does not exist: "
              << filePath
               << "\n";

            return 1;
       }

       if (!fs::is_regular_file(filePath)) {

           cerr
              << "Only regular files are supported right now.\n";

           return 1;
        }

       try {

           ObjectStore objectStore(
              repositoryPath
           );

          string hash =
              objectStore.storeFile(filePath);

           fs::path absoluteFile =
              fs::absolute(filePath);

            fs::path relativeFile =
               fs::relative(
                  absoluteFile,
                  repositoryPath
               );

            Index index(repositoryPath);

           index.add(
              relativeFile.generic_string(),
              hash
           );

            index.save();

            cout
              << "Added to staging area: "
               << relativeFile.generic_string()
               << "\n";

            return 0;
        }

       catch (const exception& error) {

          cerr
              << "Error: "
              << error.what()
              << "\n";

           return 1;
       }
    }

    //write tree
    if (command == "write-tree") {

       fs::path repositoryPath =
           fs::current_path();

       if (
           !fs::exists(
               repositoryPath / ".minigit"
          )
       ) {

         cerr
             << "Not a MiniGit++ repository.\n";

          return 1;
        }

        try {

           Index index(
               repositoryPath
           );

            const auto& entries =
               index.getEntries();

            if (entries.empty()) {

               cerr
                   << "Staging area is empty.\n"
                   << "Use 'minigit add <file>' first.\n";

                return 1;
            }

            vector<string> hashes;

            cout << "\nStaged Files\n";
            cout << "------------\n";

            for (
               const auto& entry : entries
            ) {

               cout
                  << entry.first
                  << " -> "
                  << entry.second.substr(0, 12)
                  << "...\n";

                hashes.push_back(
                  entry.second
                );
            }

            MerkleTree tree;

            string rootHash =
               tree.build(hashes);

            cout
               << "\nMerkle Root: "
               << rootHash
               << "\n";

            tree.print();

           return 0;
        }

        catch (
           const exception& error
        ) {

          cerr
              << "Error: "
              << error.what()
              << "\n";

          return 1;
        }
    }
    //commit cammand
    if (command == "commit") {

       if (
           argc != 4 ||
           string(argv[2]) != "-m"
        ) {

         cerr
              << "Usage: minigit commit -m \"message\"\n";

          return 1;
        }

        fs::path repositoryPath =
           fs::current_path();

        if (
          !fs::exists(
             repositoryPath / ".minigit"
          )
        ) {

         cerr
             << "Not a MiniGit++ repository.\n";

          return 1;
        }

        string message =
          argv[3];

        try {

           Index index(
               repositoryPath
            );

            const auto& entries =
                index.getEntries();

            Commit commit(
               repositoryPath
            );

            string commitId =
               commit.create(
                  message,
                  entries
                );

            cout
              << "Created commit: "
              << commitId
              << "\n";

             return 0;
        }

        catch (const exception& error) {

           cerr
              << "Error: "
              << error.what()
              << "\n";

            return 1;
        }
    }

    // Log command

    if (command == "log") {

       if (argc != 2) {
           cerr << "Usage: minigit log\n";
           return 1;
        }

        fs::path repositoryPath =
            fs::current_path();

        if (
           !fs::exists(
               repositoryPath / ".minigit"
            )
        ) {
           cerr
               << "Not a MiniGit++ repository.\n";
           return 1;
        }

        try {
            Commit commit(repositoryPath);

            commit.showLog();

            return 0;
         }
        catch (const exception& error) {
           cerr
              << "Error: "
               << error.what()
               << "\n";

            return 1;
       }
    }

    // Init command
    if (command == "init") {

        if (argc > 3) {
            cerr << "Usage: minigit init [directory]\n";
            return 1;
        }

        fs::path targetDirectory;

        if (argc == 3) {
            targetDirectory = fs::path(argv[2]);
        }
        else {
            targetDirectory = fs::current_path();
        }

        // Create directory if it doesn't exist
        if (!fs::exists(targetDirectory)) {

            error_code error;

            if (!fs::create_directories(
                    targetDirectory,
                    error
                )) {

                cerr
                    << "Failed to create directory: "
                    << targetDirectory
                    << "\n";

                return 1;
            }
        }

        Repository repo(targetDirectory);

        return repo.init() ? 0 : 1;
    }

    cerr
        << "Unknown command: "
        << command
        << "\n";

    return 1;
}