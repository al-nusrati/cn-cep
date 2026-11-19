cmake_minimum_required(VERSION 3.20)
project(p2p_udp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(peer src/main.cpp)