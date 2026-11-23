#include "CommitGraph.h"

#include <fstream>
#include <queue>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <climits>

using namespace std;

CommitGraph::CommitGraph(
    const fs::path& repositoryPath
) {
    this->repositoryPath =
        repositoryPath;
}

vector<string> CommitGraph::getParents(
    const string& commitId
) const {
    vector<string> parents;

    if (commitId.empty()) {
        return parents;
    }

    fs::path commitPath =
        repositoryPath
        / ".minigit"
        / "commits"
        / commitId;

    ifstream commitFile(commitPath);

    if (!commitFile) {
        throw runtime_error(
            "Commit not found: "
            + commitId
        );
    }

    string line;

    while (getline(commitFile, line)) {
        if (line.rfind("parent ", 0) == 0) {
            string parentId =
                line.substr(7);

            if (!parentId.empty()) {
                parents.push_back(
                    parentId
                );
            }
        }
    }

    return parents;
}

string CommitGraph::findMergeBase(
    const string& commitA,
    const string& commitB
) const {
    if (
        commitA.empty()
        || commitB.empty()
    ) {
        return "";
    }

    unordered_map<string, int>
        distanceFromA;

    queue<pair<string, int>>
        queueA;

    queueA.push({
        commitA,
        0
    });

    while (!queueA.empty()) {
        auto current =
            queueA.front();

        queueA.pop();

        string commitId =
            current.first;

        int distance =
            current.second;

        if (
            distanceFromA.find(commitId)
            != distanceFromA.end()
        ) {
            continue;
        }

        distanceFromA[commitId] =
            distance;

        vector<string> parents =
            getParents(commitId);

        for (const string& parent : parents) {
            queueA.push({
                parent,
                distance + 1
            });
        }
    }

    unordered_set<string>
        visitedB;

    queue<pair<string, int>>
        queueB;

    queueB.push({
        commitB,
        0
    });

    string bestBase = "";

    int bestScore =
        INT_MAX;

    while (!queueB.empty()) {
        auto current =
            queueB.front();

        queueB.pop();

        string commitId =
            current.first;

        int distanceB =
            current.second;

        if (
            visitedB.find(commitId)
            != visitedB.end()
        ) {
            continue;
        }

        visitedB.insert(
            commitId
        );

        auto it =
            distanceFromA.find(commitId);

        if (
            it != distanceFromA.end()
        ) {
            int score =
                it->second
                + distanceB;

            if (score < bestScore) {
                bestScore =
                    score;

                bestBase =
                    commitId;
            }
        }

        vector<string> parents =
            getParents(commitId);

        for (const string& parent : parents) {
            queueB.push({
                parent,
                distanceB + 1
            });
        }
    }

    return bestBase;
}