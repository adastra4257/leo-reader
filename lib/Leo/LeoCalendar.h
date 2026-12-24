#pragma once
// The coming days under Apps, from the calendars on the phone, to read here.
// No device code. Must match Sources/LeoCore/ReaderCalendar.swift in the app.
//
// The upload says which set of events this reader has, "#cal <key>" ("0" for
// none). When the phone's set is another one, it follows in the reply, whole:
//
//   cal 2 9f3a12bc
//   e 2026-12-23 09:00 09:45 Staff meeting
//   e 2026-12-24 - - Winter break
//   endcal
//
// A day with no times is an event that lasts all day. The block is kept on the
// card as it arrived, so a file that was cut short is known by its last line.
#include <cstddef>
#include <string>
#include <vector>

#include "LeoLines.h"
#include "LeoTodo.h"

namespace leo {

constexpr size_t MAX_EVENTS = 100;
constexpr size_t MAX_CALENDAR_BYTES = 8 * 1024;
constexpr size_t MAX_CALENDAR_KEY_BYTES = 16;

struct CalendarEvent {
  Day day = NO_DATE;
  // Minutes after midnight; -1 for all day.
  int start = -1;
  int end = -1;
  std::string title;
};

enum class CalendarBlock : unsigned char {
  Absent,  // the same events as here, or a phone that sends none: leave them
  Broken,  // cut short or malformed: leave them
  Ok,
};

struct FoundCalendar {
  CalendarBlock state = CalendarBlock::Absent;
  std::string key;
  // The whole block, when `state` is Ok.
  Span block;
};

// Finds the events in a sync reply, after the list, without copying them.
FoundCalendar findCalendar(const std::string& reply);

// Reads a block kept on the card. False when it is not whole. Events before
// `from` are left out (NO_DATE keeps them all); a line that cannot be read is
// passed over. `key` receives the block's key.
bool parseCalendar(const std::string& text, Day from, std::string& key, std::vector<CalendarEvent>& out);

// "8:05-8:35 AM", "11:30-12:15 PM", "8:00 AM-9:00 PM", "all day"; the start alone when the
// event has no length.
std::string eventTime(const CalendarEvent& event);

}  // namespace leo
