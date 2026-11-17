#include <gtest/gtest.h>

#include <string>

#include "LeoTrain.h"

using namespace leo;

namespace {
const char* const BLOCK =
    "train 1\nnext 1\nweek 2\ngoal 4\n"
    "session Upper A\n- Chest press | 3 x 8-12 | 88 lb\n- Lat pulldown | 3 x 8-12 |\n"
    "session Lower A\n- Squat machine | 3 x 8-12 | \n- Row, easy | 10 min\n"
    "endtrain\n";

Program program() {
  Program p;
  EXPECT_TRUE(parseProgram(BLOCK, p));
  return p;
}
}  // namespace

TEST(LeoTrain, ProgramIsReadFromAReply) {
  const std::string reply = std::string("leo-sync 1\nrev 3\ntime 0\nnote \ntasks 0\nend\n") + BLOCK;
  Program p;
  ASSERT_TRUE(parseProgram(reply, p));
  EXPECT_EQ(p.next, 1);
  EXPECT_EQ(p.week, 2);
  EXPECT_EQ(p.goal, 4);
  ASSERT_EQ(p.sessions.size(), 2u);
  EXPECT_EQ(p.sessions[0].name, "Upper A");
  EXPECT_EQ(p.sessions[0].exercises[0].name, "Chest press");
  EXPECT_EQ(p.sessions[0].exercises[0].target, "3 x 8-12");
  EXPECT_EQ(p.sessions[0].exercises[0].load, "88 lb");
  EXPECT_EQ(p.sessions[0].exercises[1].load, "");
  EXPECT_EQ(p.sessions[1].exercises[1].name, "Row, easy");
  EXPECT_EQ(p.sessions[1].exercises[1].target, "10 min");
  EXPECT_EQ(extractProgramBlock(reply), BLOCK);
}

TEST(LeoTrain, IncompleteOrOddBlocksAreRefused) {
  Program p;
  const std::string block = BLOCK;
  for (size_t cut = 0; cut < block.size() - 1; ++cut) {
    EXPECT_FALSE(parseProgram(block.substr(0, cut), p)) << "accepted a block cut at " << cut;
  }
  EXPECT_FALSE(parseProgram("", p));
  EXPECT_FALSE(parseProgram("leo-sync 1\nrev 3\ntime 0\nnote \ntasks 0\nend\n", p));  // an older server
  EXPECT_FALSE(parseProgram("train 1\nnext x\nweek 0\ngoal 4\nendtrain\n", p));
  EXPECT_FALSE(parseProgram("train 1\nnext 0\nweek 0\ngoal 4\n- orphan | a | b\nendtrain\n", p));
  EXPECT_FALSE(parseProgram("train 1\nnext 0\nweek 0\ngoal 4\nsession Empty\nendtrain\n", p));
  // No program at all is valid: an empty rotation.
  ASSERT_TRUE(parseProgram("train 1\nnext 0\nweek 0\ngoal 4\nendtrain\n", p));
  EXPECT_TRUE(p.sessions.empty());
  // An out-of-range "next" is brought back into the rotation.
  ASSERT_TRUE(parseProgram(std::string(BLOCK).replace(8, 6, "next 5"), p));
  EXPECT_EQ(p.next, 1);
}

TEST(LeoTrain, ProgressRoundTripsAndRejectsAMismatch) {
  const Program p = program();
  Progress progress;
  EXPECT_FALSE(parseProgress("", 0, 2, progress));
  EXPECT_EQ(progress.session, 0);
  ASSERT_EQ(progress.done.size(), 2u);
  EXPECT_EQ(progress.doneCount(), 0);

  progress.day = daysFromCivil(2026, 11, 16);
  progress.done[0] = true;
  progress.loads[0] = "93 lb";
  const std::string text = serializeProgress(progress);
  EXPECT_EQ(text, "session 0\nday 2026-11-16\nx 93 lb\no \n");

  Progress again;
  ASSERT_TRUE(parseProgress(text, 0, 2, again));
  EXPECT_EQ(again.day, progress.day);
  EXPECT_TRUE(again.done[0]);
  EXPECT_FALSE(again.done[1]);
  EXPECT_EQ(again.loads[0], "93 lb");
  EXPECT_EQ(effectiveLoad(p.sessions[0], again, 0), "93 lb");
  EXPECT_EQ(effectiveLoad(p.sessions[0], again, 1), "");

  // State for another session, or for a program that has changed shape, is dropped.
  EXPECT_FALSE(parseProgress(text, 1, 2, again));
  EXPECT_EQ(again.doneCount(), 0);
  EXPECT_FALSE(parseProgress(text, 0, 3, again));
  EXPECT_FALSE(parseProgress("session 0\nday 2026-11-16\nx 93 lb\n", 0, 2, again));
  EXPECT_FALSE(parseProgress("session 0\nday 2026-11-16\n? \no \n", 0, 2, again));

  // No clock: the day is kept as unknown.
  progress.day = NO_DATE;
  ASSERT_TRUE(parseProgress(serializeProgress(progress), 0, 2, again));
  EXPECT_EQ(again.day, NO_DATE);
}

