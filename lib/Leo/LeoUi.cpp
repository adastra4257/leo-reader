#include "LeoUi.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "LeoArt.h"

namespace leoui {

namespace {

constexpr int MARGIN = 20;
constexpr int MASTHEAD_HEIGHT = 50;
constexpr int TAB_HEIGHT = 44;
constexpr int TAB_PILL_HEIGHT = 30;
constexpr int RULE = 1;
constexpr int ROW_PAD = 10;
constexpr int CHECKBOX = 18;
constexpr int CHECKBOX_RADIUS = 5;
constexpr int TEXT_INDENT = 32;  // text starts here, right of the checkbox
constexpr int SELECT_BAR = 6;
constexpr int SECTION_HEIGHT = 34;
constexpr int DASH_WIDTH = 16;
constexpr int DASH_HEIGHT = 3;
constexpr int VALUE_GAP = 12;
constexpr int CARD_PAD = 16;
constexpr int CARD_RADIUS = 14;
constexpr int CARD_MAX_LINES = 4;
constexpr int SEGMENT_HEIGHT = 32;
constexpr int SEGMENT_GAP = 8;
constexpr int SEGMENT_PAD = 14;

const char* const TAB_NAMES[] = {"Today", "To-do", "Routine", "Gym", "Apps"};  // as the app names them
const char* const DAY_INITIALS[] = {"Su", "Mo", "Tu", "We", "Th", "Fr", "Sa"};
constexpr int STATUS_STRIP = 56;
constexpr int STATUS_PILL_HEIGHT = 30;
constexpr int HABIT_MARK = 14;
constexpr int HABIT_PITCH = 23;
constexpr int WEEK_MARK = 24;

void circle(Canvas& canvas, const int cx, const int cy, const int diameter, const bool black) {
  canvas.fillRound(cx - diameter / 2, cy - diameter / 2, diameter, diameter, diameter / 2, black);
}

// One day of a week tracker, centred on (cx, cy).
void dayMark(Canvas& canvas, const int cx, const int cy, const int d, const leo::DayMark mark) {
  const int stroke = d >= 20 ? 3 : 2;
  switch (mark) {
    case leo::DayMark::Met:
      circle(canvas, cx, cy, d, true);
      break;
    case leo::DayMark::TodayMet:
      // Met, and it is today: a solid dot inside a ring.
      circle(canvas, cx, cy, d, true);
      circle(canvas, cx, cy, d - 2 * stroke, false);
      circle(canvas, cx, cy, d - 4 * stroke, true);
      break;
    case leo::DayMark::Today:
      circle(canvas, cx, cy, d, true);
      circle(canvas, cx, cy, d - 2 * stroke, false);
      break;
    case leo::DayMark::Open:
      circle(canvas, cx, cy, d, true);
      circle(canvas, cx, cy, d - 2, false);
      break;
    case leo::DayMark::Future:
      circle(canvas, cx, cy, std::max(4, d / 4), true);
      break;
    case leo::DayMark::Off:
      canvas.fillRound(cx - d / 4, cy - 1, d / 2, 2, 1, true);
      break;
  }
}

// A 1-bit drawing, one fill per run of ink.
void drawArt(Canvas& canvas, const Art& art, const int x, const int y) {
  const int stride = (art.width + 7) / 8;
  for (int row = 0; row < art.height; ++row) {
    const uint8_t* bits = art.bits + row * stride;
    for (int col = 0; col < art.width;) {
      if (!(bits[col / 8] & (0x80 >> (col % 8)))) {
        ++col;
        continue;
      }
      const int start = col;
      while (col < art.width && (bits[col / 8] & (0x80 >> (col % 8)))) ++col;
      canvas.fill(x + start, y + row, col - start, 1, true);
    }
  }
}

bool isContinuation(const char c) { return (static_cast<unsigned char>(c) & 0xC0) == 0x80; }

// The short dash that opens every label, then the label.
void dashLabel(Canvas& canvas, const int x, const int y, const char* label, const bool black = true) {
  const int lineHeight = canvas.lineHeight(Font::Small);
  canvas.fillRound(x, y + lineHeight / 2 - 1, DASH_WIDTH, DASH_HEIGHT, DASH_HEIGHT / 2 + 1, black);
  canvas.text(Font::Small, x + DASH_WIDTH + 8, y, label, black);
}

void checkbox(Canvas& canvas, const int x, const int y, const bool done) {
  canvas.fillRound(x, y, CHECKBOX, CHECKBOX, CHECKBOX_RADIUS, true);
  if (!done) canvas.fillRound(x + 2, y + 2, CHECKBOX - 4, CHECKBOX - 4, CHECKBOX_RADIUS - 2, false);
}

// The name at the left, the day at the right, a rule under both.
constexpr int MARK_GAP = 10;
constexpr int MARK_Y = 14;
constexpr int BATTERY_WIDTH = 26;
constexpr int BATTERY_HEIGHT = 14;

// A rounded battery outline with a tip, filled to the level. No number.
void drawBattery(Canvas& canvas, const int x, const int y, const int level) {
  canvas.fillRound(x, y, BATTERY_WIDTH, BATTERY_HEIGHT, 4, true);
  canvas.fillRound(x + 2, y + 2, BATTERY_WIDTH - 4, BATTERY_HEIGHT - 4, 2, false);
  canvas.fillRound(x + BATTERY_WIDTH + 1, y + 3, 3, BATTERY_HEIGHT - 6, 1, true);
  const int inner = BATTERY_WIDTH - 8;
  const int filled = std::max(level > 0 ? 2 : 0, inner * std::min(100, std::max(0, level)) / 100);
  if (filled > 0) canvas.fillRound(x + 4, y + 4, filled, BATTERY_HEIGHT - 8, 1, true);
}

// The day, then the battery, sit at the right.
void drawMasthead(Canvas& canvas, const char* status, const int battery) {
  const int width = canvas.width();
  const int titleY = (MASTHEAD_HEIGHT - canvas.lineHeight(Font::TitleBold)) / 2 + 2;
  canvas.text(Font::TitleBold, MARGIN, titleY, "Leo");
  // Leo's mark, the cat from its icon, beside the name.
  drawArt(canvas, MARK, MARGIN + canvas.textWidth(Font::TitleBold, "Leo") + MARK_GAP, MARK_Y);
  const int statusY = (MASTHEAD_HEIGHT - canvas.lineHeight(Font::Small)) / 2 + 3;
  int right = width - MARGIN;
  if (battery >= 0) {
    // Centred on the date's capitals and figures, which sit 5 to 17 pixels
    // below the top of its line in the small face.
    drawBattery(canvas, right - BATTERY_WIDTH - 4, statusY + 11 - BATTERY_HEIGHT / 2, battery);
    right -= BATTERY_WIDTH + 4 + 14;
  }
  canvas.text(Font::Small, right - canvas.textWidth(Font::Small, status), statusY, status);
  canvas.fill(MARGIN, MASTHEAD_HEIGHT - RULE, width - 2 * MARGIN, RULE, true);
}

int cardHeight(const Canvas& canvas, const Row& row, const int width) {
  const int lines =
      static_cast<int>(wrap(canvas, Font::TitleBold, row.text, width - 2 * CARD_PAD, CARD_MAX_LINES).size());
  const int small = canvas.lineHeight(Font::Small);
  const bool hasValue = row.value && row.value[0] != '\0';
  return CARD_PAD + small + 8 + lines * canvas.lineHeight(Font::TitleBold) + (hasValue ? 6 + small : 0) + CARD_PAD;
}

// Width left for a row's text, beside its checkbox and value.
int rowTextWidth(const Canvas& canvas, const Row& row, const int width) {
  int available = width - (row.kind == RowKind::Task ? TEXT_INDENT : 0);
  if (row.value && row.value[0] != '\0') available -= canvas.textWidth(Font::Small, row.value) + VALUE_GAP;
  return available;
}

// The selected row shows its whole text, on up to two lines; other rows are
// cut to one.
int rowTextLines(const Canvas& canvas, const Row& row, const int width, const bool selected) {
  if (!selected) return 1;
  return std::max(1,
                  static_cast<int>(wrap(canvas, Font::BodyBold, row.text, rowTextWidth(canvas, row, width), 2).size()));
}

int rowHeight(const Canvas& canvas, const Row& row, const int width, const bool selected) {
  int height = row.section ? SECTION_HEIGHT : 0;
  if (row.kind == RowKind::Habit) return height + ROW_PAD + canvas.lineHeight(Font::Body) + ROW_PAD;
  if (row.kind == RowKind::Card) return height + cardHeight(canvas, row, width) + 10;
  if (row.kind == RowKind::Segments) return height + SEGMENT_HEIGHT + 2 * ROW_PAD;
  height += ROW_PAD + rowTextLines(canvas, row, width, selected) * canvas.lineHeight(Font::Body) + ROW_PAD;
  if (row.detail) height += canvas.lineHeight(Font::Small);
  return height;
}

void selectionBar(Canvas& canvas, const int x, const int y, const int height) {
  canvas.fillRound(x + 4, y + 6, SELECT_BAR, height - 12, SELECT_BAR / 2, true);
}

void drawCard(Canvas& canvas, const Row& row, const int x, const int y, const int width, const bool selected) {
  const int height = cardHeight(canvas, row, width);
  canvas.fillRound(x, y, width, height, CARD_RADIUS, true);
  if (selected) {
    // A white line set into the black block marks it as the selection.
    canvas.fillRound(x + 5, y + 5, width - 10, height - 10, CARD_RADIUS - 4, false);
    canvas.fillRound(x + 7, y + 7, width - 14, height - 14, CARD_RADIUS - 5, true);
  }
  int cursor = y + CARD_PAD;
  dashLabel(canvas, x + CARD_PAD, cursor, row.done ? "Done" : "First move", false);
  cursor += canvas.lineHeight(Font::Small) + 8;
  for (const std::string& line : wrap(canvas, Font::TitleBold, row.text, width - 2 * CARD_PAD, CARD_MAX_LINES)) {
    canvas.text(Font::TitleBold, x + CARD_PAD, cursor, line.c_str(), false);
    cursor += canvas.lineHeight(Font::TitleBold);
  }
  if (row.value && row.value[0] != '\0') canvas.text(Font::Small, x + CARD_PAD, cursor + 6, row.value, false);
}

void drawSegments(Canvas& canvas, const Row& row, const Area& area, const int y, const bool selected) {
  if (selected) selectionBar(canvas, area.x, y, SEGMENT_HEIGHT + 2 * ROW_PAD);
  int x = area.x + MARGIN;
  const int limit = area.right() - MARGIN;
  for (int i = 0; i < row.segmentCount; ++i) {
    const char* label = row.segments[i];
    const int width = canvas.textWidth(Font::Small, label) + 2 * SEGMENT_PAD;
    if (x + width > limit) break;
    const bool active = i == row.activeSegment;
    canvas.fillRound(x, y + ROW_PAD, width, SEGMENT_HEIGHT, SEGMENT_HEIGHT / 2, true);
    if (!active) {
      canvas.fillRound(x + 2, y + ROW_PAD + 2, width - 4, SEGMENT_HEIGHT - 4, SEGMENT_HEIGHT / 2 - 2, false);
    }
    canvas.text(Font::Small, x + SEGMENT_PAD, y + ROW_PAD + (SEGMENT_HEIGHT - canvas.lineHeight(Font::Small)) / 2,
                label, !active);
    x += width + SEGMENT_GAP;
  }
}

void drawHabit(Canvas& canvas, const Row& row, const Area& area, const int y, const bool selected) {
  const int textHeight = canvas.lineHeight(Font::Body);
  const int height = ROW_PAD + textHeight + ROW_PAD;
  if (selected) selectionBar(canvas, area.x, y, height);
  const int marksWidth = 7 * HABIT_PITCH;
  const int marksX = area.right() - MARGIN - marksWidth;
  const Font font = selected ? Font::BodyBold : Font::Body;
  canvas.text(font, area.x + MARGIN, y + ROW_PAD,
              fit(canvas, font, row.text, marksX - VALUE_GAP - (area.x + MARGIN)).c_str());
  if (row.week) {
    for (int i = 0; i < 7; ++i) {
      dayMark(canvas, marksX + i * HABIT_PITCH + HABIT_PITCH / 2, y + ROW_PAD + textHeight / 2 + 1, HABIT_MARK,
              row.week[i]);
    }
  }
  for (int x = area.x + MARGIN; x < area.right() - MARGIN; x += 3) canvas.fill(x, y + height - RULE, 1, RULE, true);
}

void drawRow(Canvas& canvas, const Row& row, const Area& area, const int y, const bool selected) {
  const int textHeight = canvas.lineHeight(Font::Body);
  const int inner = area.w - 2 * MARGIN;
  const int lines = rowTextLines(canvas, row, inner, selected);
  const int height = ROW_PAD + lines * textHeight + ROW_PAD + (row.detail ? canvas.lineHeight(Font::Small) : 0);
  if (selected) selectionBar(canvas, area.x, y, height);

  const int left = area.x + MARGIN;
  int textX = left;
  if (row.kind == RowKind::Task) {
    checkbox(canvas, left, y + ROW_PAD + (textHeight - CHECKBOX) / 2, row.done);
    textX = left + TEXT_INDENT;
  }

  int valueWidth = 0;
  if (row.value && row.value[0] != '\0') {
    valueWidth = canvas.textWidth(Font::Small, row.value);
    canvas.text(Font::Small, area.right() - MARGIN - valueWidth,
                y + ROW_PAD + (textHeight - canvas.lineHeight(Font::Small)) / 2 + 1, row.value);
    valueWidth += VALUE_GAP;
  }

  const Font font = selected ? Font::BodyBold : Font::Body;
  const int textWidth = area.right() - MARGIN - valueWidth - textX;
  int lineY = y + ROW_PAD;
  for (const std::string& text : wrap(canvas, font, row.text, textWidth, lines)) {
    canvas.text(font, textX, lineY, text.c_str());
    if (row.done) {
      // Struck through: finished, still readable.
      canvas.fill(textX, lineY + textHeight / 2 + 1, canvas.textWidth(font, text.c_str()), RULE, true);
    }
    lineY += textHeight;
  }
  if (row.detail) {
    canvas.text(Font::Small, textX, y + ROW_PAD + lines * textHeight,
                fit(canvas, Font::Small, row.detail, area.right() - MARGIN - textX).c_str());
  }
  // A light dotted rule between rows: softer than a solid line.
  for (int x = area.x + MARGIN; x < area.right() - MARGIN; x += 3) canvas.fill(x, y + height - RULE, 1, RULE, true);
}

}  // namespace

namespace {

// How much of `word` fits, in whole characters; at least one of them.
size_t fittingBytes(const Canvas& canvas, const Font font, const std::string& word, const int maxWidth) {
  if (canvas.textWidth(font, word.c_str()) <= maxWidth) return word.size();
  size_t fits = 1;
  while (fits < word.size() && isContinuation(word[fits])) ++fits;
  size_t tooMany = word.size();
  while (true) {
    size_t middle = fits + (tooMany - fits) / 2;
    while (middle > fits && isContinuation(word[middle])) --middle;
    if (middle == fits) {
      // Only whole characters after this one are left to try.
      middle = fits + 1;
      while (middle < tooMany && isContinuation(word[middle])) ++middle;
      if (middle >= tooMany) return fits;
    }
    if (canvas.textWidth(font, word.substr(0, middle).c_str()) <= maxWidth) {
      fits = middle;
    } else {
      tooMany = middle;
    }
  }
}

}  // namespace

std::string fit(const Canvas& canvas, const Font font, const char* text, const int maxWidth) {
  std::string out = text ? text : "";
  if (maxWidth <= 0) return std::string();
  if (canvas.textWidth(font, out.c_str()) <= maxWidth) return out;
  // Straight to about the right length, then by single characters.
  out.resize(fittingBytes(canvas, font, out, std::max(1, maxWidth - canvas.textWidth(font, "..."))));
  while (!out.empty() && out.back() == ' ') out.pop_back();
  if (canvas.textWidth(font, (out + "...").c_str()) <= maxWidth) return out + "...";
  while (!out.empty()) {
    // Drop one whole character, then any space left hanging.
    out.pop_back();
    while (!out.empty() && isContinuation(out.back())) out.pop_back();
    if (!out.empty() && (static_cast<unsigned char>(out.back()) & 0xC0) == 0xC0) out.pop_back();
    while (!out.empty() && out.back() == ' ') out.pop_back();
    const std::string candidate = out + "...";
    if (canvas.textWidth(font, candidate.c_str()) <= maxWidth) return candidate;
  }
  return std::string();
}

std::vector<std::string> wrap(const Canvas& canvas, const Font font, const char* text, const int maxWidth,
                              const int maxLines) {
  std::vector<std::string> lines;
  if (!text || maxLines <= 0 || maxWidth <= 0) return lines;
  std::string line;
  const char* cursor = text;
  bool midWord = false;  // the word before was cut here, so no space goes between
  while (*cursor != '\0') {
    while (*cursor == ' ') {
      ++cursor;
      midWord = false;
    }
    const char* end = cursor;
    while (*end != '\0' && *end != ' ') ++end;
    if (end == cursor) break;
    std::string word(cursor, static_cast<size_t>(end - cursor));
    // A word wider than a line (a web address) is cut into pieces that fit.
    const size_t piece = fittingBytes(canvas, font, word, maxWidth);
    const bool cut = piece < word.size();
    if (cut) {
      word.resize(piece);
      end = cursor + piece;
    }
    const char* const space = midWord ? "" : " ";
    const std::string candidate = line.empty() ? word : line + space + word;
    if (line.empty() || canvas.textWidth(font, candidate.c_str()) <= maxWidth) {
      line = candidate;
    } else {
      if (static_cast<int>(lines.size()) == maxLines - 1) {
        // No room for another line: the rest is cut, visibly.
        lines.push_back(fit(canvas, font, (line + space + cursor).c_str(), maxWidth));
        return lines;
      }
      lines.push_back(line);
      line = word;
    }
    cursor = end;
    midWord = cut;
  }
  if (!line.empty()) lines.push_back(fit(canvas, font, line.c_str(), maxWidth));
  return lines;
}

Area drawFrame(Canvas& canvas, const Frame& frame) {
  const int width = canvas.width();
  drawMasthead(canvas, frame.status, frame.battery);

  // Tab strip: each tab sized to its name, the active one a black pill.
  const int tabs = static_cast<int>(Tab::Count);
  int total = 0;
  int widths[static_cast<int>(Tab::Count)];
  int count = 0;
  for (int i = 0; i < tabs; ++i) {
    widths[i] = frame.shown[i] ? canvas.textWidth(Font::Small, TAB_NAMES[i]) : 0;
    total += widths[i];
    if (frame.shown[i]) ++count;
  }
  // Equal space on both sides of every name; the pill fills its share.
  const int pad = std::max(4, (width - 2 * (MARGIN - 8) - total) / (2 * std::max(1, count)));
  const int labelY = MASTHEAD_HEIGHT + (TAB_HEIGHT - canvas.lineHeight(Font::Small)) / 2;
  int x = (width - (total + 2 * pad * count)) / 2;
  for (int i = 0; i < tabs; ++i) {
    if (!frame.shown[i]) continue;
    const int cell = widths[i] + 2 * pad;
    const bool active = i == static_cast<int>(frame.tab);
    if (active) {
      canvas.fillRound(x + 1, MASTHEAD_HEIGHT + (TAB_HEIGHT - TAB_PILL_HEIGHT) / 2, cell - 2, TAB_PILL_HEIGHT,
                       TAB_PILL_HEIGHT / 2, true);
    }
    canvas.text(Font::Small, x + pad, labelY, TAB_NAMES[i], !active);
    x += cell;
  }
  const int top = MASTHEAD_HEIGHT + TAB_HEIGHT;
  canvas.fill(MARGIN, top, width - 2 * MARGIN, RULE, true);

  Area content;
  content.x = 0;
  content.y = top + RULE;
  content.w = width;
  content.h = canvas.height() - content.y - frame.footerHeight;
  return content;
}

RowsResult drawRows(Canvas& canvas, const Area& area, const Row* rows, const int count, const int selected, int top) {
  RowsResult result;
  if (count <= 0) return result;
  const int inner = area.w - 2 * MARGIN;
  top = std::max(0, std::min(top, count - 1));
  if (selected >= 0 && selected < top) top = selected;

  // Rows that fit from `top`. A section label counts with its row.
  const auto fitFrom = [&](const int first) {
    int y = area.y;
    int rowIndex = first;
    while (rowIndex < count) {
      const int height = rowHeight(canvas, rows[rowIndex], inner, rowIndex == selected);
      if (y + height > area.bottom()) break;
      y += height;
      ++rowIndex;
    }
    return std::max(1, rowIndex - first);
  };
  if (selected >= 0) {
    while (top < selected && selected >= top + fitFrom(top)) ++top;
  }
  const int visible = fitFrom(top);

  int y = area.y;
  for (int i = top; i < top + visible && i < count; ++i) {
    const Row& row = rows[i];
    if (row.section) {
      dashLabel(canvas, area.x + MARGIN, y + SECTION_HEIGHT - canvas.lineHeight(Font::Small) - 6, row.section);
      y += SECTION_HEIGHT;
    }
    if (row.kind == RowKind::Card) {
      drawCard(canvas, row, area.x + MARGIN, y, inner, i == selected);
      y += cardHeight(canvas, row, inner) + 10;
    } else if (row.kind == RowKind::Segments) {
      drawSegments(canvas, row, area, y, i == selected);
      y += SEGMENT_HEIGHT + 2 * ROW_PAD;
    } else if (row.kind == RowKind::Habit) {
      drawHabit(canvas, row, area, y, i == selected);
      y += ROW_PAD + canvas.lineHeight(Font::Body) + ROW_PAD;
    } else {
      drawRow(canvas, row, area, y, i == selected);
      y += rowHeight(canvas, row, inner, i == selected) - (row.section ? SECTION_HEIGHT : 0);
    }
  }

  // A rounded track at the right edge shows where this page sits in a longer list.
  if (visible < count) {
    const int trackHeight = area.h - 8;
    const int thumb = std::max(20, trackHeight * visible / count);
    const int offset = (trackHeight - thumb) * top / std::max(1, count - visible);
    canvas.fillRound(area.right() - 7, area.y + 4 + offset, 4, thumb, 2, true);
  }

  result.top = top;
  result.visible = visible;
  return result;
}

Area drawNote(Canvas& canvas, const Area& area, const char* label, const char* text, const int maxLines) {
  if (!text || text[0] == '\0') return area;
  int y = area.y + 12;
  dashLabel(canvas, area.x + MARGIN, y, label);
  y += canvas.lineHeight(Font::Small) + 4;
  for (const std::string& line : wrap(canvas, Font::Body, text, area.w - 2 * MARGIN, maxLines)) {
    canvas.text(Font::Body, area.x + MARGIN, y, line.c_str());
    y += canvas.lineHeight(Font::Body);
  }
  y += 14;
  Area rest = area;
  rest.y = y;
  rest.h = area.bottom() - y;
  return rest;
}

Area drawHeading(Canvas& canvas, const Area& area, const char* title, const char* label, const leo::DayMark* week) {
  int y = area.y + 14;
  canvas.text(Font::TitleBold, area.x + MARGIN, y, title);
  if (label && label[0] != '\0') {
    canvas.text(Font::Small, area.right() - MARGIN - canvas.textWidth(Font::Small, label),
                y + canvas.lineHeight(Font::TitleBold) - canvas.lineHeight(Font::Small) - 2, label);
  }
  y += canvas.lineHeight(Font::TitleBold) + 10;
  if (week) {
    // Seven columns across the width: the day's initials over its mark. Today's
    // initials sit in a small black pill.
    const int column = (area.w - 2 * MARGIN) / 7;
    const int small = canvas.lineHeight(Font::Small);
    for (int i = 0; i < 7; ++i) {
      const int cx = area.x + MARGIN + i * column + column / 2;
      const bool today = week[i] == leo::DayMark::Today || week[i] == leo::DayMark::TodayMet;
      const int labelWidth = canvas.textWidth(Font::Small, DAY_INITIALS[i]);
      if (today) canvas.fillRound(cx - labelWidth / 2 - 7, y - 2, labelWidth + 14, small + 4, (small + 4) / 2, true);
      canvas.text(Font::Small, cx - labelWidth / 2, y, DAY_INITIALS[i], !today);
      dayMark(canvas, cx, y + small + 8 + WEEK_MARK / 2, WEEK_MARK, week[i]);
    }
    y += small + 8 + WEEK_MARK + 12;
  }
  Area rest = area;
  rest.y = y;
  rest.h = area.bottom() - rest.y;
  return rest;
}

namespace {

constexpr int TILE_COLUMNS = 3;
constexpr int TILE_GAP = 16;
constexpr int TILE_HEIGHT = 104;
constexpr int TILE_RADIUS = 18;
constexpr int TILE_LINE = 2;
constexpr int TILE_LABEL_GAP = 6;
constexpr int TILE_ROW_GAP = 14;
constexpr int ICON = 56;  // every icon is drawn in a box this size

// A rounded outline: ink outside, the tile's own colour inside.
void outline(Canvas& canvas, const int x, const int y, const int w, const int h, const int r, const int t,
             const bool ink) {
  canvas.fillRound(x, y, w, h, r, ink);
  canvas.fillRound(x + t, y + t, w - 2 * t, h - 2 * t, r > t ? r - t : 0, !ink);
}

// An arrowhead of the given height whose point is at (tipX, cy), facing right or left.
void arrowHead(Canvas& canvas, const int tipX, const int cy, const int height, const bool right, const bool ink) {
  for (int i = 0; i < height / 2; ++i) {
    const int x = right ? tipX - i : tipX + i;
    canvas.fill(x, cy - i, 1, 2 * i + 1, ink);
  }
}

// (x, y) is the top-left of the ICON box. `ink` is black on a plain tile and
// white on the selected one.
void drawIcon(Canvas& canvas, const Icon icon, const char* label, const int x, const int y, const bool ink) {
  switch (icon) {
    case Icon::Sync: {
      // Two arrows passing: out to the phone, back to the reader.
      canvas.fillRound(x + 6, y + 15, 34, 6, 3, ink);
      arrowHead(canvas, x + 52, y + 18, 26, true, ink);
      canvas.fillRound(x + 16, y + 35, 34, 6, 3, ink);
      arrowHead(canvas, x + 4, y + 38, 26, false, ink);
      break;
    }
    case Icon::Books: {
      // Three spines on a shelf.
      canvas.fillRound(x + 6, y + 6, 12, 40, 3, ink);
      outline(canvas, x + 22, y + 12, 12, 34, 3, 3, ink);
      canvas.fillRound(x + 38, y + 4, 12, 42, 3, ink);
      canvas.fillRound(x + 2, y + 48, 52, 4, 2, ink);
      break;
    }
    case Icon::Settings: {
      // Three sliders.
      static const int KNOB[3] = {34, 12, 26};
      for (int i = 0; i < 3; ++i) {
        const int cy = y + 12 + i * 16;
        canvas.fillRound(x + 4, cy - 2, 48, 4, 2, ink);
        canvas.fillRound(x + KNOB[i], cy - 7, 14, 14, 7, ink);
        canvas.fillRound(x + KNOB[i] + 4, cy - 3, 6, 6, 3, !ink);
      }
      break;
    }
    case Icon::Target: {
      // A reticle: a ring, a cross through it, a dot at the centre.
      outline(canvas, x + 6, y + 6, 44, 44, 22, 4, ink);
      canvas.fill(x + 26, y, 4, 20, ink);
      canvas.fill(x + 26, y + 36, 4, 20, ink);
      canvas.fill(x, y + 26, 20, 4, ink);
      canvas.fill(x + 36, y + 26, 20, 4, ink);
      canvas.fillRound(x + 24, y + 24, 8, 8, 4, ink);
      break;
    }
    case Icon::Plan: {
      // A clipboard with lines ticked off.
      outline(canvas, x + 8, y + 6, 40, 48, 6, 4, ink);
      canvas.fillRound(x + 19, y + 1, 18, 10, 4, ink);
      for (int i = 0; i < 3; ++i) {
        canvas.fillRound(x + 16, y + 20 + i * 10, 6, 5, 2, ink);
        canvas.fillRound(x + 26, y + 21 + i * 10, 15, 3, 1, ink);
      }
      break;
    }
    case Icon::Note: {
      // A page of writing with its corner turned.
      outline(canvas, x + 8, y + 2, 40, 52, 6, 4, ink);
      for (int i = 0; i < 14; ++i) canvas.fill(x + 34 + i, y + 2, 1, i + 1, !ink);
      for (int i = 0; i < 14; ++i) canvas.fill(x + 34, y + 2 + i, i + 1, 1, ink);
      for (int i = 0; i < 3; ++i) canvas.fillRound(x + 17, y + 23 + i * 9, i == 2 ? 14 : 22, 4, 2, ink);
      break;
    }
    case Icon::Calendar: {
      // A month: two rings, a solid head, days under it.
      outline(canvas, x + 4, y + 7, 48, 46, 8, 4, ink);
      canvas.fill(x + 6, y + 18, 44, 4, ink);
      canvas.fillRound(x + 15, y + 1, 5, 12, 2, ink);
      canvas.fillRound(x + 36, y + 1, 5, 12, 2, ink);
      for (int row = 0; row < 2; ++row) {
        for (int col = 0; col < 3; ++col) canvas.fillRound(x + 14 + col * 11, y + 28 + row * 11, 6, 6, 2, ink);
      }
      break;
    }
    case Icon::List: {
      for (int i = 0; i < 3; ++i) {
        canvas.fillRound(x + 4, y + 9 + i * 16, 8, 8, 4, ink);
        canvas.fillRound(x + 18, y + 11 + i * 16, 34, 4, 2, ink);
      }
      break;
    }
    case Icon::Calc: {
      outline(canvas, x + 8, y + 2, 40, 52, 8, 4, ink);
      canvas.fillRound(x + 15, y + 9, 26, 10, 3, ink);
      for (int row = 0; row < 3; ++row) {
        for (int col = 0; col < 3; ++col) canvas.fillRound(x + 15 + col * 10, y + 24 + row * 9, 6, 6, 2, ink);
      }
      break;
    }
    case Icon::Letter:
    default: {
      // The title's first character (all the bytes of it), large.
      char letter[5] = {0};
      size_t length = 0;
      if (label && label[0] != '\0') {
        letter[length++] = label[0];
        while (length < 4 && isContinuation(label[length])) {
          letter[length] = label[length];
          ++length;
        }
      }
      const int w = canvas.textWidth(Font::TitleBold, letter);
      canvas.text(Font::TitleBold, x + (ICON - w) / 2, y + (ICON - canvas.lineHeight(Font::TitleBold)) / 2, letter,
                  ink);
      break;
    }
  }
}

}  // namespace

Icon iconNamed(const char* name) {
  static const struct {
    const char* name;
    Icon icon;
  } NAMES[] = {{"sync", Icon::Sync},     {"books", Icon::Books}, {"settings", Icon::Settings},
               {"target", Icon::Target}, {"plan", Icon::Plan},   {"list", Icon::List},
               {"calc", Icon::Calc},     {"note", Icon::Note},   {"calendar", Icon::Calendar}};
  for (const auto& known : NAMES) {
    if (name && strcmp(name, known.name) == 0) return known.icon;
  }
  return Icon::Letter;
}

RowsResult drawTiles(Canvas& canvas, const Area& area, const Tile* tiles, const int count, const int selected,
                     int top) {
  const int small = canvas.lineHeight(Font::Small);
  const int body = canvas.lineHeight(Font::Body);
  const int tileWidth = (area.w - 2 * MARGIN - (TILE_COLUMNS - 1) * TILE_GAP) / TILE_COLUMNS;
  const int pitch = TILE_HEIGHT + TILE_LABEL_GAP + small + TILE_ROW_GAP;
  // The foot: a rule, the selected tile's name, and one line about it.
  const int footHeight = RULE + 10 + body + small + 8;
  const int gridTop = area.y + 16;
  const int visibleRows = std::max(1, (area.bottom() - footHeight - gridTop + TILE_ROW_GAP) / pitch);
  const int rowCount = (count + TILE_COLUMNS - 1) / TILE_COLUMNS;

  const int selectedRow = selected < 0 ? 0 : selected / TILE_COLUMNS;
  if (selectedRow < top) top = selectedRow;
  if (selectedRow >= top + visibleRows) top = selectedRow - visibleRows + 1;
  top = std::max(0, std::min(top, std::max(0, rowCount - visibleRows)));

  for (int i = top * TILE_COLUMNS; i < count && i < (top + visibleRows) * TILE_COLUMNS; ++i) {
    const int x = area.x + MARGIN + (i % TILE_COLUMNS) * (tileWidth + TILE_GAP);
    const int y = gridTop + (i / TILE_COLUMNS - top) * pitch;
    const bool chosen = i == selected;
    if (chosen) {
      canvas.fillRound(x, y, tileWidth, TILE_HEIGHT, TILE_RADIUS, true);
    } else {
      outline(canvas, x, y, tileWidth, TILE_HEIGHT, TILE_RADIUS, TILE_LINE, true);
    }
    drawIcon(canvas, tiles[i].icon, tiles[i].label, x + (tileWidth - ICON) / 2, y + (TILE_HEIGHT - ICON) / 2, !chosen);
    const std::string label = fit(canvas, Font::Small, tiles[i].label, tileWidth);
    canvas.text(Font::Small, x + (tileWidth - canvas.textWidth(Font::Small, label.c_str())) / 2,
                y + TILE_HEIGHT + TILE_LABEL_GAP, label.c_str());
  }

  if (selected >= 0 && selected < count) {
    int y = area.bottom() - footHeight;
    canvas.fill(area.x + MARGIN, y, area.w - 2 * MARGIN, RULE);
    y += RULE + 10;
    const int width = area.w - 2 * MARGIN;
    canvas.text(Font::BodyBold, area.x + MARGIN, y, fit(canvas, Font::BodyBold, tiles[selected].label, width).c_str());
    if (tiles[selected].detail && tiles[selected].detail[0] != '\0') {
      canvas.text(Font::Small, area.x + MARGIN, y + body,
                  fit(canvas, Font::Small, tiles[selected].detail, width).c_str());
    }
  }
  return RowsResult{top, visibleRows * TILE_COLUMNS};
}

namespace {

constexpr int PAGE_HEAD_TOP = 12;
constexpr int PAGE_HEAD_LABEL_GAP = 4;
constexpr int PAGE_HEAD_TITLE_GAP = 2;
constexpr int PAGE_HEAD_FOOT = 8;

int pageHeadHeight(const Canvas& canvas, const int width, const char* title, const char* about) {
  const int small = canvas.lineHeight(Font::Small);
  const int titles = static_cast<int>(wrap(canvas, Font::TitleBold, title, width, 2).size());
  const int abouts = static_cast<int>(wrap(canvas, Font::Small, about, width, 2).size());
  return PAGE_HEAD_TOP + small + PAGE_HEAD_LABEL_GAP + titles * canvas.lineHeight(Font::TitleBold) +
         PAGE_HEAD_TITLE_GAP + abouts * small + PAGE_HEAD_FOOT + RULE;
}

}  // namespace

Area drawPageHead(Canvas& canvas, const Area& area, const char* from, const char* title, const char* about) {
  const int width = area.w - 2 * MARGIN;
  int y = area.y + PAGE_HEAD_TOP;
  dashLabel(canvas, area.x + MARGIN, y, from);
  y += canvas.lineHeight(Font::Small) + PAGE_HEAD_LABEL_GAP;
  for (const std::string& line : wrap(canvas, Font::TitleBold, title, width, 2)) {
    canvas.text(Font::TitleBold, area.x + MARGIN, y, line.c_str());
    y += canvas.lineHeight(Font::TitleBold);
  }
  y += PAGE_HEAD_TITLE_GAP;
  for (const std::string& line : wrap(canvas, Font::Small, about, width, 2)) {
    canvas.text(Font::Small, area.x + MARGIN, y, line.c_str());
    y += canvas.lineHeight(Font::Small);
  }
  Area rest = area;
  rest.y = area.y + pageHeadHeight(canvas, width, title, about);
  rest.h = area.bottom() - rest.y;
  canvas.fill(area.x + MARGIN, rest.y - RULE, width, RULE);
  return rest;
}

namespace {

constexpr int NOTE_LINE = 3;      // added between lines, for reading
constexpr int NOTE_GAP = 9;       // above a paragraph or a list
constexpr int NOTE_ITEM_GAP = 3;  // between the items of a list
constexpr int NOTE_HEADING_GAP = 18;
constexpr int NOTE_BULLET_INDENT = 20;
constexpr int NOTE_BULLET = 6;

// Goes through a note's lines as they fall on pages: `first` pixels of room on
// page 0, `rest` on the others. Draws the ones on page `draw` at (x, y); -1
// draws none. Returns the number of pages.
int flowNote(Canvas& canvas, const leo::Note& note, const int width, const int first, const int rest, const int draw,
             const int x, const int y) {
  const int step = canvas.lineHeight(Font::Body) + NOTE_LINE;
  int page = 0;
  int used = 0;
  char before = '\0';
  bool numbered = false;
  for (const leo::NoteLine& line : note.lines) {
    const bool heading = line.kind == '=';
    const bool box = line.kind == 'o' || line.kind == 'x';
    const Font font = heading ? Font::BodyBold : Font::Body;
    const int indent = box ? TEXT_INDENT : line.kind == '-' ? NOTE_BULLET_INDENT : 0;
    const bool wasNumbered = numbered;
    numbered = line.kind == '.' && line.text[0] >= '0' && line.text[0] <= '9';
    const bool item = numbered ? wasNumbered : indent > 0 && (before == 'o' || before == 'x' || before == '-');
    int gap = heading ? NOTE_HEADING_GAP : item ? NOTE_ITEM_GAP : NOTE_GAP;
    const std::vector<std::string> words = wrap(canvas, font, line.text.c_str(), width - indent, 1000);
    for (size_t i = 0; i < words.size(); ++i) {
      if (i > 0 || used == 0) gap = 0;
      // A heading stays with the line under it.
      const int needed = gap + step * (heading && i == 0 ? static_cast<int>(words.size()) + 1 : 1);
      if (used > 0 && used + needed > (page == 0 ? first : rest)) {
        ++page;
        used = 0;
        gap = 0;
      }
      used += gap;
      if (page == draw) {
        const int lineY = y + used;
        const int middle = lineY + canvas.lineHeight(Font::Body) / 2;
        if (i == 0 && box) checkbox(canvas, x, middle - CHECKBOX / 2, line.kind == 'x');
        if (i == 0 && line.kind == '-') circle(canvas, x + NOTE_BULLET / 2 + 2, middle + 1, NOTE_BULLET, true);
        canvas.text(font, x + indent, lineY, words[i].c_str());
        if (line.kind == 'x') canvas.fill(x + indent, middle + 1, canvas.textWidth(font, words[i].c_str()), RULE);
      }
      used += step;
    }
    before = line.kind;
  }
  return page + 1;
}

}  // namespace

int drawNotePage(Canvas& canvas, const Area& area, const leo::Note& note, int page) {
  const int small = canvas.lineHeight(Font::Small);
  const int width = area.w - 2 * MARGIN;
  const int foot = small + 10;
  const int headFirst = pageHeadHeight(canvas, width, note.title.c_str(), note.about.c_str());
  const int headRest = 12 + small + 8;
  const int first = area.h - headFirst - NOTE_GAP - foot;
  const int rest = area.h - headRest - foot;

  const int pages = flowNote(canvas, note, width, first, rest, -1, 0, 0);
  page = std::max(0, std::min(page, pages - 1));
  const int x = area.x + MARGIN;
  if (page == 0) {
    const Area body = drawPageHead(canvas, area, "Notes", note.title.c_str(), note.about.c_str());
    if (note.lines.empty()) {
      drawEmpty(canvas, body, "Nothing in it yet", "");
      return pages;
    }
    flowNote(canvas, note, width, first, rest, page, x, body.y + NOTE_GAP);
  } else {
    dashLabel(canvas, x, area.y + 12, fit(canvas, Font::Small, note.title.c_str(), width - DASH_WIDTH - 8).c_str());
    flowNote(canvas, note, width, first, rest, page, x, area.y + headRest);
  }
  if (pages > 1) {
    char number[24];
    snprintf(number, sizeof(number), "%d of %d", page + 1, pages);
    canvas.text(Font::Small, area.x + (area.w - canvas.textWidth(Font::Small, number)) / 2, area.bottom() - small - 2,
                number);
  }
  return pages;
}

void drawEmpty(Canvas& canvas, const Area& area, const char* title, const char* detail) {
  const int titleHeight = canvas.lineHeight(Font::TitleBold);
  int y = area.y + area.h / 2 - titleHeight;
  canvas.text(Font::TitleBold, area.x + (area.w - canvas.textWidth(Font::TitleBold, title)) / 2, y, title);
  y += titleHeight + 6;
  for (const std::string& line : wrap(canvas, Font::Body, detail, area.w - 4 * MARGIN, 3)) {
    canvas.text(Font::Body, area.x + (area.w - canvas.textWidth(Font::Body, line.c_str())) / 2, y, line.c_str());
    y += canvas.lineHeight(Font::Body);
  }
}

void drawMessage(Canvas& canvas, const char* status, const char* title, const char* detail, const int footerHeight,
                 const int battery) {
  drawMasthead(canvas, status, battery);
  Area area;
  area.x = 0;
  area.y = MASTHEAD_HEIGHT;
  area.w = canvas.width();
  area.h = canvas.height() - MASTHEAD_HEIGHT - footerHeight;
  drawEmpty(canvas, area, title, detail);
}

void drawStatusPill(Canvas& canvas, const char* text, const bool onDark) {
  const int top = canvas.height() - STATUS_STRIP;
  // Background first: white on a light frame, black on an inverted one.
  canvas.fill(0, top, canvas.width(), STATUS_STRIP, onDark);
  const int width = canvas.textWidth(Font::Small, text) + 2 * SEGMENT_PAD + 14;
  const int x = (canvas.width() - width) / 2;
  const int y = top + (STATUS_STRIP - STATUS_PILL_HEIGHT) / 2;
  canvas.fillRound(x, y, width, STATUS_PILL_HEIGHT, STATUS_PILL_HEIGHT / 2, !onDark);
  // A small dot before the word, like a status light.
  const int dot = 6;
  canvas.fillRound(x + SEGMENT_PAD, y + (STATUS_PILL_HEIGHT - dot) / 2, dot, dot, dot / 2, onDark);
  canvas.text(Font::Small, x + SEGMENT_PAD + 14, y + (STATUS_PILL_HEIGHT - canvas.lineHeight(Font::Small)) / 2, text,
              onDark);
}

void drawSleep(Canvas& canvas, const char* status, const char* note, const Row* rows, const int count,
               const int battery) {
  drawMasthead(canvas, status, battery);
  Area area;
  area.x = 0;
  area.y = MASTHEAD_HEIGHT;
  area.w = canvas.width();
  // The foot of the screen is kept for the status pill.
  area.h = canvas.height() - MASTHEAD_HEIGHT - STATUS_STRIP;
  area = drawNote(canvas, area, "Leo", note, 3);
  if (!note || note[0] == '\0') {
    area.y += 8;
    area.h -= 8;
  }
  if (count > 0) {
    drawRows(canvas, area, rows, count, -1, 0);
  } else {
    drawEmpty(canvas, area, "All clear", "Nothing is open.");
  }
  drawStatusPill(canvas, "Sleeping", false);
}

void drawPrivateSleep(Canvas& canvas, const char* status, const int battery) {
  drawMasthead(canvas, status, battery);
  Area area;
  area.y = MASTHEAD_HEIGHT;
  area.w = canvas.width();
  area.h = canvas.height() - MASTHEAD_HEIGHT - STATUS_STRIP;
  drawEmpty(canvas, area, "Closed", "Press the power button to open your list.");
  drawStatusPill(canvas, "Sleeping", false);
}

}  // namespace leoui
