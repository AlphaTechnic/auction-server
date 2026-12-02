#include <gtest/gtest.h>

// Proves the test setup works: GoogleTest builds and links, and ctest finds the test.
TEST(SanityTest, OnePlusOneIsTwo)
{
    EXPECT_EQ(1 + 1, 2);
}
