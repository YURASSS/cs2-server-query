cmake_minimum_required(VERSION 3.16)

project(cs2-server-query
        VERSION 0.1.0
        DESCRIPTION "A2S server query library and CLI for Source / CS2 game servers"
        LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# --- Library ---------------------------------------------------------------
add_library(csq STATIC
    src/a2s.cpp
    src/udp_socket.cpp)

target_include_directories(csq PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)

if(MSVC)
    target_compile_options(csq PRIVATE /W4)
else()
    target_compile_options(csq PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(WIN32)
    target_link_libraries(csq PUBLIC ws2_32)
endif()

# --- CLI example -----------------------------------------------------------
add_executable(csq-query examples/query.cpp)
target_link_libraries(csq-query PRIVATE csq)

# --- Tests -----------------------------------------------------------------
enable_testing()
add_executable(csq-tests tests/test_byte_reader.cpp)
target_link_libraries(csq-tests PRIVATE csq)
add_test(NAME byte_reader COMMAND csq-tests)
