#include <gtest/gtest.h>

#include <cstring>
#include <string>

#include "FirmwareBoardTag.h"

TEST(FirmwareBoardTag, MatchesExactA4TagAcrossEveryByteBoundary) {
  const std::string image = std::string("prefix") + board_tag::TAG + "suffix";
  for (size_t split = 0; split <= image.size(); ++split) {
    board_tag::Scanner scanner;
    scanner.feed(reinterpret_cast<const uint8_t*>(image.data()), split);
    scanner.feed(reinterpret_cast<const uint8_t*>(image.data() + split), image.size() - split);
    EXPECT_TRUE(scanner.matched());
    EXPECT_FALSE(scanner.mismatch());
  }
}

TEST(FirmwareBoardTag, RejectsDifferentBoard) {
  const std::string image = "CROSSPOINT-BOARD-V1:x4pro;";
  board_tag::Scanner scanner;
  scanner.feed(reinterpret_cast<const uint8_t*>(image.data()), image.size());
  EXPECT_FALSE(scanner.matched());
  EXPECT_TRUE(scanner.mismatch());
  EXPECT_STREQ(scanner.foundName(), "x4pro");
}

TEST(FirmwareBoardTag, MissingTagDoesNotMatch) {
  const char image[] = "firmware without an identity";
  board_tag::Scanner scanner;
  scanner.feed(reinterpret_cast<const uint8_t*>(image), sizeof(image));
  EXPECT_FALSE(scanner.matched());
  EXPECT_FALSE(scanner.mismatch());
}

TEST(FirmwareBoardTag, RejectsDifferentBoardAfterMatchingTag) {
  const std::string image = std::string(board_tag::TAG) + "CROSSPOINT-BOARD-V1:x4;";
  board_tag::Scanner scanner;
  scanner.feed(reinterpret_cast<const uint8_t*>(image.data()), image.size());
  EXPECT_TRUE(scanner.matched());
  EXPECT_TRUE(scanner.mismatch());
}
