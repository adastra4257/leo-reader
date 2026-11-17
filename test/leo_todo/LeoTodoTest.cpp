#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "LeoTodo.h"

using namespace leo;

namespace {
Day D(int y, int m, int d) { return daysFromCivil(y, m, d); }

std::string label(Day due, Day today) {
  char buf[24];
  formatDueLabel(due, today, buf, sizeof(buf));
  return buf;
}

std::vector<std::string> texts(const std::vector<Task>& tasks, const View& view) {
  std::vector<std::string> out;
  for (const uint16_t i : view.order) out.push_back(tasks[i].text);
  return out;
}
}  // namespace

TEST(LeoDates, CivilRoundTrip) {
  EXPECT_EQ(D(1970, 1, 1), 0);
  EXPECT_EQ(D(2026, 11, 16), 20773);
  for (Day day = D(2024, 1, 1); day <= D(2030, 12, 31); ++day) {
    int y, m, d;
    civilFromDays(day, y, m, d);
    ASSERT_TRUE(isValidCivil(y, m, d));
    ASSERT_EQ(daysFromCivil(y, m, d), day);
  }
}

TEST(LeoDates, Weekday) {
  EXPECT_EQ(weekdayOf(D(2026, 11, 16)), 1);  // Monday
  EXPECT_EQ(weekdayOf(D(2026, 11, 22)), 0);  // Sunday
  EXPECT_EQ(weekdayOf(D(1970, 1, 1)), 4);    // Thursday
}

TEST(LeoDates, IsoParse) {
  EXPECT_EQ(parseIsoDate("2026-11-18", 10), D(2026, 11, 18));
  EXPECT_EQ(parseIsoDate("2026-02-30", 10), NO_DATE);
  EXPECT_EQ(parseIsoDate("2026-13-01", 10), NO_DATE);
  EXPECT_EQ(parseIsoDate("2026-1-01", 9), NO_DATE);
  EXPECT_EQ(parseIsoDate("2026/11/18", 10), NO_DATE);
  EXPECT_EQ(parseIsoDate("2028-02-29", 10), D(2028, 2, 29));
  EXPECT_EQ(parseIsoDate("2027-02-29", 10), NO_DATE);
  char buf[11];
  formatIsoDate(D(2026, 1, 5), buf, sizeof(buf));
  EXPECT_STREQ(buf, "2026-01-05");
}

TEST(LeoDates, LooseParse) {
  const Day today = D(2026, 11, 16);  // Monday
  EXPECT_EQ(parseLooseDate("2026-12-07", today), D(2026, 12, 7));
  EXPECT_EQ(parseLooseDate("11-18", today), D(2026, 11, 18));
  EXPECT_EQ(parseLooseDate("11/18", today), D(2026, 11, 18));
  EXPECT_EQ(parseLooseDate("1/5", today), D(2027, 1, 5));
  EXPECT_EQ(parseLooseDate("11-01", today), D(2026, 11, 1));  // just passed: this year
  EXPECT_EQ(parseLooseDate("9-01", today), D(2027, 9, 1));    // long passed: next year
  EXPECT_EQ(parseLooseDate("today", today), today);
  EXPECT_EQ(parseLooseDate("Tomorrow", today), today + 1);
  EXPECT_EQ(parseLooseDate("wed", today), D(2026, 11, 18));
  EXPECT_EQ(parseLooseDate("friday", today), D(2026, 11, 20));
  EXPECT_EQ(parseLooseDate("mon", today), D(2026, 11, 23));  // never today
  EXPECT_EQ(parseLooseDate("13-40", today), NO_DATE);
  EXPECT_EQ(parseLooseDate("soon", today), NO_DATE);
  EXPECT_EQ(parseLooseDate("", today), NO_DATE);
  EXPECT_EQ(parseLooseDate("2/29", today), NO_DATE);  // neither 2026 nor 2027 is a leap year
  // No clock: only a full date can be read.
  EXPECT_EQ(parseLooseDate("11-18", NO_DATE), NO_DATE);
  EXPECT_EQ(parseLooseDate("wed", NO_DATE), NO_DATE);
  EXPECT_EQ(parseLooseDate("2026-11-18", NO_DATE), D(2026, 11, 18));
}

