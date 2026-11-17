#pragma once

#include <cstdint>

// What Leo's screens draw on. The reader implements it over its display
// (src/leo/GfxCanvas); the preview tool implements it over a bitmap
// (test/leo_ui), so the same drawing code can be looked at on a computer.
namespace leoui {

enum class Font : uint8_t {
  Small,  // labels, indices, values
  Body,   // rows
  BodyBold,
  Title,  // the first move, screen titles
  TitleBold,
};

class Canvas {
 public:
  virtual ~Canvas() = default;
  virtual int width() const = 0;
  virtual int height() const = 0;
  // Distance from one line of text to the next.
  virtual int lineHeight(Font font) const = 0;
  virtual int textWidth(Font font, const char* text) const = 0;
  // (x, y) is the top-left of the line box.
  virtual void text(Font font, int x, int y, const char* text, bool black = true) = 0;
  virtual void fill(int x, int y, int width, int height, bool black = true) = 0;
  // A filled rectangle with rounded corners. A radius of half the height makes a pill.
  virtual void fillRound(int x, int y, int width, int height, int radius, bool black = true) = 0;
};

}  // namespace leoui
