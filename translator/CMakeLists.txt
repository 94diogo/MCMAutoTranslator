# MCM Auto Translator - translation engine (mcmat_translator.dll + mcmat_cli.exe)
#
# Builds Mozilla's Firefox Translations inference engine (extern/translations/inference:
# bergamot-translator sources + marian-fork) with MSVC, statically, without MKL/OpenBLAS,
# and wraps it in a small C API DLL. See build.ps1 for the full recipe.
cmake_minimum_required(VERSION 3.21)

# Sub-projects declare old minimum versions: make them honour CMAKE_MSVC_RUNTIME_LIBRARY and
# normal-variable option overrides.
set(CMAKE_POLICY_DEFAULT_CMP0091 NEW)
set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")   # /MT: no VC++ redistributable needed

project(mcmat_translator VERSION 1.0.1 LANGUAGES C CXX)

if(NOT MSVC)
  message(FATAL_ERROR "This build is for MSVC (x64). Run it from a Visual Studio developer prompt; see build.ps1.")
endif()
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(INFERENCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/extern/translations/inference)
set(MARIAN_DIR ${INFERENCE_DIR}/marian-fork)
set(SSPLIT_DIR ${INFERENCE_DIR}/3rd_party/ssplit-cpp)
if(NOT EXISTS ${MARIAN_DIR}/src/3rd_party/intgemm/CMakeLists.txt)
  message(FATAL_ERROR "extern/translations is missing or its submodules are not checked out. Run build.ps1.")
endif()

# Instruction set the compiler may use. In Marian's CMake "x86-64-v2" maps to MSVC's baseline x64
# (/arch:SSE2) and "native" to /arch:AVX2. The baseline is the default: the DLL then loads on any
# x64 CPU, and it is not slower, because the hot loops are intgemm's hand-written kernels, which
# pick SSSE3 / AVX2 / AVX512 at run time regardless of this setting (measured: see RESULTS.md).
set(BUILD_ARCH "x86-64-v2" CACHE STRING "Marian BUILD_ARCH (x86-64-v2 = baseline x64, native = AVX2)")

# ---------------------------------------------------------------------------------------------
# PCRE2 (needed by ssplit-cpp, the sentence splitter). Static, 8-bit only, no JIT.
include(FetchContent)
set(PCRE2_BUILD_PCRE2_8 ON)
set(PCRE2_BUILD_PCRE2_16 OFF)
set(PCRE2_BUILD_PCRE2_32 OFF)
set(PCRE2_BUILD_PCRE2GREP OFF)
set(PCRE2_BUILD_TESTS OFF)
set(PCRE2_SUPPORT_JIT OFF)
set(PCRE2_STATIC_RUNTIME ON)
set(BUILD_SHARED_LIBS OFF)
set(BUILD_STATIC_LIBS ON)
FetchContent_Declare(pcre2
  URL https://github.com/PCRE2Project/pcre2/releases/download/pcre2-10.44/pcre2-10.44.tar.gz
  URL_HASH SHA256=86b9cb0aa3bcb7994faa88018292bc704cdbb708e785f7c74352ff6ea7d3175b
  SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/extern/pcre2
  EXCLUDE_FROM_ALL)
FetchContent_MakeAvailable(pcre2)
if(TARGET pcre2-8-static)
  set(PCRE2_TARGET pcre2-8-static)
else()
  set(PCRE2_TARGET pcre2-8)
endif()

# ---------------------------------------------------------------------------------------------
# Marian (inference/marian-fork). Options: CPU only, no MKL, no BLAS lookup, library only.
set(COMPILE_CUDA OFF)
set(COMPILE_CPU ON)
set(USE_MKL OFF)
set(USE_FBGEMM OFF)
set(USE_NCCL OFF)
set(USE_MPI OFF)
set(USE_DOXYGEN OFF)
set(USE_SENTENCEPIECE ON)
set(USE_STATIC_LIBS ON)
set(COMPILE_LIBRARY_ONLY ON)
set(COMPILE_TESTS OFF)
set(COMPILE_EXAMPLES OFF)
set(COMPILE_SERVER OFF)
set(COMPILE_WASM OFF)
set(USE_WASM_COMPATIBLE_SOURCE OFF)
set(SPM_ENABLE_TCMALLOC OFF)
set(SPM_USE_BUILTIN_PROTOBUF ON)
set(CMAKE_DISABLE_FIND_PACKAGE_BLAS ON)   # never pick up a stray OpenBLAS/MKL from PATH
set(CMAKE_DISABLE_FIND_PACKAGE_MKL ON)
set(CMAKE_DISABLE_FIND_PACKAGE_Doxygen ON)

# Extra definitions for everything below (Marian, bergamot and our own sources):
#   USE_MCMAT_SGEMM       float matrix product comes from src/mcmat_sgemm.cpp
#   USE_MCMAT_SGEMM / MARIAN_NO_CALLSTACK / MARIAN_SKIP_SUBMODULE_UPDATE: patches/0001-marian-fork.patch
#   MARIAN_NO_CALLSTACK   ABORT() does not walk the stack with dbghelp
#   SPM_THROW_ON_ABORT    SentencePiece CHECK()/LOG(FATAL) throw instead of exit(-1) (patches/0002)
set(MARIAN_SKIP_SUBMODULE_UPDATE ON)
add_compile_definitions(USE_MCMAT_SGEMM=1 MARIAN_NO_CALLSTACK=1 SPM_THROW_ON_ABORT=1)

