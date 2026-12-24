// The calendar in a sync reply (lib/Leo/LeoCalendar.h). The app's
// CoverTests.swift (theReaderIsSentTheComingDays) writes the same lines.
#include <LeoCalendar.h>
#include <gtest/gtest.h>

using leo::CalendarBlock;

namespace {
const std::string HEAD = "leo-sync 1\nrev 2\ntime 0\nnote \ntasks 1\n- [ ] cal 1 ab ^k\nend\n";
const std::string WEEK =
    "cal 4 9f3a12bc\ne 2026-12-23 - - Early release\ne 2026-12-23 08:05 08:35 Staff \"sync\" room 2\n"
    "e 2026-12-24 11:30 12:15 endcal\ne 2026-12-24 23:00 23:59 Busy\nendcal\n";
}  // namespace

TEST(LeoCalendar, FindsItAfterTheListAndReadsIt) {
  const std::string reply = HEAD + "notes 1 ab\nnote 1\n# cal 1 ab\nendnotes\n" + WEEK + "apps 0\nendapps\n";
  const leo::FoundCalendar found = leo::findCalendar(reply);
  ASSERT_EQ(found.state, CalendarBlock::Ok);
  EXPECT_EQ(found.key, "9f3a12bc");
  EXPECT_EQ(reply.substr(found.block.at, found.block.size), WEEK);

  std::string key;
  std::vector<leo::CalendarEvent> events;
  ASSERT_TRUE(leo::parseCalendar(WEEK, leo::NO_DATE, key, events));
  EXPECT_EQ(key, "9f3a12bc");
  ASSERT_EQ(events.size(), 4u);
  EXPECT_EQ(leo::eventTime(events[0]), "all day");
  EXPECT_EQ(events[1].title, "Staff \"sync\" room 2");
  EXPECT_EQ(leo::eventTime(events[1]), "8:05-8:35 AM");
  EXPECT_EQ(events[2].title, "endcal");
  EXPECT_EQ(leo::eventTime(events[2]), "11:30-12:15 PM");
  EXPECT_EQ(leo::eventTime(leo::CalendarEvent{0, 8 * 60, 21 * 60, "Fair"}), "8:00 AM-9:00 PM");
  EXPECT_EQ(leo::eventTime(leo::CalendarEvent{0, 0, 12 * 60, "Dig"}), "12:00 AM-12:00 PM");
  EXPECT_EQ(leo::eventTime(events[3]), "11:00-11:59 PM");
  // Days gone by are left out.
  ASSERT_TRUE(leo::parseCalendar(WEEK, events[2].day, key, events));
  EXPECT_EQ(events.size(), 2u);
}

TEST(LeoCalendar, NoneIsAnAnswerToo) {
  EXPECT_EQ(leo::findCalendar(HEAD + "cal 0 0\nendcal\n").state, CalendarBlock::Ok);
  EXPECT_EQ(leo::findCalendar(HEAD).state, CalendarBlock::Absent);
}

TEST(LeoCalendar, CutShortOrMalformedIsBroken) {
  const std::string whole = HEAD + WEEK;
  for (size_t cut = HEAD.size() + 15; cut < whole.size() - 1; ++cut) {
    EXPECT_EQ(leo::findCalendar(whole.substr(0, cut)).state, CalendarBlock::Broken) << cut;
  }
  EXPECT_EQ(leo::findCalendar(HEAD + "cal 101 ab\nendcal\n").state, CalendarBlock::Broken);
  EXPECT_EQ(leo::findCalendar(HEAD + "cal 1 ab\ne " + std::string(9000, 'x') + "\nendcal\n").state,
            CalendarBlock::Broken);
  EXPECT_EQ(leo::findCalendar(HEAD + "cal x ab\nendcal\n").state, CalendarBlock::Absent);
}

TEST(LeoCalendar, ALineThatCannotBeReadIsPassedOver) {
  std::string key;
  std::vector<leo::CalendarEvent> events;
  ASSERT_TRUE(
      leo::parseCalendar("cal 6 ab\ne \ne 2026-12-24\ne someday - - X\ne 2026-12-24 - - \n"
                         "e 2026-12-24 25:00 9 Odd\ne 2026-12-24 09:00 09:00 Dot\nendcal\n",
                         leo::NO_DATE, key, events));
  ASSERT_EQ(events.size(), 2u);
  EXPECT_EQ(leo::eventTime(events[0]), "all day");
  EXPECT_EQ(leo::eventTime(events[1]), "9:00 AM");
  EXPECT_FALSE(leo::parseCalendar("", leo::NO_DATE, key, events));
}
