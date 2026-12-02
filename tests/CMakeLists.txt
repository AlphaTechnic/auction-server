include(FetchContent)

# Downloaded once at configure time into build/_deps and built as part of this
# project, so it gets our C++ standard and sanitizer flags but not our warnings.
# The hash makes configure fail if the archive is corrupted or replaced.
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.18.0.tar.gz
  URL_HASH SHA256=6e3191c1455468b3fc35a417fb565c1c5071aee1b7e7f85e30cf48a98d37d8b5
)
FetchContent_MakeAvailable(googletest)

# One executable for every test file. GTest::gtest_main supplies main(), which
# runs all TESTs, and brings in gtest itself through its PUBLIC link.
add_executable(UnitTests
  SanityTest.cpp
)
target_link_libraries(UnitTests PRIVATE project_warnings GTest::gtest_main)

# After each build, list the TESTs in UnitTests and register each one with
# CTest separately, so ctest reports and filters them by name.
include(GoogleTest)
gtest_discover_tests(UnitTests)
