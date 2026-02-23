cmake_minimum_required(VERSION 3.16)
project(kimtaesik_noclip_guard LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(kimtaesik_noclip_guard main.cpp)

if (WIN32)
    target_link_libraries(kimtaesik_noclip_guard PRIVATE ws2_32)
endif()
