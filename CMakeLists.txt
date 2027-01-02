cmake_minimum_required(VERSION 3.28)
project(TriggerServer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)


# ---------- Downloaded Libraries ----------

include(FetchContent)

# Abseil contains the B-tree set. Only the B-tree set and the parts it depends on are built.
set(ABSL_PROPAGATE_CXX_STD ON)
FetchContent_Declare(
    abseil-cpp
    GIT_REPOSITORY https://github.com/abseil/abseil-cpp.git
    GIT_TAG 20260817.0
    EXCLUDE_FROM_ALL
)

# GoogleTest runs the Tests.
FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.18.0
)

FetchContent_MakeAvailable(abseil-cpp googletest)


# ---------- Compiler Options ----------
# They apply to everything below this line, so the downloaded Libraries are NOT affected.

add_compile_options(-Wall -Wextra)

# Extra checks that stop the program at the first memory mistake. They make it slower, so they are OFF by default.
option(ENABLE_CHECKS "Build with memory checks" OFF)
if(ENABLE_CHECKS)
    add_compile_options(-g -D_GLIBCXX_ASSERTIONS -fsanitize=address,undefined -fno-sanitize-recover=all)
    add_link_options(-fsanitize=address,undefined)
endif()


# ---------- Our Libraries ----------

# The Engine, which stores the Instructions and triggers them.
add_library(trigger_engine src/trigger_engine.cpp)
target_include_directories(trigger_engine PUBLIC src)
target_link_libraries(trigger_engine PUBLIC absl::btree)

# The messages between the Server and the other programs.
add_library(messages
    src/bytes.cpp
    src/requests.cpp
    src/replies.cpp
    src/message_splitter.cpp
)
target_link_libraries(messages PUBLIC trigger_engine)

# The connection that carries bytes from one program to another.
add_library(connection
    src/linux_error.cpp
    src/connection.cpp
    src/watcher.cpp
)
target_link_libraries(connection PUBLIC messages)

# The Server, which serves many Users at the same time.
add_library(trigger_server src/trigger_server.cpp)
target_link_libraries(trigger_server PUBLIC connection)


# ---------- Programs ----------

# The program that runs the Server.
add_executable(server_program programs/server.cpp)
target_link_libraries(server_program PRIVATE trigger_server)

# The program that every User starts.
add_executable(user_program programs/user.cpp)
target_link_libraries(user_program PRIVATE connection)


# ---------- Tests ----------

enable_testing()
include(GoogleTest)

# Tests of the Engine.
add_executable(engine_tests
    tests/test_add_instruction.cpp
    tests/test_change_price.cpp
    tests/test_cancel_instruction.cpp
    tests/test_random_operations.cpp
)
target_link_libraries(engine_tests PRIVATE trigger_engine GTest::gtest_main)
gtest_discover_tests(engine_tests)

# Tests of the messages.
add_executable(message_tests
    tests/test_bytes.cpp
    tests/test_requests.cpp
    tests/test_replies.cpp
    tests/test_message_splitter.cpp
)
target_link_libraries(message_tests PRIVATE messages GTest::gtest_main)
gtest_discover_tests(message_tests)

# Tests of the connection. A test that waits forever is stopped after 10 seconds.
add_executable(connection_tests
    tests/test_connection.cpp
)
target_link_libraries(connection_tests PRIVATE connection GTest::gtest_main)
gtest_discover_tests(connection_tests PROPERTIES TIMEOUT 10)

# Tests of the Server with many Users.
add_executable(server_tests
    tests/test_watcher.cpp
    tests/test_trigger_server.cpp
)
target_link_libraries(server_tests PRIVATE trigger_server GTest::gtest_main)
gtest_discover_tests(server_tests PROPERTIES TIMEOUT 10)


# ---------- Benchmarks ----------

# Measures the speed of the Engine.
add_executable(benchmark_change_price benchmarks/benchmark_change_price.cpp)
target_include_directories(benchmark_change_price PRIVATE tests)
target_link_libraries(benchmark_change_price PRIVATE trigger_engine)

# Runs many price changes, while 'perf' watches it to find the slow parts of the Engine.
add_executable(profile_change_price benchmarks/profile_change_price.cpp)
target_link_libraries(profile_change_price PRIVATE trigger_engine)
