#ifndef MERKLE_TREE_H
#define MERKLE_TREE_H

#include <string>
#include <vector>

using namespace std;

struct MerkleNode {

    string hash;

    MerkleNode* left;
    MerkleNode* right;

    MerkleNode(
        const string& value
    ) {
        hash = value;

        left = nullptr;
        right = nullptr;
    }
};

class MerkleTree {

private:

    MerkleNode* root;

    string combineHashes(
        const string& leftHash,
        const string& rightHash
    );

    void deleteTree(
        MerkleNode* node
    );

    void printTree(
        MerkleNode* node,
        int depth
    ) const;

public:

    MerkleTree();

    ~MerkleTree();

    string build(
        const vector<string>& hashes
    );

    string getRootHash() const;

    void print() const;
};

#endif