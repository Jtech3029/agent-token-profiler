cmake_minimum_required(VERSION 3.16)
project(token_profiler LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Default to an optimized build; the program reports timings.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# The tree, the two exact DPs and the greedy heuristic.
add_library(token_profiler_lib STATIC
    src/lib/tree.cpp
    src/lib/dp.cpp
    src/lib/greedy.cpp
)
target_include_directories(token_profiler_lib PUBLIC src)
target_compile_options(token_profiler_lib PRIVATE -Wall -Wextra)

# Command-line program.
add_executable(token_profiler src/main.cpp)
target_link_libraries(token_profiler PRIVATE token_profiler_lib)
target_compile_options(token_profiler PRIVATE -Wall -Wextra)