TEST(LeoTrain, LogLineListsWhatWasDone) {
  const Program p = program();
  Progress progress;
  parseProgress("", 0, 2, progress);
  progress.day = daysFromCivil(2026, 11, 16);
  progress.done[0] = true;
  progress.done[1] = true;
  progress.loads[1] = "100 lb";
  EXPECT_EQ(logLine(p.sessions[0], progress), "2026-11-16 | Upper A | Chest press=88 lb; Lat pulldown=100 lb");
  progress.done[0] = false;
  progress.loads[1].clear();
  EXPECT_EQ(logLine(p.sessions[0], progress), "2026-11-16 | Upper A | Lat pulldown");
  progress.day = NO_DATE;
  EXPECT_EQ(logLine(p.sessions[0], progress), "- | Upper A | Lat pulldown");
  EXPECT_EQ(countLogLines("a\n\nb\n  \n"), 2);
  EXPECT_EQ(countLogLines(""), 0);
}

TEST(LeoTrain, LoadsStepAndKeepTheirUnit) {
  EXPECT_EQ(adjustLoad("88 lb", 5), "93 lb");
  EXPECT_EQ(adjustLoad("88 lb", -10), "78 lb");
  EXPECT_EQ(adjustLoad("33 lb/arm", 5), "38 lb/arm");
  EXPECT_EQ(adjustLoad("5 lb", -10), "0 lb");
  EXPECT_EQ(adjustLoad("", 5), "5 lb");
  EXPECT_EQ(adjustLoad("", -5), "0 lb");
  EXPECT_EQ(adjustLoad("100", 10), "110");
  EXPECT_EQ(adjustLoad("bodyweight", 5), "bodyweight");
}

TEST(LeoTrain, WeekTrackerShowsSessionsAndDaysOff) {
  Program p;
  ASSERT_TRUE(
      parseProgram("train 1\nnext 1\nweek 2\ngoal 4\ngymdays 62\ndays 2026-11-16 2026-11-21 2026-11-09\n"
                   "session Upper A\n- Chest press | 3 x 8-12 | 88 lb\nendtrain\n",
                   p));
  EXPECT_EQ(p.gymDays, 62);
  EXPECT_EQ(p.days.size(), 3u);
  const Day wednesday = daysFromCivil(2026, 11, 18);
  DayMark week[7];
  trainWeek(p, wednesday, week);
  EXPECT_EQ(week[0], DayMark::Off);    // Sunday: not a gym day
  EXPECT_EQ(week[1], DayMark::Met);    // Monday: done
  EXPECT_EQ(week[2], DayMark::Open);   // Tuesday: nothing
  EXPECT_EQ(week[3], DayMark::Today);  // Wednesday
  EXPECT_EQ(week[4], DayMark::Future);
  EXPECT_EQ(week[6], DayMark::Met);  // Saturday: not a gym day, but a session was done, so it shows

  p.days.push_back(wednesday);
  trainWeek(p, wednesday, week);
  EXPECT_EQ(week[3], DayMark::TodayMet);

  // A program from before these lines existed still reads, with every day a gym day.
  ASSERT_TRUE(parseProgram("train 1\nnext 0\nweek 0\ngoal 4\nsession A\n- X | 1 | \nendtrain\n", p));
  EXPECT_EQ(p.gymDays, 0x7F);
  EXPECT_TRUE(p.days.empty());
  EXPECT_EQ(logLineDay("2026-11-16 | Upper A | X"), daysFromCivil(2026, 11, 16));
  EXPECT_EQ(logLineDay("- | Upper A"), NO_DATE);
}
