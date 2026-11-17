#pragma once

#include <string>
#include <vector>

#include "LeoTodo.h"

// The training side of Leo on the reader: the program Leo's server sends, the
// session in progress, and the record of finished sessions waiting for a sync.
// Pure C++, like LeoTodo. The server's half is leo/train.py.
//
// The program as sent after the list in a sync reply, and as kept on the card:
//   train 1
//   next 1                     index of the next session in the rotation
//   week 2                     sessions done this week
//   goal 4
//   gymdays 62                 days of the week the gym is on (bit 0 = Sunday)
//   days 2026-11-13 2026-11-16 recent days a session was done (optional)
//   session Upper A
//   - Chest press | 3 x 8-12 | 88 lb
//   endtrain
namespace leo {

constexpr size_t MAX_SESSIONS = 8;
constexpr size_t MAX_EXERCISES = 12;

struct Exercise {
  std::string name;
  std::string target;
  std::string load;
};

struct Session {
  std::string name;
  std::vector<Exercise> exercises;
};

struct Program {
  std::vector<Session> sessions;
  int next = 0;
  int week = 0;
  int goal = 0;
  // Days of the week training is planned for (bit 0 = Sunday).
  uint8_t gymDays = 0x7F;
  // Recent days a session was done.
  std::vector<Day> days;
};

// The week tracker for training: Sunday to Saturday of the week `today` is in.
void trainWeek(const Program& program, Day today, DayMark out[7]);

// The day at the start of a log line ("2026-11-16 | Upper A | ..."), or NO_DATE.
Day logLineDay(const std::string& line);

// The "train 1" ... "endtrain" lines inside `text`, or empty when there is no
// complete block.
std::string extractProgramBlock(const std::string& text);

// False unless `text` holds a complete block. `next` is brought into range.
bool parseProgram(const std::string& text, Program& out);

// The session in progress: which one, the day it was started, what has been
// done, and loads changed on the reader (empty = the program's load).
struct Progress {
  int session = -1;
  Day day = NO_DATE;
  std::vector<bool> done;
  std::vector<std::string> loads;

  int doneCount() const;
};

// Kept in /leo/train-state.txt.
std::string serializeProgress(const Progress& progress);
// False, giving a fresh Progress for `session`, when the text is missing, is
// for another session, or does not fit its exercises.
bool parseProgress(const std::string& text, int session, size_t exerciseCount, Progress& out);

// One finished session, as the server reads it:
//   2026-11-16 | Upper A | Chest press=88 lb; Lat pulldown
// Only exercises marked done are listed. The day is "-" when the clock was
// never set; the server then uses the day of the sync.
std::string logLine(const Session& session, const Progress& progress);

// Number of sessions recorded in the log text.
int countLogLines(const std::string& log);

// "88 lb" + 5 -> "93 lb"; "33 lb/arm" + 5 -> "38 lb/arm"; "" + 5 -> "5 lb".
// Never below zero. A load with no number in it is returned unchanged.
std::string adjustLoad(const std::string& load, int delta);

// The load to show for an exercise: the one changed on the reader, else the
// program's.
const std::string& effectiveLoad(const Session& session, const Progress& progress, size_t exercise);

}  // namespace leo
