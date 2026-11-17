#pragma once

#include <GfxRenderer.h>
#include <LeoCanvas.h>

#include "LeoFonts.h"

// Leo's drawing surface on the reader: leoui::Canvas over GfxRenderer.
class GfxCanvas final : public leoui::Canvas {
 public:
  explicit GfxCanvas(GfxRenderer& renderer) : renderer(renderer) {}

  int width() const override { return renderer.getScreenWidth(); }
  int height() const override { return renderer.getScreenHeight(); }
  int lineHeight(const leoui::Font font) const override { return renderer.getLineHeight(id(font)); }
  int textWidth(const leoui::Font font, const char* text) const override {
    return renderer.getTextWidth(id(font), text, style(font));
  }
  void text(const leoui::Font font, const int x, const int y, const char* text, const bool black) override {
    renderer.drawText(id(font), x, y, text, black, style(font));
  }
  void fill(const int x, const int y, const int width, const int height, const bool black) override {
    if (width > 0 && height > 0) renderer.fillRect(x, y, width, height, black);
  }
  void fillRound(const int x, const int y, const int width, const int height, const int radius,
                 const bool black) override {
    if (width <= 0 || height <= 0) return;
    const int limit = (width < height ? width : height) / 2;
    renderer.fillRoundedRect(x, y, width, height, radius < limit ? radius : limit, black ? Color::Black : Color::White);
  }

 private:
  static int id(const leoui::Font font) {
    switch (font) {
      case leoui::Font::Small:
        return LEO_MONO_8_FONT_ID;
      case leoui::Font::Body:
      case leoui::Font::BodyBold:
        return LEO_SANS_10_FONT_ID;
      case leoui::Font::Title:
      case leoui::Font::TitleBold:
        return LEO_SANS_12_FONT_ID;
    }
    return LEO_SANS_10_FONT_ID;
  }
  static EpdFontFamily::Style style(const leoui::Font font) {
    return font == leoui::Font::BodyBold || font == leoui::Font::TitleBold ? EpdFontFamily::BOLD
                                                                           : EpdFontFamily::REGULAR;
  }

  GfxRenderer& renderer;
};
