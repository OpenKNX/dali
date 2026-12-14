# Host tests for the DALI library (no hardware, no ESP-IDF).
#   cmake -S lib/dali/test/host -B build-test && cmake --build build-test && ctest --test-dir build-test
cmake_minimum_required(VERSION 3.16)
project(dali_host_test CXX)
enable_testing()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

# Library sources that run on a host (no RMT/PIO, no hardware outputs)
set(DALI_SRC ${CMAKE_CURRENT_SOURCE_DIR}/../../src)
add_library(dali_host STATIC
    ${DALI_SRC}/Dali/Slave.cpp
    ${DALI_SRC}/Dali/Master.cpp
    ${DALI_SRC}/Dali/DataLinkLayer/Loop.cpp
    ${DALI_SRC}/Dali/DeviceTypes/Dt6Led.cpp
    ${DALI_SRC}/Dali/DeviceTypes/Dt7Switching.cpp
    ${DALI_SRC}/Dali/MemoryBanks/Base.cpp
    ${DALI_SRC}/Dali/MemoryBanks/Bank0.cpp
    ${DALI_SRC}/Dali/MemoryBanks/Bank1.cpp
    ${DALI_SRC}/Dali/Storage/Base.cpp
)
target_include_directories(dali_host PUBLIC ${DALI_SRC})
target_compile_options(dali_host PRIVATE -Wall -Wextra -Wno-unused-parameter)

add_executable(dali_host_test
    support/HostPlatform.cpp
    test_queries.cpp
    test_addressing.cpp
    test_config.cpp
    test_device_types.cpp
    test_search.cpp
    test_memory_banks.cpp
    test_answers.cpp
)
target_include_directories(dali_host_test PRIVATE support)
target_link_libraries(dali_host_test PRIVATE dali_host GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(dali_host_test)
