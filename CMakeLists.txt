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
)

target_link_libraries(
    minigit
    OpenSSL::Crypto
)