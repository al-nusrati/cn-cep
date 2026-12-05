cmake_minimum_required(VERSION 3.20)
project(cn_cep LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_library(p2pcore
    src/common/bytes.cpp
    src/common/crc32.cpp
    src/protocol/packet.cpp
    src/net/udp.cpp
    src/net/reliable.cpp
    src/core/membership.cpp
)
target_include_directories(p2pcore PUBLIC src)
if(WIN32)
    target_link_libraries(p2pcore PUBLIC ws2_32)
endif()

add_executable(peer src/main.cpp)
target_link_libraries(peer p2pcore)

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