add_subdirectory(${MARIAN_DIR} ${CMAKE_BINARY_DIR}/marian EXCLUDE_FROM_ALL)

# Compile our side with exactly the flags, definitions and include paths Marian uses, so that
# headers shared between the libraries see the same configuration.
get_directory_property(MARIAN_CXX_FLAGS DIRECTORY ${MARIAN_DIR} DEFINITION CMAKE_CXX_FLAGS)
get_directory_property(MARIAN_CXX_FLAGS_RELEASE DIRECTORY ${MARIAN_DIR} DEFINITION CMAKE_CXX_FLAGS_RELEASE)
get_directory_property(MARIAN_DEFINITIONS DIRECTORY ${MARIAN_DIR} COMPILE_DEFINITIONS)
get_property(MARIAN_INCLUDES DIRECTORY ${MARIAN_DIR}/src PROPERTY INCLUDE_DIRECTORIES)
set(CMAKE_CXX_FLAGS "${MARIAN_CXX_FLAGS}")
set(CMAKE_CXX_FLAGS_RELEASE "${MARIAN_CXX_FLAGS_RELEASE}")
add_compile_definitions(${MARIAN_DEFINITIONS})
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
message(STATUS "mcmat: CXX flags (release): ${CMAKE_CXX_FLAGS_RELEASE}")
message(STATUS "mcmat: definitions from Marian: ${MARIAN_DEFINITIONS}")

# ---------------------------------------------------------------------------------------------
# ssplit-cpp (sentence splitter), built directly from its two sources.
add_library(ssplit STATIC ${SSPLIT_DIR}/src/ssplit/ssplit.cpp ${SSPLIT_DIR}/src/ssplit/regex.cpp)
target_include_directories(ssplit PUBLIC ${SSPLIT_DIR}/src/ssplit)
target_compile_definitions(ssplit PUBLIC PCRE2_STATIC PCRE2_CODE_UNIT_WIDTH=8)
target_link_libraries(ssplit PUBLIC ${PCRE2_TARGET})

# ---------------------------------------------------------------------------------------------
# bergamot-translator (inference/src/translator), same source list as upstream's CMakeLists.
set(BERGAMOT_DIR ${INFERENCE_DIR}/src/translator)
add_library(bergamot-translator-source STATIC
  ${BERGAMOT_DIR}/byte_array_util.cpp
  ${BERGAMOT_DIR}/text_processor.cpp
  ${BERGAMOT_DIR}/translation_model.cpp
  ${BERGAMOT_DIR}/request.cpp
  ${BERGAMOT_DIR}/batching_pool.cpp
  ${BERGAMOT_DIR}/aggregate_batching_pool.cpp
  ${BERGAMOT_DIR}/response_builder.cpp
  ${BERGAMOT_DIR}/quality_estimator.cpp
  ${BERGAMOT_DIR}/batch.cpp
  ${BERGAMOT_DIR}/annotation.cpp
  ${BERGAMOT_DIR}/service.cpp
  ${BERGAMOT_DIR}/parser.cpp
  ${BERGAMOT_DIR}/response.cpp
  ${BERGAMOT_DIR}/html.cpp
  ${BERGAMOT_DIR}/xh_scanner.cpp)
target_include_directories(bergamot-translator-source PUBLIC
  ${INFERENCE_DIR} ${INFERENCE_DIR}/src ${MARIAN_INCLUDES} ${CMAKE_BINARY_DIR}/marian/src)
target_link_libraries(bergamot-translator-source PUBLIC marian ssplit)

# ---------------------------------------------------------------------------------------------
# The DLL and the test CLI.
execute_process(COMMAND git rev-parse --short HEAD WORKING_DIRECTORY ${INFERENCE_DIR}
  OUTPUT_VARIABLE TRANSLATIONS_SHA OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
file(STRINGS ${INFERENCE_DIR}/BERGAMOT_VERSION BERGAMOT_VERSION LIMIT_COUNT 1)

add_library(mcmat_translator SHARED src/mcmat_translator.cpp src/mcmat_sgemm.cpp src/mcmat_translator.h)
target_compile_definitions(mcmat_translator PRIVATE MCMAT_BUILD_DLL
  "MCMAT_VERSION_STRING=\"mcmat_translator ${PROJECT_VERSION} (bergamot ${BERGAMOT_VERSION}, mozilla/translations ${TRANSLATIONS_SHA}, ${BUILD_ARCH})\"")
target_link_libraries(mcmat_translator PRIVATE bergamot-translator-source)
target_link_options(mcmat_translator PRIVATE /LTCG /OPT:REF /OPT:ICF /INCREMENTAL:NO /MAP)

# The CLI is a plain C-API client: no engine headers, no engine flags needed beyond /MT.
add_executable(mcmat_cli src/mcmat_cli.cpp)
target_link_libraries(mcmat_cli PRIVATE mcmat_translator)
target_link_options(mcmat_cli PRIVATE /LTCG /INCREMENTAL:NO)

set_target_properties(mcmat_translator mcmat_cli PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
  ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