TEST(LeoText, Sanitize) {
  EXPECT_EQ(sanitizeText("  a \t b\r\n c  "), "a b c");
  EXPECT_EQ(sanitizeText("\x01\x02"), "");
  const std::string longText(400, 'a');
  EXPECT_EQ(sanitizeText(longText).size(), MAX_TEXT_BYTES);
  // Never splits a multi-byte character.
  std::string accents;
  for (int i = 0; i < 200; ++i) accents += "\xC3\xA9";  // é
  const std::string cut = sanitizeText(accents);
  EXPECT_LE(cut.size(), MAX_TEXT_BYTES);
  EXPECT_EQ(cut.size() % 2, 0u);
}

TEST(LeoLines, ParseForms) {
  Task t;
  ASSERT_TRUE(parseLine("- [ ] MATH 2010 Midterm 2 @2026-11-18", t));
  EXPECT_EQ(t.text, "MATH 2010 Midterm 2");
  EXPECT_EQ(t.due, D(2026, 11, 18));
  EXPECT_FALSE(t.done);
  EXPECT_FALSE(t.pinned);

  ASSERT_TRUE(parseLine("- [x] Pick up suit @2026-11-06 * =2026-11-07\r", t));
  EXPECT_EQ(t.text, "Pick up suit");
  EXPECT_TRUE(t.done);
  EXPECT_TRUE(t.pinned);
  EXPECT_EQ(t.due, D(2026, 11, 6));
  EXPECT_EQ(t.doneOn, D(2026, 11, 7));

  ASSERT_TRUE(parseLine("buy cat litter", t));
  EXPECT_EQ(t.text, "buy cat litter");
  EXPECT_FALSE(t.done);

  ASSERT_TRUE(parseLine("* call the office", t));
  EXPECT_EQ(t.text, "call the office");

  // A marker-looking word that is the whole text stays text.
  ASSERT_TRUE(parseLine("- [ ] *", t));
  EXPECT_EQ(t.text, "*");
  // An unreadable date stays in the text.
  ASSERT_TRUE(parseLine("- [ ] email prof @2026-99-99", t));
  EXPECT_EQ(t.text, "email prof @2026-99-99");
  EXPECT_EQ(t.due, NO_DATE);
  // A done date on an open task is dropped.
  ASSERT_TRUE(parseLine("- [ ] thing =2026-11-07", t));
  EXPECT_EQ(t.doneOn, NO_DATE);

  EXPECT_FALSE(parseLine("", t));
  EXPECT_FALSE(parseLine("   ", t));
  EXPECT_FALSE(parseLine("# comment", t));
  EXPECT_FALSE(parseLine("- [ ] ", t));
}

TEST(LeoLines, RoundTrip) {
  const std::string file =
      "# header\n"
      "- [ ] MATH 2010 Midterm 2 @2026-11-18\n"
      "- [ ] Text Carlos about Eleanor *\n"
      "- [x] Pick up suit @2026-11-06 =2026-11-06\n"
      "- [x] undated done\n"
      "- [ ] caf\xC3\xA9 devoirs @2026-11-20 *\n";
  std::vector<Task> tasks;
  ASSERT_TRUE(parseFile(file, tasks));
  ASSERT_EQ(tasks.size(), 5u);
  const std::string once = serializeFile(tasks);
  std::vector<Task> again;
  ASSERT_TRUE(parseFile(once, again));
  EXPECT_EQ(serializeFile(again), once);
  ASSERT_EQ(again.size(), 5u);
  EXPECT_EQ(again[4].text, "caf\xC3\xA9 devoirs");
  EXPECT_TRUE(again[4].pinned);
  EXPECT_EQ(again[2].doneOn, D(2026, 11, 6));
}

TEST(LeoLines, TooManyTasksIsReported) {
  std::string file;
  for (size_t i = 0; i < MAX_TASKS + 1; ++i) file += "task\n";
  std::vector<Task> tasks;
  EXPECT_FALSE(parseFile(file, tasks));
  EXPECT_EQ(tasks.size(), MAX_TASKS);
}

