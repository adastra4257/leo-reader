#include <gtest/gtest.h>

#include <string>

#include "LeoRoutine.h"

using namespace leo;

namespace {
// 2026-11-16 is a Monday, 2026-11-22 a Sunday.
const Day MONDAY = daysFromCivil(2026, 11, 16);
const Day SUNDAY = daysFromCivil(2026, 11, 22);

const char* const BLOCK =
    "routine 1\nday 2026-11-16\n"
    "part Morning\n- 127 x Wake up\n- 62 o Gym\n- 127 o Shower\n"
    "part Day\n- 1 o Vacuum\n"
    "part Night\n- 127 o Floss\n"
    "endroutine\n";

Routine routine() {
  Routine r;
  EXPECT_TRUE(parseRoutine(BLOCK, r));
  return r;
}
}  // namespace

TEST(LeoRoutine, RoundTrip) {
  const Routine r = routine();
  ASSERT_EQ(r.parts.size(), 3u);
  EXPECT_EQ(r.day, MONDAY);
  EXPECT_EQ(r.parts[0].items[1].name, "Gym");
  EXPECT_EQ(r.parts[0].items[1].days, 62);
  EXPECT_TRUE(r.parts[0].items[0].done);
  EXPECT_EQ(serializeRoutine(r), BLOCK);
  EXPECT_EQ(extractRoutineBlock(std::string("leo-sync 1\nend\ntrain 1\nendtrain\n") + BLOCK), BLOCK);
}

TEST(LeoRoutine, IncompleteOrOddBlocksAreRefused) {
  Routine r;
  const std::string block = BLOCK;
  for (size_t cut = 0; cut < block.size() - 1; ++cut) {
    EXPECT_FALSE(parseRoutine(block.substr(0, cut), r)) << "accepted a block cut at " << cut;
  }
  EXPECT_FALSE(parseRoutine("", r));
  EXPECT_FALSE(parseRoutine("routine 1\nday 2026-11-16\n- 127 o orphan\nendroutine\n", r));
  EXPECT_FALSE(parseRoutine("routine 1\nday 2026-11-16\npart Empty\nendroutine\n", r));
  EXPECT_FALSE(parseRoutine("routine 1\nday 2026-11-16\npart A\n- 0 o never\nendroutine\n", r));
  EXPECT_FALSE(parseRoutine("routine 1\nday 2026-11-16\npart A\n- 200 o x\nendroutine\n", r));
  EXPECT_FALSE(parseRoutine("routine 1\nday 2026-11-16\npart A\n- 127 ? x\nendroutine\n", r));
  // No routine at all is valid, and so is an unknown day.
  ASSERT_TRUE(parseRoutine("routine 1\nday -\nendroutine\n", r));
  EXPECT_TRUE(r.parts.empty());
  EXPECT_EQ(r.day, NO_DATE);
}

TEST(LeoRoutine, TheDayOfTheWeekDecidesWhatShows) {
  const Routine r = routine();
  // Monday: gym is on, the Sunday part is not.
  EXPECT_EQ(partsToday(r, MONDAY), (std::vector<int>{0, 2}));
  EXPECT_EQ(itemsToday(r.parts[0], MONDAY), (std::vector<int>{0, 1, 2}));
  // Sunday: no gym, and the chores appear.
  EXPECT_EQ(partsToday(r, SUNDAY), (std::vector<int>{0, 1, 2}));
  EXPECT_EQ(itemsToday(r.parts[0], SUNDAY), (std::vector<int>{0, 2}));
  // No clock: everything, so nothing is hidden by mistake.
  EXPECT_EQ(partsToday(r, NO_DATE), (std::vector<int>{0, 1, 2}));
  EXPECT_EQ(itemsToday(r.parts[0], NO_DATE).size(), 3u);
}

TEST(LeoRoutine, ANewDayClearsTheTicksAndKeepsARecord) {
  Routine r = routine();
  r.parts[2].items[0].done = true;
  EXPECT_EQ(rollOver(r, MONDAY), "");  // same day: nothing happens
  EXPECT_TRUE(r.parts[0].items[0].done);
  EXPECT_EQ(rollOver(r, NO_DATE), "");  // no clock: nothing happens
  EXPECT_TRUE(r.parts[0].items[0].done);

  const std::string log = rollOver(r, MONDAY + 1);
  EXPECT_EQ(log, "2026-11-16 | Morning | Wake up\n2026-11-16 | Night | Floss\n");
  EXPECT_EQ(r.day, MONDAY + 1);
  EXPECT_FALSE(r.parts[0].items[0].done);
  EXPECT_FALSE(r.parts[2].items[0].done);
  EXPECT_EQ(routineLogLines(r), "");
}

