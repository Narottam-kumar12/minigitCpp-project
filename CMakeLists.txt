cmake_minimum_required(VERSION 3.16)

project(MiniGitPlusPlus)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include_directories(include)

find_package(OpenSSL REQUIRED)

add_executable(
    minigit
    src/main.cpp
    src/Repository.cpp
    src/HashUtils.cpp
    src/ObjectStore.cpp
    src/Index.cpp
    src/MerkleTree.cpp
    src/Commit.cpp
    src/BranchManager.cpp
    src/CommitGraph.cpp
    src/MergeEngine.cpp
    src/MerkleCache.cpp
    src/CachedHasher.cpp
    src/IncrementalMerkleTree.cpp
    src/MerkleBenchmark.cpp
    src/RepositoryStats.cpp
    src/CliUtils.cpp
)

target_link_libraries(
    minigit
    OpenSSL::Crypto
)