TEST(LeoQuickAdd, Forms) {
  const Day today = D(2026, 11, 16);
  Task t;
  ASSERT_TRUE(parseQuickAdd("Calc II Test 4 @11-23", today, t));
  EXPECT_EQ(t.text, "Calc II Test 4");
  EXPECT_EQ(t.due, D(2026, 11, 23));
  EXPECT_FALSE(t.pinned);

  ASSERT_TRUE(parseQuickAdd("text carlos!", today, t));
  EXPECT_EQ(t.text, "text carlos");
  EXPECT_TRUE(t.pinned);

  ASSERT_TRUE(parseQuickAdd("devoirs @fri !", today, t));
  EXPECT_EQ(t.text, "devoirs");
  EXPECT_EQ(t.due, D(2026, 11, 20));
  EXPECT_TRUE(t.pinned);

  ASSERT_TRUE(parseQuickAdd("devoirs ! @tomorrow", today, t));
  EXPECT_EQ(t.text, "devoirs");
  EXPECT_EQ(t.due, today + 1);
  EXPECT_TRUE(t.pinned);

  ASSERT_TRUE(parseQuickAdd("email me@example.com", today, t));
  EXPECT_EQ(t.text, "email me@example.com");
  EXPECT_EQ(t.due, NO_DATE);

  ASSERT_TRUE(parseQuickAdd("meet @sam", today, t));
  EXPECT_EQ(t.text, "meet @sam");

  // No clock: a short date cannot be placed in a year, so it stays as typed.
  ASSERT_TRUE(parseQuickAdd("quiz @11-23", NO_DATE, t));
  EXPECT_EQ(t.text, "quiz @11-23");
  EXPECT_EQ(t.due, NO_DATE);

  EXPECT_FALSE(parseQuickAdd("   ", today, t));
  EXPECT_FALSE(parseQuickAdd("!", today, t));
  EXPECT_FALSE(parseQuickAdd("@fri", today, t) && t.text.empty());
}

TEST(LeoView, SectionsAndOrder) {
  const Day today = D(2026, 11, 16);
  std::vector<Task> tasks;
  ASSERT_TRUE(
      parseFile("- [ ] later undated\n"
                "- [ ] midterm @2026-11-18\n"
                "- [ ] due tomorrow @2026-11-17\n"
                "- [ ] pinned undated *\n"
                "- [x] finished =2026-11-16\n"
                "- [ ] due today @2026-11-16\n"
                "- [ ] late one @2026-11-13\n"
                "- [ ] far @2026-12-07\n",
                tasks));
  View view;
  buildView(tasks, today, view);
  EXPECT_EQ(view.todayCount, 4);
  EXPECT_EQ(view.laterCount, 3);
  EXPECT_EQ(view.doneCount, 1);
  // "due today" has a real deadline, so it comes before the task pinned by hand.
  const std::vector<std::string> expected = {"late one", "due today", "pinned undated", "due tomorrow",
                                             "midterm",  "far",       "later undated",  "finished"};
  EXPECT_EQ(texts(tasks, view), expected);

  EXPECT_EQ(sectionOfRow(view, 0), Section::FirstMove);
  EXPECT_EQ(sectionOfRow(view, 1), Section::Today);
  EXPECT_EQ(sectionOfRow(view, 3), Section::Today);
  EXPECT_EQ(sectionOfRow(view, 4), Section::Later);
  EXPECT_EQ(sectionOfRow(view, 7), Section::Done);
  EXPECT_TRUE(rowStartsSection(view, 0));
  EXPECT_TRUE(rowStartsSection(view, 1));
  EXPECT_FALSE(rowStartsSection(view, 2));
  EXPECT_TRUE(rowStartsSection(view, 4));
  EXPECT_FALSE(rowStartsSection(view, 5));
  EXPECT_TRUE(rowStartsSection(view, 7));
  EXPECT_FALSE(rowStartsSection(view, 8));
}

TEST(LeoView, NoClockUsesPinsOnly) {
  std::vector<Task> tasks;
  ASSERT_TRUE(parseFile("- [ ] b @2026-11-18\n- [ ] a @2026-11-17\n- [ ] pin *\n- [ ] undated\n", tasks));
  View view;
  buildView(tasks, NO_DATE, view);
  EXPECT_EQ(view.todayCount, 1);
  const std::vector<std::string> expected = {"pin", "a", "b", "undated"};
  EXPECT_EQ(texts(tasks, view), expected);
}

