#include "LeoCalendar.h"

#include <cstdio>

namespace leo {

namespace {

// Reads the block whose first line starts at `pos`, checking its shape only.
CalendarBlock readBlock(const std::string& text, size_t pos, std::string& key, Span& block) {
  Span line;
  size_t count = 0;
  block.at = pos;
  if (!nextLine(text, pos, line) || !startsWith(text, line, "cal ")) return CalendarBlock::Absent;
  const size_t end = line.at + line.size;
  const size_t space = text.find(' ', line.at + 4);
  if (space == std::string::npos || space + 1 >= end || end - space - 1 > MAX_CALENDAR_KEY_BYTES ||
      !shortNumber(text, line.at + 4, space, count)) {
    return CalendarBlock::Absent;
  }
  if (count > MAX_EVENTS) return CalendarBlock::Broken;
  for (size_t i = 0; i < count; ++i) {
    if (!nextLine(text, pos, line) || !startsWith(text, line, "e ")) return CalendarBlock::Broken;
  }
  if (!nextLine(text, pos, line) || !isLine(text, line, "endcal")) return CalendarBlock::Broken;
  if (pos - block.at > MAX_CALENDAR_BYTES) return CalendarBlock::Broken;
  key = text.substr(space + 1, end - space - 1);
  block.size = pos - block.at;
  return CalendarBlock::Ok;
}

// "09:45" at text[at]; -1 for "-" or anything else.
int clockAt(const std::string& text, const size_t at, const size_t size) {
  size_t hours = 0;
  size_t minutes = 0;
  if (size != 5 || text[at + 2] != ':' || !shortNumber(text, at, at + 2, hours) ||
      !shortNumber(text, at + 3, at + 5, minutes) || hours > 23 || minutes > 59) {
    return -1;
  }
  return static_cast<int>(hours * 60 + minutes);
}

}  // namespace

FoundCalendar findCalendar(const std::string& reply) {
  FoundCalendar out;
  size_t pos = 0;
  Span line;
  // The block follows the list's "end": a task's words cannot start it.
  bool pastList = false;
  while (nextLine(reply, pos, line)) {
    if (isLine(reply, line, "end")) pastList = true;
    if (!pastList || !startsWith(reply, line, "cal ")) continue;
    out.state = readBlock(reply, line.at, out.key, out.block);
    if (out.state != CalendarBlock::Absent) return out;
  }
  return out;
}

bool parseCalendar(const std::string& text, const Day from, std::string& key, std::vector<CalendarEvent>& out) {
  out.clear();
  key.clear();
  Span block;
  if (readBlock(text, 0, key, block) != CalendarBlock::Ok) return false;
  size_t pos = 0;
  Span line;
  nextLine(text, pos, line);
  while (nextLine(text, pos, line) && startsWith(text, line, "e ")) {
    // "e <day> <start> <end> <title>": three words, then the rest.
    size_t at = line.at + 2;
    const size_t end = line.at + line.size;
    Span words[3];
    bool whole = true;
    for (Span& word : words) {
      const size_t space = text.find(' ', at);
      if (space == std::string::npos || space >= end) {
        whole = false;
        break;
      }
      word.at = at;
      word.size = space - at;
      at = space + 1;
    }
    if (!whole || at >= end) continue;
    CalendarEvent event;
    event.day = parseIsoDate(text.data() + words[0].at, words[0].size);
    if (event.day == NO_DATE || (from != NO_DATE && event.day < from)) continue;
    event.start = clockAt(text, words[1].at, words[1].size);
    if (event.start >= 0) event.end = clockAt(text, words[2].at, words[2].size);
    event.title = sanitizeText(text.substr(at, end - at));
    if (event.title.empty()) continue;
    out.push_back(std::move(event));
  }
  return true;
}

std::string eventTime(const CalendarEvent& event) {
  if (event.start < 0) return "all day";
  const auto hour = [](const int minutes) { return minutes / 60 % 12 == 0 ? 12 : minutes / 60 % 12; };
  const auto half = [](const int minutes) { return minutes < 12 * 60 ? " AM" : " PM"; };
  char buf[32];
  if (event.end <= event.start) {
    snprintf(buf, sizeof(buf), "%d:%02d%s", hour(event.start), event.start % 60, half(event.start));
  } else {
    // Over noon, "11:30-12:15 PM" can only start in the morning; "8:00 AM-9:00 PM" has to say so.
    constexpr int HALF = 12 * 60;
    const bool same = (event.start < HALF) == (event.end < HALF) || event.start % HALF > event.end % HALF;
    snprintf(buf, sizeof(buf), "%d:%02d%s-%d:%02d%s", hour(event.start), event.start % 60,
             same ? "" : half(event.start), hour(event.end), event.end % 60, half(event.end));
  }
  return buf;
}

}  // namespace leo
