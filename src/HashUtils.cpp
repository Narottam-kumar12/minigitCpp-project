#include "HashUtils.h"

#include <openssl/sha.h>

#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>

using namespace std;

string HashUtils::hashString(const string& data) {

    unsigned char hash[SHA256_DIGEST_LENGTH];

    SHA256(
        reinterpret_cast<const unsigned char*>(data.c_str()),
        data.size(),
        hash
    );

    stringstream ss;

    for (int i = 0; i < SHA256_DIGEST_LENGTH; i++) {
        ss << hex
           << setw(2)
           << setfill('0')
           << static_cast<int>(hash[i]);
    }

    return ss.str();
}

string HashUtils::hashFile(const string& filePath) {

    ifstream file(filePath, ios::binary);

    if (!file) {
        throw runtime_error(
            "Cannot open file: " + filePath
        );
    }

    stringstream buffer;

    buffer << file.rdbuf();

    return hashString(
        buffer.str()
    );
}