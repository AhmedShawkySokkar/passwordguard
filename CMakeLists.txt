cmake_minimum_required(VERSION 3.14)
project(PasswordGuard VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
    message(FATAL_ERROR "In-source builds are not allowed. Please run cmake from a separate build directory.")
endif()

option(ENABLE_TESTS "Build GoogleTest unit tests" ON)
option(BUILD_DOC "Build Doxygen HTML documentation" ON)

execute_process(
    COMMAND git rev-parse HEAD
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    OUTPUT_VARIABLE PG_GIT_SHA1
    ERROR_QUIET
    OUTPUT_STRIP_TRAILING_WHITESPACE
)
if(NOT PG_GIT_SHA1)
    set(PG_GIT_SHA1 "unknown-git-sha")
endif()

configure_file(src/BuildConfig.hpp.in ${CMAKE_BINARY_DIR}/generated/BuildConfig.hpp @ONLY)

include(FetchContent)
FetchContent_Declare(
    nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
)
FetchContent_MakeAvailable(nlohmann_json)

add_library(pg_core STATIC
    src/Policies.cpp
    src/ReportAdapter.cpp
)
target_include_directories(pg_core PUBLIC
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_BINARY_DIR}/generated
)
target_link_libraries(pg_core PUBLIC nlohmann_json::nlohmann_json)
target_compile_options(pg_core PUBLIC -Wall -Wextra -Wpedantic)

add_executable(passwordguard src/main.cpp)
target_link_libraries(passwordguard PRIVATE pg_core)

if(ENABLE_TESTS)
    enable_testing()
    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/releases/download/v1.15.2/googletest-1.15.2.tar.gz
    )
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)

    add_executable(unit_tests tests/test_main.cpp)
    target_link_libraries(unit_tests PRIVATE pg_core GTest::gtest_main)
    include(GoogleTest)
    gtest_discover_tests(unit_tests)
endif()

if(BUILD_DOC)
    find_package(Doxygen)
    if(DOXYGEN_FOUND)
        configure_file(docs/Doxyfile.in ${CMAKE_BINARY_DIR}/Doxyfile @ONLY)
        add_custom_target(doc_doxygen ALL
            COMMAND ${DOXYGEN_EXECUTABLE} ${CMAKE_BINARY_DIR}/Doxyfile
            WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
            COMMENT "Generating HTML API documentation with Doxygen"
        )
    endif()
endif()
