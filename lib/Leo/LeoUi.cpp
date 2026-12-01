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

const char* const TAB_NAMES[] = {"Today", "List", "Routine", "Train", "System"};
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

// The sleeping cat sits on the first move's top edge, toward the right; its
// last line rests on the card.
constexpr int CAT_OVERLAP = 2;
constexpr int CAT_INSET = 22;
int catSpace() { return SLEEPING_CAT.height - CAT_OVERLAP; }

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
  if (row.kind == RowKind::Card) return height + catSpace() + cardHeight(canvas, row, width) + 10;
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

std::string fit(const Canvas& canvas, const Font font, const char* text, const int maxWidth) {
  std::string out = text ? text : "";
  if (maxWidth <= 0) return std::string();
  if (canvas.textWidth(font, out.c_str()) <= maxWidth) return out;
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
  if (!text || maxLines <= 0) return lines;
  std::string line;
  const char* cursor = text;
  while (*cursor != '\0') {
    while (*cursor == ' ') ++cursor;
    const char* end = cursor;
    while (*end != '\0' && *end != ' ') ++end;
    if (end == cursor) break;
    const std::string word(cursor, static_cast<size_t>(end - cursor));
    const std::string candidate = line.empty() ? word : line + " " + word;
    if (line.empty() || canvas.textWidth(font, candidate.c_str()) <= maxWidth) {
      line = candidate;
    } else {
      if (static_cast<int>(lines.size()) == maxLines - 1) {
        // No room for another line: the rest is cut, visibly.
        lines.push_back(fit(canvas, font, (line + " " + cursor).c_str(), maxWidth));
        return lines;
      }
      lines.push_back(line);
      line = word;
    }
    cursor = end;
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
  for (int i = 0; i < tabs; ++i) {
    widths[i] = canvas.textWidth(Font::Small, TAB_NAMES[i]);
    total += widths[i];
  }
  // Equal space on both sides of every name; the pill fills its share.
  const int pad = std::max(4, (width - 2 * (MARGIN - 8) - total) / (2 * tabs));
  const int labelY = MASTHEAD_HEIGHT + (TAB_HEIGHT - canvas.lineHeight(Font::Small)) / 2;
  int x = (width - (total + 2 * pad * tabs)) / 2;
  for (int i = 0; i < tabs; ++i) {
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
      drawArt(canvas, SLEEPING_CAT, area.right() - MARGIN - CAT_INSET - SLEEPING_CAT.width, y);
      y += catSpace();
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
  y += 6;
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
  area.y += 8;
  area.h -= 8;
  if (count > 0) {
    drawRows(canvas, area, rows, count, -1, 0);
  } else {
    drawEmpty(canvas, area, "All clear", "Nothing is open.");
  }
  drawStatusPill(canvas, "Sleeping", false);
}

}  // namespace leoui
