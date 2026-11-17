#pragma once
// A leoui::Canvas over a 1-bit bitmap, drawing with the reader's own built-in
// font data, for looking at Leo's screens on a computer. Text placement follows
// GfxRenderer::drawText (ascender-based baseline, kerning, ligatures); it is
// close to the device, not guaranteed identical to the pixel.
#include <EpdFont.h>
#include <Utf8.h>

#include <cstdio>
#include <string>
#include <vector>

#include "LeoCanvas.h"

class BitmapCanvas final : public leoui::Canvas {
 public:
  BitmapCanvas(int width, int height, const EpdFontData* fonts[5])
      : w(width), h(height), pixels(static_cast<size_t>(width) * height, 0) {
    for (int i = 0; i < 5; ++i) data[i] = fonts[i];
  }

  int width() const override { return w; }
  int height() const override { return h; }
  int lineHeight(leoui::Font font) const override { return of(font)->advanceY; }

  int textWidth(leoui::Font font, const char* text) const override { return walk(font, 0, 0, text, false, true); }

  void text(leoui::Font font, int x, int y, const char* text, bool black) override {
    const_cast<BitmapCanvas*>(this)->ink = black;
    walk(font, x, y, text, true, black);
  }

  void fill(int x, int y, int width, int height, bool black) override {
    for (int yy = y; yy < y + height; ++yy) {
      for (int xx = x; xx < x + width; ++xx) set(xx, yy, black);
    }
  }

  void fillRound(int x, int y, int width, int height, int radius, bool black) override {
    const int limit = (width < height ? width : height) / 2;
    const int r = radius < limit ? radius : limit;
    for (int yy = 0; yy < height; ++yy) {
      for (int xx = 0; xx < width; ++xx) {
        // Inside unless in a corner square and outside that corner's circle.
        const int cx = xx < r ? r - 1 - xx : (xx >= width - r ? xx - (width - r) : -1);
        const int cy = yy < r ? r - 1 - yy : (yy >= height - r ? yy - (height - r) : -1);
        if (cx >= 0 && cy >= 0 && (2 * cx + 1) * (2 * cx + 1) + (2 * cy + 1) * (2 * cy + 1) > 4 * r * r) continue;
        set(x + xx, y + yy, black);
      }
    }
  }

  // Dark mode on the reader inverts the finished frame; so does this.
  void invert() {
    for (uint8_t& pixel : pixels) pixel = pixel ? 0 : 1;
  }

  // Portable bitmap, 1 = black.
  bool writePbm(const char* path) const {
    FILE* file = fopen(path, "wb");
    if (!file) return false;
    fprintf(file, "P4\n%d %d\n", w, h);
    const int rowBytes = (w + 7) / 8;
    std::vector<uint8_t> row(static_cast<size_t>(rowBytes));
    for (int y = 0; y < h; ++y) {
      std::fill(row.begin(), row.end(), 0);
      for (int x = 0; x < w; ++x) {
        if (pixels[static_cast<size_t>(y) * w + x]) row[x >> 3] |= static_cast<uint8_t>(0x80 >> (x & 7));
      }
      fwrite(row.data(), 1, row.size(), file);
    }
    fclose(file);
    return true;
  }

 private:
  const EpdFontData* of(leoui::Font font) const { return data[static_cast<int>(font)]; }

  void set(int x, int y, bool black) {
    if (x < 0 || y < 0 || x >= w || y >= h) return;
    pixels[static_cast<size_t>(y) * w + x] = black ? 1 : 0;
  }

  int walk(leoui::Font font, int x, int y, const char* text, bool draw, bool black) const {
    const EpdFontData* fontData = of(font);
    const EpdFont epd(fontData);
    const int baseline = y + fontData->ascender;
    int cursor = x;
    int32_t pendingAdvance = 0;
    uint32_t previous = 0;
    uint32_t cp;
    while ((cp = utf8NextCodepoint(reinterpret_cast<const uint8_t**>(&text)))) {
      cp = epd.applyLigatures(cp, text);
      const EpdGlyph* glyph = epd.getGlyph(cp);
      if (!glyph) continue;
      if (previous != 0) cursor += fp4::toPixel(pendingAdvance + epd.getKerning(previous, cp));
      if (draw) {
        const uint8_t* bits = fontData->bitmap + glyph->dataOffset;
        for (int row = 0; row < glyph->height; ++row) {
          for (int col = 0; col < glyph->width; ++col) {
            const int pos = row * glyph->width + col;
            if ((bits[pos >> 3] >> (7 - (pos & 7))) & 1) {
              const_cast<BitmapCanvas*>(this)->set(cursor + glyph->left + col, baseline - glyph->top + row, black);
            }
          }
        }
      }
      pendingAdvance = glyph->advanceX;
      previous = cp;
    }
    return cursor + fp4::toPixel(pendingAdvance) - x;
  }

  int w;
  int h;
  bool ink = true;
  const EpdFontData* data[5];
  std::vector<uint8_t> pixels;
};
