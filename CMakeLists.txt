cmake_minimum_required(VERSION 3.28)
project(TriggerServer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(ABSL_PROPAGATE_CXX_STD ON)


# Downloads Abseil, the C++ library that contains the B-tree set (A Fixed Version is used).
# Only the B-tree set and the parts it depends on are built.
include(FetchContent)
FetchContent_Declare(
    abseil-cpp
    GIT_REPOSITORY https://github.com/abseil/abseil-cpp.git
    GIT_TAG 20260817.0
    EXCLUDE_FROM_ALL
)
FetchContent_MakeAvailable(abseil-cpp)


# The Engine is made a library, so the Server and the Tests can both use it.
add_library(trigger_engine src/trigger_engine.cpp)
target_include_directories(trigger_engine PUBLIC src)
target_compile_options(trigger_engine PRIVATE -Wall -Wextra)
target_link_libraries(trigger_engine PUBLIC absl::btree)

# Extra checks that stop the program at the first memory mistake. They make it slower, so they are OFF by default.
option(ENABLE_CHECKS "Build with memory checks" OFF)
if(ENABLE_CHECKS)
    target_compile_options(trigger_engine PUBLIC -g -D_GLIBCXX_ASSERTIONS -fsanitize=address,undefined -fno-sanitize-recover=all)
    target_link_options(trigger_engine PUBLIC -fsanitize=address,undefined)
endif()


# Download GoogleTest Library (Fixed Version).
FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.18.0
)
FetchContent_MakeAvailable(googletest)


enable_testing()
include(GoogleTest)

# Create the 'engine_tests' executable, and link it to 'trigger_engine' and 'GoogleTest' libraries.
add_executable(engine_tests
    tests/test_add_instruction.cpp
    tests/test_change_price.cpp
    tests/test_cancel_instruction.cpp
    tests/test_random_operations.cpp
)
target_compile_options(engine_tests PRIVATE -Wall -Wextra)
target_link_libraries(engine_tests PRIVATE trigger_engine GTest::gtest_main)

# Discover the TESTs and register them with CTest.
gtest_discover_tests(engine_tests)


# Create the 'benchmark_change_price' executable, which measures the speed of the Engine.
add_executable(benchmark_change_price benchmarks/benchmark_change_price.cpp)
target_include_directories(benchmark_change_price PRIVATE tests)
target_compile_options(benchmark_change_price PRIVATE -Wall -Wextra)
target_link_libraries(benchmark_change_price PRIVATE trigger_engine)


# Create the 'profile_change_price' executable, which 'perf' watches to find the slow parts of the Engine.
add_executable(profile_change_price benchmarks/profile_change_price.cpp)
target_compile_options(profile_change_price PRIVATE -Wall -Wextra)
target_link_libraries(profile_change_price PRIVATE trigger_engine)