TEST(LeoRoutine, TicksFromBothSidesAreKept) {
  Routine local = routine();
  local.parts[0].items[2].done = true;  // Shower ticked on the reader
  Routine fresh;
  ASSERT_TRUE(
      parseRoutine("routine 1\nday 2026-11-16\npart Morning\n- 127 o Wake up\n- 62 x Gym\n- 127 o Shower\n"
                   "- 127 o New item\nendroutine\n",
                   fresh));
  mergeTicks(fresh, local);
  EXPECT_TRUE(fresh.parts[0].items[0].done);   // from the reader
  EXPECT_TRUE(fresh.parts[0].items[1].done);   // from the server
  EXPECT_TRUE(fresh.parts[0].items[2].done);   // from the reader
  EXPECT_FALSE(fresh.parts[0].items[3].done);  // new, untouched

  // Ticks for another day are not carried over.
  Routine tomorrow;
  ASSERT_TRUE(parseRoutine("routine 1\nday 2026-11-17\npart Morning\n- 127 o Wake up\nendroutine\n", tomorrow));
  mergeTicks(tomorrow, local);
  EXPECT_FALSE(tomorrow.parts[0].items[0].done);
}

TEST(LeoRoutine, ThePartThatFitsTheHourOpensFirst) {
  Routine r = routine();
  EXPECT_EQ(partForNow(r, MONDAY, 7), 0);    // morning
  EXPECT_EQ(partForNow(r, MONDAY, 14), -1);  // "Day" is not on Mondays: the tasks
  EXPECT_EQ(partForNow(r, SUNDAY, 14), 1);
  EXPECT_EQ(partForNow(r, MONDAY, 21), 2);  // night
  for (RoutineItem& item : r.parts[0].items) item.done = true;
  EXPECT_EQ(partForNow(r, MONDAY, 7), -1);  // morning finished: the tasks
  EXPECT_EQ(partForNow(r, MONDAY, -1), 2);  // no clock: the first part with anything left
}

TEST(LeoWeek, FourFifthsMeetsTheDay) {
  EXPECT_TRUE(meetsShare(9, 11));
  EXPECT_FALSE(meetsShare(8, 11));
  EXPECT_TRUE(meetsShare(4, 5));
  EXPECT_FALSE(meetsShare(3, 4));
  EXPECT_TRUE(meetsShare(8, 8));
  EXPECT_TRUE(meetsShare(1, 1));
  EXPECT_FALSE(meetsShare(0, 0));
  EXPECT_EQ(weekStart(MONDAY), MONDAY - 1);
  EXPECT_EQ(weekStart(SUNDAY), SUNDAY);
  EXPECT_EQ(weekStart(NO_DATE), NO_DATE);
}

TEST(LeoWeek, RoutineTrackerRunsSundayToSaturday) {
  // Wednesday 2026-11-18. Five items every day, one of them weekdays only.
  const Day wednesday = MONDAY + 2;
  Routine r;
  ASSERT_TRUE(
      parseRoutine("routine 1\nday 2026-11-18\npart Morning\nmet 2026-11-15 2026-11-17 2026-11-01\n"
                   "- 127 x A\n- 127 x B\n- 127 x C\n- 127 x D\n- 62 o E\n"
                   "part Day\n- 1 o Vacuum\nendroutine\n",
                   r));
  EXPECT_EQ(r.parts[0].met.size(), 3u);
  EXPECT_EQ(serializeRoutine(r).find("met 2026-11-15 2026-11-17 2026-11-01"),
            std::string("routine 1\nday 2026-11-18\npart Morning\n").size());

  DayMark week[7];
  routineWeek(r.parts[0], wednesday, week);
  EXPECT_EQ(week[0], DayMark::Met);       // Sunday, in the met list
  EXPECT_EQ(week[1], DayMark::Open);      // Monday, not met
  EXPECT_EQ(week[2], DayMark::Met);       // Tuesday
  EXPECT_EQ(week[3], DayMark::TodayMet);  // 4 of 5 ticked today
  EXPECT_EQ(week[4], DayMark::Future);
  EXPECT_EQ(week[6], DayMark::Future);

  r.parts[0].items[0].done = false;  // 3 of 5: not yet
  routineWeek(r.parts[0], wednesday, week);
  EXPECT_EQ(week[3], DayMark::Today);

  // A part set for Sundays only is off on every other day.
  routineWeek(r.parts[1], wednesday, week);
  EXPECT_EQ(week[0], DayMark::Open);
  for (int i = 1; i < 7; ++i) EXPECT_EQ(week[i], DayMark::Off);

  // No clock: nothing is claimed.
  routineWeek(r.parts[0], NO_DATE, week);
  for (int i = 0; i < 7; ++i) EXPECT_EQ(week[i], DayMark::Future);
}

TEST(LeoWeek, ADayThatEndsMetIsRemembered) {
  Routine r;
  ASSERT_TRUE(
      parseRoutine("routine 1\nday 2026-11-16\npart Morning\nmet 2026-10-01\n- 127 x A\n- 127 x B\n- 127 x C\n"
                   "- 127 x D\n- 127 o E\npart Night\n- 127 o Floss\nendroutine\n",
                   r));
  rollOver(r, MONDAY + 1);
  // Monday was met for Morning (4 of 5) and not for Night; the October day is too old to keep.
  EXPECT_EQ(r.parts[0].met, (std::vector<Day>{MONDAY}));
  EXPECT_TRUE(r.parts[1].met.empty());
  DayMark week[7];
  routineWeek(r.parts[0], MONDAY + 1, week);
  EXPECT_EQ(week[1], DayMark::Met);
  EXPECT_EQ(week[2], DayMark::Today);
}
