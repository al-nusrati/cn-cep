cmake_minimum_required(VERSION 3.20)
project(cn_cep LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# optimise (SHA-256 of a 10 MB file: 1.5 s without, 0.15 s with), but keep assert() on for the tests
if(NOT CMAKE_BUILD_TYPE)
    add_compile_options(-O2)
endif()

add_library(p2pcore
    src/common/bytes.cpp
    src/common/crc32.cpp
    src/protocol/packet.cpp
    src/net/udp.cpp
    src/net/reliable.cpp
    src/core/membership.cpp
    src/core/chat.cpp
    src/core/blob.cpp
    src/core/files.cpp
    src/core/engine.cpp
    src/app/json.cpp
)
target_include_directories(p2pcore PUBLIC src)
find_package(Threads REQUIRED)
target_link_libraries(p2pcore PUBLIC Threads::Threads)
if(WIN32)
    target_link_libraries(p2pcore PUBLIC ws2_32)
endif()

add_executable(peer src/main.cpp)
target_link_libraries(peer p2pcore)
# MinGW: link the C++ runtime into peer.exe, so it runs on a computer without MSYS2
if(MINGW)
    target_link_options(peer PRIVATE -static)
endif()

add_executable(test_bytes tests/test_bytes.cpp)
target_link_libraries(test_bytes p2pcore)

add_executable(test_crc32 tests/test_crc32.cpp)
target_link_libraries(test_crc32 p2pcore)

add_executable(test_packet tests/test_packet.cpp)
target_link_libraries(test_packet p2pcore)

add_executable(test_udp tests/test_udp.cpp)
target_link_libraries(test_udp p2pcore)

add_executable(test_reliable tests/test_reliable.cpp)
target_link_libraries(test_reliable p2pcore)

add_executable(test_membership tests/test_membership.cpp)
target_link_libraries(test_membership p2pcore)

add_executable(test_json tests/test_json.cpp)
target_link_libraries(test_json p2pcore)

add_executable(test_chat tests/test_chat.cpp)
target_link_libraries(test_chat p2pcore)

add_executable(test_blob tests/test_blob.cpp)
target_link_libraries(test_blob p2pcore)

# ---- storage (Faryal) ----
target_include_directories(p2pcore PUBLIC third_party)
target_sources(p2pcore PRIVATE
    src/storage/chunker.cpp
    src/storage/hash.cpp
    src/storage/placement.cpp
    src/storage/manifest.cpp
)

add_executable(test_chunker tests/test_chunker.cpp)
target_link_libraries(test_chunker p2pcore)

add_executable(test_hash tests/test_hash.cpp)
target_link_libraries(test_hash p2pcore)

add_executable(test_placement tests/test_placement.cpp)
target_link_libraries(test_placement p2pcore)

add_executable(test_manifest tests/test_manifest.cpp)
target_link_libraries(test_manifest p2pcore)

add_executable(test_placement_1000 tests/test_placement_1000.cpp)
target_link_libraries(test_placement_1000 p2pcore)