#ifndef HASH_UTILS_H
#define HASH_UTILS_H

#include <string>

using namespace std;

class HashUtils {
public:
    static string hashString(const string& data);
    static string hashFile(const string& filePath);
};

#endif