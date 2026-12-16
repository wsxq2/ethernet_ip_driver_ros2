#include <gtest/gtest.h>
#include "io_timer.hpp"

TEST(Timer, KeepsPhaseAcrossLatePolls)
{
  uint32_t remainder = 0;
  for (int i = 0; i < 4; ++i) {
    EXPECT_FALSE(eipScanner::sendDue(remainder, 2100, 10000));
  }
  EXPECT_TRUE(eipScanner::sendDue(remainder, 2100, 10000));
  EXPECT_EQ(remainder, 500u);
  EXPECT_TRUE(eipScanner::sendDue(remainder, 9500, 10000));
  EXPECT_EQ(remainder, 0u);
  EXPECT_TRUE(eipScanner::sendDue(remainder, 30001, 10000));
  EXPECT_EQ(remainder, 1u);
  EXPECT_FALSE(eipScanner::sendDue(remainder, 1, 0));
  EXPECT_EQ(remainder, 0u);
}
