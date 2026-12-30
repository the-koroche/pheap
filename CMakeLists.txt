cmake_minimum_required(VERSION 3.10)
project(pheap LANGUAGES CXX)

add_library(pheap INTERFACE)
target_include_directories(pheap INTERFACE \${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_features(pheap INTERFACE cxx_std_11)

option(PHEAP_BUILD_TESTS "Build pheap tests" ON)

if(PHEAP_BUILD_TESTS)
    enable_testing()
    add_executable(pheap_tests tests/test_pheap.cpp)
    target_link_libraries(pheap_tests PRIVATE pheap)
    add_test(NAME pheap_tests COMMAND pheap_tests)
endif()
