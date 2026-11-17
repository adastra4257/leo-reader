#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Leo's to-do list: the file format, the ordering rules, and the date maths.
// Pure C++ with no device dependencies, so the same code runs in the host
// tests (test/leo_todo) and on the reader.
//
// File format, one task per line:
//   - [ ] MATH 2010 Midterm 2 @2026-11-18
//   - [ ] Text Carlos about Eleanor *
//   - [x] Pick up suit @2026-11-06 =2026-11-06 ^a81zc0
//   - [-] dropped on the reader ^p0d2ms
// "@date" is the due date, "*" pins the task to Today, ">" marks the first
// move, "=date" is the day it was checked off, and "^id" is the id Leo's
// server gave the task. "[-]" is a task deleted on the reader and kept until
// the next sync tells the server. A plain line with no "- [ ]" prefix is an
// open task, so the file can be written by hand. Lines starting with "#" are
// comments; "# rev N" is the server revision the list came from.
// leo/todo.py on the server implements the same format and order.
namespace leo {

// Days since 1970-01-01 in the proleptic Gregorian calendar.
using Day = int32_t;
constexpr Day NO_DATE = INT32_MIN;

constexpr size_t MAX_TEXT_BYTES = 160;
constexpr size_t MAX_TASKS = 400;
// Rule from Leo's triage: Today holds at most seven items.
constexpr int MAX_TODAY = 7;
// A task with a due date within this many days of today belongs to Today.
constexpr int TODAY_WINDOW_DAYS = 1;
// Checked-off tasks with no known done date are archived past this many.
constexpr int MAX_UNDATED_DONE = 10;

struct Task {
  std::string text;
  Day due = NO_DATE;
  Day doneOn = NO_DATE;
  bool done = false;
  bool pinned = false;
  // Leo chose this as the first move; it leads Today whatever its date.
  bool lead = false;
  // Deleted on the reader, hidden, and waiting for the server to hear of it.
  bool deleted = false;
  // Server id, empty for a task the server has not seen yet.
  std::string id;
};

constexpr size_t MAX_ID_CHARS = 12;

Day daysFromCivil(int year, int month, int day);
void civilFromDays(Day days, int& year, int& month, int& day);
// 0 = Sunday.
int weekdayOf(Day days);
bool isValidCivil(int year, int month, int day);

// Strict YYYY-MM-DD. Returns NO_DATE when the text is anything else.
Day parseIsoDate(const char* text, size_t length);
// Writes YYYY-MM-DD; buf needs 11 bytes.
void formatIsoDate(Day day, char* buf, size_t bufSize);

// A date the way someone types it: YYYY-MM-DD, MM-DD, M/D, "today",
// "tomorrow", or a weekday name ("wed", "friday" = the next one, never today).
// Forms without a year need `today`; they return NO_DATE when it is NO_DATE.
Day parseLooseDate(const std::string& text, Day today);

// Drops control characters, trims, collapses runs of spaces, and cuts the
// result to MAX_TEXT_BYTES on a UTF-8 boundary.
std::string sanitizeText(const std::string& text);

// One line of the file. Returns false for blank lines and comments.
bool parseLine(const std::string& line, Task& out);
std::string formatLine(const Task& task);

// Whole file. Returns false when the file holds more than MAX_TASKS tasks;
// `out` then has the first MAX_TASKS and must not be saved back.
// `rev`, when given, receives the "# rev N" value, or 0 if the file has none.
bool parseFile(const std::string& content, std::vector<Task>& out, uint32_t* rev = nullptr);
// A non-zero `rev` is written back as the "# rev N" line.
std::string serializeFile(const std::vector<Task>& tasks, uint32_t rev = 0);

// A task as typed on the reader or the phone page: trailing "@date" sets the
// due date and a trailing "!" or "*" pins it. A date that cannot be read stays
// in the text. Returns false when no text is left.
bool parseQuickAdd(const std::string& input, Day today, Task& out);

// One line of the inbox file (/leo/inbox.txt), where anything outside the
// reader leaves new tasks: quick-add syntax, with an optional "- [ ] " prefix.
// Returns false for blank lines and comments.
bool parseInboxLine(const std::string& line, Day today, Task& out);

// Adds each incoming task unless the list already holds one with the same
// text (ignoring case) and due date, open or done. Merging the same inbox
// twice therefore changes nothing. Stops at MAX_TASKS. Returns how many were
// added.
int mergeTasks(std::vector<Task>& tasks, const std::vector<Task>& incoming);

// The order tasks are shown in: Today, then Later, then Done. Each entry is an
// index into the task vector.
struct View {
  std::vector<uint16_t> order;
  uint16_t todayCount = 0;
  uint16_t laterCount = 0;
  uint16_t doneCount = 0;
  uint16_t openCount() const { return static_cast<uint16_t>(todayCount + laterCount); }
};

enum class Section : uint8_t { FirstMove, Today, Later, Done };

// `today` may be NO_DATE (clock not set): then only pinned tasks are in Today.
void buildView(const std::vector<Task>& tasks, Day today, View& view);
// Which section the row at `row` of the view sits in. Row 0 is the first move
// whenever any task is open.
Section sectionOfRow(const View& view, int row);
// True when `row` is the first row of its section and so carries the heading.
bool rowStartsSection(const View& view, int row);
const char* sectionName(Section section);

// Short due label for a row: "today", "tomorrow", "Wed 2d", "11-23 7d". A date
// that has passed, or any date while `today` is unknown, shows as plain
// "11-13": Leo does not count days overdue. Empty when the task has no date.
void formatDueLabel(Day due, Day today, char* buf, size_t bufSize);
// "Mon Nov 16"; buf needs 11 bytes.
void formatLongDate(Day day, char* buf, size_t bufSize);

// Removes checked-off tasks that are finished business: done before `today`,
// or the oldest undated ones past MAX_UNDATED_DONE. Each removed task is
// appended to `archive` as one line "YYYY-MM-DD text" (or "---------- text").
// Returns how many were removed.
int archiveDone(std::vector<Task>& tasks, Day today, std::string& archive);

// The server's answer to a sync (leo/reader.py build_reply):
//   leo-sync 1
//   rev 43
//   time 1794830400
//   note midterm wednesday. one problem tonight.
//   tasks 2
//   - [ ] MATH 2010 Midterm 2 @2026-11-18 ^k3f9q2
//   - [ ] Text Carlos * ^p0d2ms
//   end
struct SyncReply {
  uint32_t rev = 0;
  // Server clock, Unix seconds.
  int64_t time = 0;
  std::string note;
  std::vector<Task> tasks;
};

// False, leaving `out` unspecified, unless the reply is complete: the right
// first line, a revision, exactly the announced number of task lines, and the
// closing "end". A reply cut short in transit never passes.
bool parseSyncReply(const std::string& reply, SyncReply& out);

// One day of a week tracker (Sunday to Saturday), for a habit: a part of the
// routine, or the gym.
enum class DayMark : uint8_t {
  Off,       // the habit is not set for that day of the week
  Future,    // later this week
  Open,      // a past day it was not met
  Today,     // today, not met yet
  Met,       // a past day it was met
  TodayMet,  // today, met
};

// The Sunday that starts the week `day` is in.
Day weekStart(Day day);

// A habit counts as met for a day at four fifths done: 9 of 11, 4 of 5.
bool meetsShare(int done, int total);

// Check off or reopen. Checking off records `today` (which may be NO_DATE).
void setDone(Task& task, bool done, Day today);

}  // namespace leo
