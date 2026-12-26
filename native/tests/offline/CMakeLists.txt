cmake_minimum_required(VERSION 3.21)
project(mcmat_offline LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
find_package(lz4 CONFIG REQUIRED)
find_package(spdlog CONFIG REQUIRED)
# The plugin's own sources, minus the three that talk to the game.
add_executable(mcmat_offline main.cpp
    ../../src/Scan.cpp ../../src/Text.cpp ../../src/Store.cpp ../../src/Engine.cpp ../../src/Pipeline.cpp)
target_include_directories(mcmat_offline PRIVATE ../../src)
target_compile_definitions(mcmat_offline PRIVATE MCMAT_OFFLINE)
target_compile_options(mcmat_offline PRIVATE /W4 /permissive- /utf-8 /FIPCH.h)
target_link_libraries(mcmat_offline PRIVATE lz4::lz4 spdlog::spdlog bcrypt)
