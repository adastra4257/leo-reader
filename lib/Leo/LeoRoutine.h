#pragma once

#include <string>
#include <vector>

#include "LeoTodo.h"

// The daily routine on the reader. Leo's server sends the whole week (each
// item with the days of the week it belongs to), so the reader shows the right
// routine on any day with no connection, and sends back what was ticked.
// Pure C++. The server's half is leo/routine.py.
//
// As sent after the training program in a sync reply, and as kept on the card:
//   routine 1
//   day 2026-11-16              the day the ticks below are for
//   part Morning
//   met 2026-11-15 2026-11-14   earlier days this part was met (optional)
//   - 127 x Wake up             days mask (bit 0 = Sunday), x = done, name
//   - 62 o Gym
//   endroutine
namespace leo {

constexpr size_t MAX_ROUTINE_PARTS = 6;
constexpr size_t MAX_ROUTINE_ITEMS = 24;
constexpr uint8_t EVERY_DAY = 0x7F;

struct RoutineItem {
  std::string name;
  uint8_t days = EVERY_DAY;
  bool done = false;
};

struct RoutinePart {
  std::string name;
  std::vector<RoutineItem> items;
  // Earlier days on which this part was met (four fifths of that day's items
  // ticked). Today is not in here; it is read from the ticks.
  std::vector<Day> met;
};

// How long a met day is remembered: enough for the week tracker.
constexpr int MET_DAYS_KEPT = 14;

struct Routine {
  std::vector<RoutinePart> parts;
  // The day the ticks belong to, NO_DATE when unknown.
  Day day = NO_DATE;
};

// The "routine 1" ... "endroutine" lines inside `text`, or empty when there
// is no complete block.
std::string extractRoutineBlock(const std::string& text);
bool parseRoutine(const std::string& text, Routine& out);
std::string serializeRoutine(const Routine& routine);

// True when the item belongs to `today`. With no clock every item is shown.
bool appliesOn(const RoutineItem& item, Day today);

// Today's version of one part: indexes into part.items.
std::vector<int> itemsToday(const RoutinePart& part, Day today);
// Parts that have anything today: indexes into routine.parts.
std::vector<int> partsToday(const Routine& routine, Day today);

// What was ticked, one line per part with anything done, for the server:
//   2026-11-16 | Morning | Wake up; Gym
// The day is "-" when unknown.
std::string routineLogLines(const Routine& routine);

// Moves the routine to `today`. When its ticks are for an earlier day they are
// returned as log lines (to be kept for the next sync) and cleared. With no
// clock, or the same day, nothing changes and the result is empty.
std::string rollOver(Routine& routine, Day today);

// Merges ticks from a newly synced routine: an item done in either is done,
// provided both are for the same day.
void mergeTicks(Routine& fresh, const Routine& local);

// Whether the part is met for `day`, judged from the ticks as they stand.
bool partMetNow(const RoutinePart& part, Day day);

// The week tracker for one part: Sunday to Saturday of the week `today` is in.
// With no clock, every day is Future.
void routineWeek(const RoutinePart& part, Day today, DayMark out[7]);

// The part to open on: the one whose name fits the hour (morning before noon,
// night or evening from six), if it still has something unticked; otherwise
// the first part with something unticked; otherwise -1 (show the tasks).
// `hour` < 0 means the time is unknown. Returns an index into routine.parts.
int partForNow(const Routine& routine, Day today, int hour);

}  // namespace leo
