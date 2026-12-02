cmake_minimum_required(VERSION 3.24)
project(auction-server LANGUAGES CXX)

# Every executable (server, client, bot, and later the tests) lands in build/bin.
# Set before add_subdirectory: targets copy this value when they are created.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# The shared library, then the three programs that link it.
add_subdirectory(common)
add_subdirectory(server)
add_subdirectory(client)
add_subdirectory(bot)