TEST(LeoView, TodayIsCappedAtSeven) {
  const Day today = D(2026, 11, 16);
  std::vector<Task> tasks;
  for (int i = 0; i < 10; ++i) {
    Task t;
    t.text = "t" + std::to_string(i);
    t.due = today;
    tasks.push_back(t);
  }
  Task later;
  later.text = "later";
  later.due = today + 5;
  tasks.push_back(later);
  View view;
  buildView(tasks, today, view);
  EXPECT_EQ(view.todayCount, MAX_TODAY);
  EXPECT_EQ(view.laterCount, 4);
  EXPECT_EQ(tasks[view.order[7]].text, "t7");  // overflow leads Later
  EXPECT_EQ(tasks[view.order[10]].text, "later");
}

TEST(LeoView, EmptyAndOnlyLater) {
  std::vector<Task> tasks;
  View view;
  buildView(tasks, D(2026, 11, 16), view);
  EXPECT_TRUE(view.order.empty());
  EXPECT_FALSE(rowStartsSection(view, 0));

  ASSERT_TRUE(parseFile("one\ntwo\n", tasks));
  buildView(tasks, D(2026, 11, 16), view);
  EXPECT_EQ(view.todayCount, 0);
  EXPECT_EQ(sectionOfRow(view, 0), Section::FirstMove);
  EXPECT_EQ(sectionOfRow(view, 1), Section::Later);
  EXPECT_TRUE(rowStartsSection(view, 1));
}

TEST(LeoLabels, Due) {
  const Day today = D(2026, 11, 16);
  EXPECT_EQ(label(NO_DATE, today), "");
  EXPECT_EQ(label(today, today), "today");
  EXPECT_EQ(label(today + 1, today), "tomorrow");
  EXPECT_EQ(label(D(2026, 11, 18), today), "Wed 2d");
  EXPECT_EQ(label(D(2026, 11, 22), today), "Sun 6d");
  EXPECT_EQ(label(D(2026, 11, 23), today), "11-23 7d");
  EXPECT_EQ(label(D(2026, 12, 7), today), "12-07 21d");
  // Passed dates and clockless dates show plainly, with no count.
  EXPECT_EQ(label(D(2026, 11, 13), today), "11-13");
  EXPECT_EQ(label(D(2026, 11, 18), NO_DATE), "11-18");
  char buf[16];
  formatLongDate(today, buf, sizeof(buf));
  EXPECT_STREQ(buf, "Mon Nov 16");
}

TEST(LeoArchive, DoneBeforeTodayIsArchived) {
  const Day today = D(2026, 11, 16);
  std::vector<Task> tasks;
  ASSERT_TRUE(
      parseFile("- [ ] open\n"
                "- [x] old =2026-11-15\n"
                "- [x] fresh =2026-11-16\n"
                "- [x] undated\n",
                tasks));
  std::string archive;
  EXPECT_EQ(archiveDone(tasks, today, archive), 1);
  EXPECT_EQ(archive, "2026-11-15 old\n");
  ASSERT_EQ(tasks.size(), 3u);
  EXPECT_EQ(tasks[1].text, "fresh");

  // With no clock nothing dated is archived.
  archive.clear();
  EXPECT_EQ(archiveDone(tasks, NO_DATE, archive), 0);
  EXPECT_EQ(tasks.size(), 3u);
  // Archiving nothing leaves every task exactly as it was.
  EXPECT_EQ(tasks[0].text, "open");
  EXPECT_EQ(tasks[1].text, "fresh");
  EXPECT_EQ(tasks[2].text, "undated");
  EXPECT_EQ(archive, "");
}

TEST(LeoArchive, UndatedDoneIsBounded) {
  std::vector<Task> tasks;
  for (int i = 0; i < MAX_UNDATED_DONE + 3; ++i) {
    Task t;
    t.text = "d" + std::to_string(i);
    t.done = true;
    tasks.push_back(t);
  }
  std::string archive;
  EXPECT_EQ(archiveDone(tasks, NO_DATE, archive), 3);
  EXPECT_EQ(tasks.size(), static_cast<size_t>(MAX_UNDATED_DONE));
  EXPECT_EQ(tasks[0].text, "d3");
  EXPECT_EQ(archive, "---------- d0\n---------- d1\n---------- d2\n");
}

