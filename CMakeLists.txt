cmake_minimum_required(VERSION 3.21)
project(IKP25 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
    add_compile_options(/W4 /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_library(structures STATIC
    structures/BufferPool.h
    structures/BufferPool.cpp)
target_include_directories(structures PUBLIC structures)

add_library(reliable_udp STATIC
    protocol/Config.h
    protocol/Config.cpp)
target_include_directories(reliable_udp PUBLIC protocol)
target_link_libraries(reliable_udp PUBLIC structures)

enable_testing()
add_executable(pool_tests tests/BufferPoolTests.cpp)
target_link_libraries(pool_tests PRIVATE structures)
add_test(NAME buffer_pool COMMAND pool_tests)

add_executable(config_tests tests/ConfigTests.cpp)
target_link_libraries(config_tests PRIVATE reliable_udp)
add_test(NAME protocol_config COMMAND config_tests)
