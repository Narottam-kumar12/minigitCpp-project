#include "MerkleTree.h"
#include "HashUtils.h"

#include <iostream>

using namespace std;

MerkleTree::MerkleTree() {
    root = nullptr;
}

MerkleTree::~MerkleTree() {
    deleteTree(root);
}

string MerkleTree::combineHashes(
    const string& leftHash,
    const string& rightHash
) {

    string combined =
        leftHash + rightHash;

    return HashUtils::hashString(
        combined
    );
}

string MerkleTree::build(
    const vector<string>& hashes
) {

    if (hashes.empty()) {
        root = nullptr;

        return "";
    }

    deleteTree(root);
    root = nullptr;

    vector<MerkleNode*> currentLevel;

    // Create leaf nodes
    for (const string& hash : hashes) {

        currentLevel.push_back(
            new MerkleNode(hash)
        );
    }

    while (currentLevel.size() > 1) {

        vector<MerkleNode*> nextLevel;

        for (
            size_t i = 0;
            i < currentLevel.size();
            i += 2
        ) {

            MerkleNode* left =
                currentLevel[i];

            MerkleNode* right;

            // Odd node → duplicate last hash
            if (i + 1 < currentLevel.size()) {

                right =
                    currentLevel[i + 1];
            }
            else {

                right =
                    new MerkleNode(
                        left->hash
                    );
            }

            string parentHash =
                combineHashes(
                    left->hash,
                    right->hash
                );

            MerkleNode* parent =
                new MerkleNode(
                    parentHash
                );

            parent->left = left;
            parent->right = right;

            nextLevel.push_back(
                parent
            );
        }

        currentLevel =
            nextLevel;
    }

    root =
        currentLevel[0];

    return root->hash;
}

string MerkleTree::getRootHash() const {

    if (root == nullptr) {
        return "";
    }

    return root->hash;
}

void MerkleTree::deleteTree(
    MerkleNode* node
) {

    if (node == nullptr) {
        return;
    }

    deleteTree(node->left);
    deleteTree(node->right);

    delete node;
}

void MerkleTree::printTree(
    MerkleNode* node,
    int depth
) const {

    if (node == nullptr) {
        return;
    }

    printTree(
        node->right,
        depth + 1
    );

    for (int i = 0; i < depth; i++) {
        cout << "    ";
    }

    cout
        << node->hash.substr(0, 12)
        << "..."
        << "\n";

    printTree(
        node->left,
        depth + 1
    );
}

void MerkleTree::print() const {

    if (root == nullptr) {

        cout << "Merkle Tree is empty.\n";

        return;
    }

    cout << "\nMerkle Tree\n";
    cout << "-----------\n";

    printTree(root, 0);
}