TEST(LeoDone, ToggleRecordsAndClears) {
  Task t;
  t.text = "x";
  setDone(t, true, D(2026, 11, 16));
  EXPECT_TRUE(t.done);
  EXPECT_EQ(t.doneOn, D(2026, 11, 16));
  setDone(t, false, D(2026, 11, 16));
  EXPECT_FALSE(t.done);
  EXPECT_EQ(t.doneOn, NO_DATE);
}

TEST(LeoInbox, LineForms) {
  const Day today = D(2026, 11, 16);
  Task t;
  ASSERT_TRUE(parseInboxLine("- [ ] FREN U4 @11-22", today, t));
  EXPECT_EQ(t.text, "FREN U4");
  EXPECT_EQ(t.due, D(2026, 11, 22));
  ASSERT_TRUE(parseInboxLine("call the cleaners!", today, t));
  EXPECT_TRUE(t.pinned);
  ASSERT_TRUE(parseInboxLine("- quiz @2026-11-20\r", today, t));
  EXPECT_EQ(t.due, D(2026, 11, 20));
  EXPECT_FALSE(t.done);
  EXPECT_FALSE(parseInboxLine("# note", today, t));
  EXPECT_FALSE(parseInboxLine("", today, t));
}

TEST(LeoInbox, MergeIsIdempotent) {
  std::vector<Task> tasks;
  ASSERT_TRUE(parseFile("- [ ] Quiz 3 @2026-11-20\n- [x] HW 5.1 @2026-11-16 =2026-11-16\n", tasks));
  std::vector<Task> incoming;
  ASSERT_TRUE(
      parseFile("quiz 3 @2026-11-20\nHW 5.1 @2026-11-16\nQuiz 3 @2026-11-27\nnew thing\nnew thing\n", incoming));
  EXPECT_EQ(mergeTasks(tasks, incoming), 2);
  ASSERT_EQ(tasks.size(), 4u);
  EXPECT_EQ(tasks[2].due, D(2026, 11, 27));
  EXPECT_EQ(tasks[3].text, "new thing");
  // A second merge of the same inbox adds nothing and reopens nothing.
  EXPECT_EQ(mergeTasks(tasks, incoming), 0);
  EXPECT_EQ(tasks.size(), 4u);
  EXPECT_TRUE(tasks[1].done);
}

TEST(LeoInbox, MergeStopsAtCapacity) {
  std::vector<Task> tasks(MAX_TASKS - 1);
  for (size_t i = 0; i < tasks.size(); ++i) tasks[i].text = "t" + std::to_string(i);
  std::vector<Task> incoming(3);
  incoming[0].text = "a";
  incoming[1].text = "b";
  incoming[2].text = "c";
  EXPECT_EQ(mergeTasks(tasks, incoming), 1);
  EXPECT_EQ(tasks.size(), MAX_TASKS);
}

TEST(LeoIds, MarkersRoundTrip) {
  Task t;
  ASSERT_TRUE(parseLine("- [ ] Midterm 2 @2026-11-18 * > ^k3f9q2", t));
  EXPECT_EQ(t.text, "Midterm 2");
  EXPECT_EQ(t.id, "k3f9q2");
  EXPECT_TRUE(t.lead);
  EXPECT_TRUE(t.pinned);
  EXPECT_EQ(formatLine(t), "- [ ] Midterm 2 @2026-11-18 * > ^k3f9q2");

  ASSERT_TRUE(parseLine("- [-] dropped ^p0d2ms", t));
  EXPECT_TRUE(t.deleted);
  EXPECT_FALSE(t.done);
  EXPECT_EQ(formatLine(t), "- [-] dropped ^p0d2ms");

  // Not ids: upper case, too long, empty. They stay in the text.
  ASSERT_TRUE(parseLine("- [ ] note ^ABC", t));
  EXPECT_EQ(t.text, "note ^ABC");
  EXPECT_TRUE(t.id.empty());
  ASSERT_TRUE(parseLine("- [ ] note ^abcdefghijklmn", t));
  EXPECT_TRUE(t.id.empty());
}

