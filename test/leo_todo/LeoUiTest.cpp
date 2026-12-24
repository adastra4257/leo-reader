// How text is cut into lines, on a canvas where every character is 10 wide.
#include <gtest/gtest.h>

#include "LeoUi.h"

namespace {

class PlainCanvas : public leoui::Canvas {
 public:
  int width() const override { return 480; }
  int height() const override { return 800; }
  int lineHeight(leoui::Font) const override { return 20; }
  int textWidth(leoui::Font, const char* text) const override {
    int count = 0;
    for (; *text; ++text) count += (static_cast<unsigned char>(*text) & 0xC0) != 0x80;
    return count * 10;
  }
  void text(leoui::Font, int, int, const char*, bool) override {}
  void fill(int, int, int, int, bool) override {}
  void fillRound(int, int, int, int, int, bool) override {}
};

using Lines = std::vector<std::string>;

Lines wrapped(const char* text, const int maxLines) {
  return leoui::wrap(PlainCanvas(), leoui::Font::Body, text, 100, maxLines);
}

}  // namespace

TEST(LeoUi, WordsWrapAndTheLastLineIsCutVisibly) {
  EXPECT_EQ(wrapped("one two three four", 9), (Lines{"one two", "three four"}));
  EXPECT_EQ(wrapped("one two three four five six", 2), (Lines{"one two", "three f..."}));
  EXPECT_TRUE(wrapped("", 3).empty());
}

TEST(LeoUi, AWordWiderThanTheLineIsCarriedOnToTheNext) {
  EXPECT_EQ(wrapped("see example.com/a/long/path now", 9), (Lines{"see", "example.co", "m/a/long/p", "ath now"}));
  EXPECT_EQ(wrapped("example.com/a/long/path", 2), (Lines{"example.co", "m/a/lon..."}));
  // Whole characters only.
  EXPECT_EQ(wrapped("ééééééééééééé", 9), (Lines{"éééééééééé", "ééé"}));
}

TEST(LeoUi, TextThatDoesNotFitEndsInDots) {
  EXPECT_EQ(leoui::fit(PlainCanvas(), leoui::Font::Body, "example.com/a", 100), "example...");
  EXPECT_EQ(leoui::fit(PlainCanvas(), leoui::Font::Body, "short", 100), "short");
}
