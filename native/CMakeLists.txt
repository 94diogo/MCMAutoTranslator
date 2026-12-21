cmake_minimum_required(VERSION 3.21)

project(MCMAutoTranslator VERSION 1.6.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")

# CommonLibSSE-NG (alandtse, tag v16.12.0): the checkout FollowerNameplates pins
# as a submodule. SE + AE in one DLL, no VR.
set(COMMONLIB_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../FollowerNameplates/extern/CommonLibSSE-NG")
set(ENABLE_SKYRIM_SE ON CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_AE ON CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_VR OFF CACHE BOOL "" FORCE)
set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(SKSE_SUPPORT_PATCH_SAFETY OFF CACHE BOOL "" FORCE)
set(COMMONLIB_PREBUILT OFF CACHE BOOL "" FORCE)
set(COMMONLIB_ENABLE_IPO OFF CACHE BOOL "" FORCE)
add_subdirectory(${COMMONLIB_DIR} ${CMAKE_BINARY_DIR}/commonlib EXCLUDE_FROM_ALL)
include(${COMMONLIB_DIR}/cmake/CommonLibSSE.cmake)

find_package(spdlog CONFIG REQUIRED)
find_package(lz4 CONFIG REQUIRED)

add_commonlibsse_plugin(MCMAutoTranslator
    AUTHOR "SirTanejo"
    USE_ADDRESS_LIBRARY
    SOURCES
        src/main.cpp
        src/Text.cpp
        src/Store.cpp
        src/Engine.cpp
        src/Worker.cpp src/Pipeline.cpp
        src/Hook.cpp
        src/Scan.cpp
        src/Api.cpp)

target_include_directories(MCMAutoTranslator PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(MCMAutoTranslator PRIVATE spdlog::spdlog lz4::lz4)
target_precompile_headers(MCMAutoTranslator PRIVATE src/PCH.h)
target_compile_definitions(MCMAutoTranslator PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_compile_options(MCMAutoTranslator PRIVATE /W4 /permissive- /Zc:preprocessor /utf-8)

# Optional file: translates Prisma UI / Magelight UI pages through the main plugin's API.
add_commonlibsse_plugin(MCMAutoTranslator_WebUI
    NAME "MCMAutoTranslator_WebUI"
    AUTHOR "SirTanejo"
    USE_ADDRESS_LIBRARY
    SOURCES
        webui/main.cpp
        webui/Bridge.cpp
        webui/Prisma.cpp
        webui/Magelight.cpp
        webui/Scan.cpp)

target_include_directories(MCMAutoTranslator_WebUI PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/webui)
target_link_libraries(MCMAutoTranslator_WebUI PRIVATE spdlog::spdlog)
target_precompile_headers(MCMAutoTranslator_WebUI PRIVATE src/PCH.h)
target_compile_definitions(MCMAutoTranslator_WebUI PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_compile_options(MCMAutoTranslator_WebUI PRIVATE /W4 /permissive- /Zc:preprocessor /utf-8)