TEST(LeoIds, RevisionHeader) {
  std::vector<Task> tasks;
  uint32_t rev = 99;
  ASSERT_TRUE(parseFile("# Leo to-do list\n# rev 43\n- [ ] a ^x1\n", tasks, &rev));
  EXPECT_EQ(rev, 43u);
  EXPECT_EQ(serializeFile(tasks, rev),
            "# Leo to-do list. One task per line: - [ ] text @YYYY-MM-DD\n# rev 43\n- [ ] a ^x1\n");
  ASSERT_TRUE(parseFile("- [ ] a\n", tasks, &rev));
  EXPECT_EQ(rev, 0u);
  EXPECT_EQ(serializeFile(tasks).find("# rev"), std::string::npos);
}

TEST(LeoView, LeadComesFirstAndDeletedIsHidden) {
  const Day today = D(2026, 11, 16);
  std::vector<Task> tasks;
  ASSERT_TRUE(
      parseFile("- [ ] due today @2026-11-16\n"
                "- [-] gone @2026-11-16 ^d1\n"
                "- [ ] far but chosen @2026-12-01 > ^l1\n"
                "- [x] done lead > =2026-11-16\n"
                "- [ ] second lead is ignored >\n",
                tasks));
  View view;
  buildView(tasks, today, view);
  const std::vector<std::string> expected = {"far but chosen", "due today", "second lead is ignored", "done lead"};
  EXPECT_EQ(texts(tasks, view), expected);
  EXPECT_EQ(view.todayCount, 2);
  EXPECT_EQ(view.laterCount, 1);
}

TEST(LeoSync, ReplyIsAcceptedOnlyWhenComplete) {
  const std::string good =
      "leo-sync 1\nrev 43\ntime 1794830400\nnote midterm wednesday.\ntasks 2\n"
      "- [ ] Midterm 2 @2026-11-18 ^k3f9q2\n- [x] Suit =2026-11-16 ^a81zc\nend\n";
  SyncReply reply;
  ASSERT_TRUE(parseSyncReply(good, reply));
  EXPECT_EQ(reply.rev, 43u);
  EXPECT_EQ(reply.time, 1794830400);
  EXPECT_EQ(reply.note, "midterm wednesday.");
  ASSERT_EQ(reply.tasks.size(), 2u);
  EXPECT_EQ(reply.tasks[0].id, "k3f9q2");
  EXPECT_TRUE(reply.tasks[1].done);

  // An empty list and an empty note are valid.
  ASSERT_TRUE(parseSyncReply("leo-sync 1\nrev 1\ntime 0\nnote \ntasks 0\nend\n", reply));
  EXPECT_TRUE(reply.tasks.empty());
  EXPECT_EQ(reply.note, "");
  ASSERT_TRUE(parseSyncReply("leo-sync 1\r\nrev 1\r\ntime 5\r\nnote\r\ntasks 0\r\nend\r\n", reply));

  // Every way of being cut short or wrong is refused.
  for (size_t cut = 0; cut < good.size() - 1; ++cut) {
    EXPECT_FALSE(parseSyncReply(good.substr(0, cut), reply)) << "accepted a reply cut at " << cut;
  }
  EXPECT_FALSE(parseSyncReply("", reply));
  EXPECT_FALSE(parseSyncReply("<html>404</html>", reply));
  EXPECT_FALSE(parseSyncReply("leo-sync 2\nrev 1\ntime 0\nnote \ntasks 0\nend\n", reply));
  EXPECT_FALSE(parseSyncReply("leo-sync 1\nrev 0\ntime 0\nnote \ntasks 0\nend\n", reply));
  EXPECT_FALSE(parseSyncReply("leo-sync 1\nrev 1\ntime 0\nnote \ntasks 2\n- [ ] one\nend\n", reply));
  EXPECT_FALSE(parseSyncReply("leo-sync 1\nrev 1\ntime 0\nnote \ntasks 1\n- [ ] one\n- [ ] two\nend\n", reply));
  EXPECT_FALSE(parseSyncReply("leo-sync 1\nrev 1\ntime 0\nnote \ntasks 99999\nend\n", reply));
  EXPECT_FALSE(parseSyncReply("leo-sync 1\nrev x\ntime 0\nnote \ntasks 0\nend\n", reply));
}
