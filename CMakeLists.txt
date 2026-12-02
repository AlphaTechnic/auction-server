cmake_minimum_required(VERSION 3.24)
project(auction-server LANGUAGES CXX)

# -std=c++20 for every target, failing at configure time if the compiler lacks it.
# EXTENSIONS OFF: c++20 rather than gnu++20, so no compiler-specific extensions.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# A bundle of warning flags with no code of its own. A target that links it
# PRIVATE gets these flags. Only our targets link it, so third-party code
# (GoogleTest) is not compiled with them.
add_library(project_warnings INTERFACE)
target_compile_options(project_warnings INTERFACE -Wall -Wextra -Wpedantic)

# Sanitizers add run-time checks: ASan for memory errors (overflow, use-after-free),
# TSan for data races. Unlike warnings they must cover every target, third-party
# code included, so they are set globally before add_subdirectory.
# Build them in their own Debug build directory (see README).
option(ENABLE_ASAN "Build with AddressSanitizer" OFF)
option(ENABLE_TSAN "Build with ThreadSanitizer" OFF)

if(ENABLE_ASAN AND ENABLE_TSAN)
  message(FATAL_ERROR "ENABLE_ASAN and ENABLE_TSAN cannot be used together")
endif()

if(ENABLE_ASAN)
  add_compile_options(-fsanitize=address -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address)
elseif(ENABLE_TSAN)
  add_compile_options(-fsanitize=thread)
  add_link_options(-fsanitize=thread)
endif()

# Every executable (server, client, bot, and the tests) lands in build/bin.
# Set before add_subdirectory: targets copy this value when they are created.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# The shared library, then the three programs that link it.
add_subdirectory(common)
add_subdirectory(server)
add_subdirectory(client)
add_subdirectory(bot)

# enable_testing() belongs in this top-level file: ctest reads the test list
# from the root of the build directory.
enable_testing()
add_subdirectory(tests)
