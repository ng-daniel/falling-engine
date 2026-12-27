cmake_minimum_required(VERSION 3.24)

project(FallingEngine VERSION 0.1.0 LANGUAGES C CXX)

# builds demos, tests, and tools when working in this repository
# skips these if using as a library and part of cmake in your own project
option(FALLING_BUILD_EXAMPLES "Build the example projects" ${PROJECT_IS_TOP_LEVEL})
option(FALLING_BUILD_TOOLS "Build the asset header generator" ${PROJECT_IS_TOP_LEVEL})
option(FALLING_BUILD_TESTS "Build the engine tests" ${PROJECT_IS_TOP_LEVEL})

include(cmake/dependencies.cmake)

add_subdirectory(engine)

if(FALLING_BUILD_EXAMPLES)
    add_subdirectory(examples/demo)
endif()

if(FALLING_BUILD_TOOLS)
    add_subdirectory(tools)
endif()

if(FALLING_BUILD_TESTS)
    enable_testing()
    add_subdirectory(engine/tests)
endif()