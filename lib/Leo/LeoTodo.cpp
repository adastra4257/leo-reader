#include "LeoTodo.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>

#include "LeoLines.h"

namespace leo {

namespace {

const char* const WEEKDAY_SHORT[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
const char* const MONTH_SHORT[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                     "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

bool isSpace(const char c) { return c == ' ' || c == '\t'; }

void trimInPlace(std::string& s) {
  size_t end = s.size();
  while (end > 0 && (isSpace(s[end - 1]) || s[end - 1] == '\r' || s[end - 1] == '\n')) --end;
  size_t start = 0;
  while (start < end && isSpace(s[start])) ++start;
  s = s.substr(start, end - start);
}

std::string lowered(const std::string& s) {
  std::string out = s;
  for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return out;
}

// Reads 1..maxDigits decimal digits at s[pos]; advances pos. Returns -1 if none.
int readNumber(const std::string& s, size_t& pos, const int maxDigits) {
  int value = 0;
  int digits = 0;
  while (pos < s.size() && digits < maxDigits && s[pos] >= '0' && s[pos] <= '9') {
    value = value * 10 + (s[pos] - '0');
    ++pos;
    ++digits;
  }
  return digits == 0 ? -1 : value;
}

// Splits off the last space-separated token. Returns false when the string
// has no space (a single word is the task text, never a marker).
bool lastToken(const std::string& s, size_t& tokenStart) {
  const size_t space = s.find_last_of(' ');
  if (space == std::string::npos || space + 1 >= s.size()) return false;
  tokenStart = space + 1;
  return true;
}

// 1 to MAX_ID_CHARS of [a-z0-9].
bool isTaskId(const char* text, const size_t length) {
  if (length == 0 || length > MAX_ID_CHARS) return false;
  for (size_t i = 0; i < length; ++i) {
    const char c = text[i];
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))) return false;
  }
  return true;
}

void dropLastToken(std::string& s, const size_t tokenStart) {
  s.erase(tokenStart);
  trimInPlace(s);
}

// "# rev N" with up to nine digits.
bool parseRevLine(const std::string& line, uint32_t& rev) {
  std::string s = line;
  trimInPlace(s);
  if (s.empty() || s[0] != '#') return false;
  size_t pos = 1;
  while (pos < s.size() && isSpace(s[pos])) ++pos;
  if (s.compare(pos, 3, "rev") != 0) return false;
  pos += 3;
  if (pos >= s.size() || !isSpace(s[pos])) return false;
  while (pos < s.size() && isSpace(s[pos])) ++pos;
  const int value = readNumber(s, pos, 9);
  if (value < 0 || pos != s.size()) return false;
  rev = static_cast<uint32_t>(value);
  return true;
}

}  // namespace

Day daysFromCivil(int year, const int month, const int day) {
  year -= month <= 2;
  const int era = (year >= 0 ? year : year - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(year - era * 400);
  const unsigned doy =
      (153u * static_cast<unsigned>(month + (month > 2 ? -3 : 9)) + 2u) / 5u + static_cast<unsigned>(day) - 1u;
  const unsigned doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
  return static_cast<Day>(era * 146097 + static_cast<int>(doe) - 719468);
}

void civilFromDays(Day days, int& year, int& month, int& day) {
  days += 719468;
  const int era = (days >= 0 ? days : days - 146096) / 146097;
  const unsigned doe = static_cast<unsigned>(days - era * 146097);
  const unsigned yoe = (doe - doe / 1460u + doe / 36524u - doe / 146096u) / 365u;
  const unsigned doy = doe - (365u * yoe + yoe / 4u - yoe / 100u);
  const unsigned mp = (5u * doy + 2u) / 153u;
  day = static_cast<int>(doy - (153u * mp + 2u) / 5u + 1u);
  month = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
  year = static_cast<int>(yoe) + era * 400 + (month <= 2 ? 1 : 0);
}

int weekdayOf(const Day days) {
  // 1970-01-01 was a Thursday.
  const int w = static_cast<int>((static_cast<int64_t>(days) + 4) % 7);
  return w < 0 ? w + 7 : w;
}

bool isValidCivil(const int year, const int month, const int day) {
  if (year < 2000 || year > 2099 || month < 1 || month > 12 || day < 1) return false;
  static const int DAYS[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
  return day <= DAYS[month - 1] + (month == 2 && leap ? 1 : 0);
}

Day parseIsoDate(const char* text, const size_t length) {
  if (length != 10 || text[4] != '-' || text[7] != '-') return NO_DATE;
  for (const int i : {0, 1, 2, 3, 5, 6, 8, 9}) {
    if (text[i] < '0' || text[i] > '9') return NO_DATE;
  }
  const int year = (text[0] - '0') * 1000 + (text[1] - '0') * 100 + (text[2] - '0') * 10 + (text[3] - '0');
  const int month = (text[5] - '0') * 10 + (text[6] - '0');
  const int day = (text[8] - '0') * 10 + (text[9] - '0');
  return isValidCivil(year, month, day) ? daysFromCivil(year, month, day) : NO_DATE;
}

void formatIsoDate(const Day day, char* buf, const size_t bufSize) {
  if (bufSize == 0) return;
  if (day == NO_DATE) {
    buf[0] = '\0';
    return;
  }
  int y;
  int m;
  int d;
  civilFromDays(day, y, m, d);
  snprintf(buf, bufSize, "%04d-%02d-%02d", y, m, d);
}

Day parseLooseDate(const std::string& text, const Day today) {
  std::string s = lowered(text);
  trimInPlace(s);
  if (s.empty()) return NO_DATE;

  const Day iso = parseIsoDate(s.c_str(), s.size());
  if (iso != NO_DATE) return iso;
  if (today == NO_DATE) return NO_DATE;

  if (s == "today" || s == "tod") return today;
  if (s == "tomorrow" || s == "tmrw" || s == "tom") return today + 1;

  // Weekday name, three letters or more: the next such day after today.
  if (s.size() >= 3 && std::isalpha(static_cast<unsigned char>(s[0]))) {
    static const char* const NAMES[7] = {"sunday", "monday", "tuesday", "wednesday", "thursday", "friday", "saturday"};
    for (int w = 0; w < 7; ++w) {
      if (s.size() <= strlen(NAMES[w]) && strncmp(NAMES[w], s.c_str(), s.size()) == 0) {
        int ahead = (w - weekdayOf(today) + 7) % 7;
        if (ahead == 0) ahead = 7;
        return today + ahead;
      }
    }
    return NO_DATE;
  }

  // MM-DD or M/D: the year is whichever puts the date nearest ahead of today,
  // allowing a month of slack so a just-passed date stays in this year.
  size_t pos = 0;
  const int month = readNumber(s, pos, 2);
  if (month < 0 || pos >= s.size() || (s[pos] != '-' && s[pos] != '/')) return NO_DATE;
  ++pos;
  const int day = readNumber(s, pos, 2);
  if (day < 0 || pos != s.size()) return NO_DATE;

  int ty;
  int tm;
  int td;
  civilFromDays(today, ty, tm, td);
  if (!isValidCivil(ty, month, day)) {
    // Feb 29 typed in a non-leap year can only mean the next leap year.
    return isValidCivil(ty + 1, month, day) ? daysFromCivil(ty + 1, month, day) : NO_DATE;
  }
  const Day thisYear = daysFromCivil(ty, month, day);
  if (thisYear >= today - 30) return thisYear;
  return isValidCivil(ty + 1, month, day) ? daysFromCivil(ty + 1, month, day) : thisYear;
}

std::string sanitizeText(const std::string& text) {
  std::string out;
  out.reserve(std::min(text.size(), MAX_TEXT_BYTES));
  bool lastWasSpace = true;  // also trims leading spaces
  for (const char c : text) {
    const auto u = static_cast<unsigned char>(c);
    const bool space = u <= 0x20 || u == 0x7F;
    if (space) {
      if (!lastWasSpace) out.push_back(' ');
      lastWasSpace = true;
    } else {
      out.push_back(c);
      lastWasSpace = false;
    }
  }
  while (!out.empty() && out.back() == ' ') out.pop_back();
  if (out.size() > MAX_TEXT_BYTES) {
    size_t cut = MAX_TEXT_BYTES;
    // Step back off UTF-8 continuation bytes so no character is split.
    while (cut > 0 && (static_cast<unsigned char>(out[cut]) & 0xC0) == 0x80) --cut;
    out.erase(cut);
    while (!out.empty() && out.back() == ' ') out.pop_back();
  }
  return out;
}

bool parseLine(const std::string& line, Task& out) {
  std::string s = line;
  trimInPlace(s);
  if (s.empty() || s[0] == '#') return false;

  Task task;
  // Optional "- [ ] " / "- [x] " / "- " / "* " prefix.
  if (s.size() >= 2 && (s[0] == '-' || s[0] == '*') && s[1] == ' ') {
    s.erase(0, 2);
    trimInPlace(s);
  }
  if (s.size() >= 3 && s[0] == '[' && s[2] == ']' && (s[1] == ' ' || s[1] == 'x' || s[1] == 'X' || s[1] == '-')) {
    task.done = s[1] == 'x' || s[1] == 'X';
    task.deleted = s[1] == '-';
    s.erase(0, 3);
    trimInPlace(s);
  }

  // Markers are read from the end, in any order, each at most once.
  bool sawDue = false;
  bool sawDone = false;
  size_t tokenStart = 0;
  while (lastToken(s, tokenStart)) {
    const char* token = s.c_str() + tokenStart;
    const size_t tokenLen = s.size() - tokenStart;
    if (tokenLen == 1 && token[0] == '*' && !task.pinned) {
      task.pinned = true;
    } else if (tokenLen == 1 && token[0] == '>' && !task.lead) {
      task.lead = true;
    } else if (token[0] == '^' && task.id.empty() && isTaskId(token + 1, tokenLen - 1)) {
      task.id.assign(token + 1, tokenLen - 1);
    } else if (tokenLen == 11 && token[0] == '@' && !sawDue && parseIsoDate(token + 1, 10) != NO_DATE) {
      task.due = parseIsoDate(token + 1, 10);
      sawDue = true;
    } else if (tokenLen == 11 && token[0] == '=' && !sawDone && parseIsoDate(token + 1, 10) != NO_DATE) {
      task.doneOn = parseIsoDate(token + 1, 10);
      sawDone = true;
    } else {
      break;
    }
    dropLastToken(s, tokenStart);
  }

  task.text = sanitizeText(s);
  if (task.text.empty()) return false;
  if (!task.done) task.doneOn = NO_DATE;
  out = std::move(task);
  return true;
}

std::string formatLine(const Task& task) {
  std::string line = task.deleted ? "- [-] " : task.done ? "- [x] " : "- [ ] ";
  line += task.text;
  char date[11];
  if (task.due != NO_DATE) {
    formatIsoDate(task.due, date, sizeof(date));
    line += " @";
    line += date;
  }
  if (task.pinned) line += " *";
  if (task.lead) line += " >";
  if (task.done && task.doneOn != NO_DATE) {
    formatIsoDate(task.doneOn, date, sizeof(date));
    line += " =";
    line += date;
  }
  if (!task.id.empty()) {
    line += " ^";
    line += task.id;
  }
  return line;
}

bool parseFile(const std::string& content, std::vector<Task>& out, uint32_t* rev) {
  out.clear();
  if (rev) *rev = 0;
  size_t pos = 0;
  while (pos < content.size()) {
    size_t eol = content.find('\n', pos);
    if (eol == std::string::npos) eol = content.size();
    const std::string line = content.substr(pos, eol - pos);
    uint32_t lineRev = 0;
    Task task;
    if (parseRevLine(line, lineRev)) {
      if (rev) *rev = lineRev;
    } else if (parseLine(line, task)) {
      if (out.size() >= MAX_TASKS) return false;
      out.push_back(std::move(task));
    }
    pos = eol + 1;
  }
  return true;
}

std::string serializeFile(const std::vector<Task>& tasks, const uint32_t rev) {
  std::string content = "# Leo to-do list. One task per line: - [ ] text @YYYY-MM-DD\n";
  if (rev != 0) {
    char line[24];
    snprintf(line, sizeof(line), "# rev %u\n", static_cast<unsigned>(rev));
    content += line;
  }
  // The right size at once: growing by doubling can take twice the list.
  size_t size = content.size();
  for (const Task& task : tasks) size += formatLine(task).size() + 1;
  content.reserve(size);
  for (const Task& task : tasks) {
    content += formatLine(task);
    content += '\n';
  }
  return content;
}

bool parseQuickAdd(const std::string& input, const Day today, Task& out) {
  std::string s = sanitizeText(input);
  Task task;
  bool sawDue = false;

  while (!s.empty()) {
    // "!" or "*" glued to the end, or standing alone, pins the task.
    if (!task.pinned && (s.back() == '!' || s.back() == '*') &&
        (s.size() == 1 || s[s.size() - 2] == ' ' || s.back() == '!')) {
      task.pinned = true;
      s.pop_back();
      trimInPlace(s);
      continue;
    }
    size_t tokenStart = 0;
    if (!sawDue && lastToken(s, tokenStart) && s[tokenStart] == '@') {
      const Day due = parseLooseDate(s.substr(tokenStart + 1), today);
      if (due != NO_DATE) {
        task.due = due;
        sawDue = true;
        dropLastToken(s, tokenStart);
        continue;
      }
    }
    break;
  }

  task.text = sanitizeText(s);
  if (task.text.empty()) return false;
  out = std::move(task);
  return true;
}

bool parseInboxLine(const std::string& line, const Day today, Task& out) {
  std::string s = line;
  trimInPlace(s);
  if (s.empty() || s[0] == '#') return false;
  if (s.size() >= 2 && (s[0] == '-' || s[0] == '*') && s[1] == ' ') {
    s.erase(0, 2);
    trimInPlace(s);
  }
  if (s.size() >= 3 && s[0] == '[' && s[2] == ']' && (s[1] == ' ' || s[1] == 'x' || s[1] == 'X')) {
    s.erase(0, 3);
  }
  return parseQuickAdd(s, today, out);
}

int mergeTasks(std::vector<Task>& tasks, const std::vector<Task>& incoming) {
  int added = 0;
  for (const Task& candidate : incoming) {
    if (candidate.text.empty()) continue;
    if (tasks.size() >= MAX_TASKS) break;
    const std::string key = lowered(candidate.text);
    const bool known = std::any_of(tasks.begin(), tasks.end(),
                                   [&](const Task& t) { return t.due == candidate.due && lowered(t.text) == key; });
    if (known) continue;
    tasks.push_back(candidate);
    ++added;
  }
  return added;
}

void buildView(const std::vector<Task>& tasks, const Day today, View& view) {
  view.order.clear();
  view.order.reserve(tasks.size());
  std::vector<uint16_t> todayRows;
  std::vector<uint16_t> laterRows;
  std::vector<uint16_t> doneRows;

  // Only the first open task marked as the lead counts.
  int leadIndex = -1;
  for (size_t i = 0; i < tasks.size(); ++i) {
    if (tasks[i].lead && !tasks[i].done && !tasks[i].deleted) {
      leadIndex = static_cast<int>(i);
      break;
    }
  }

  for (size_t i = 0; i < tasks.size(); ++i) {
    const Task& t = tasks[i];
    const auto index = static_cast<uint16_t>(i);
    if (t.deleted) continue;
    if (t.done) {
      doneRows.push_back(index);
    } else if (static_cast<int>(i) == leadIndex || t.pinned ||
               (today != NO_DATE && t.due != NO_DATE && t.due <= today + TODAY_WINDOW_DAYS)) {
      todayRows.push_back(index);
    } else {
      laterRows.push_back(index);
    }
  }

  // Today: by due date, an undated (pinned) task counting as due today. On
  // the same day a task with a real deadline comes before one that was only
  // put there by hand; after that, file order.
  const auto todayKey = [&](const uint16_t i) {
    const Task& t = tasks[i];
    if (t.due != NO_DATE) return t.due;
    return today != NO_DATE ? today : NO_DATE;
  };
  std::stable_sort(todayRows.begin(), todayRows.end(), [&](const uint16_t a, const uint16_t b) {
    if ((a == leadIndex) != (b == leadIndex)) return a == leadIndex;
    const Day ka = todayKey(a);
    const Day kb = todayKey(b);
    if (ka != kb) {
      // With no clock, undated pinned tasks lead and dated ones follow by date.
      if (ka == NO_DATE) return true;
      if (kb == NO_DATE) return false;
      return ka < kb;
    }
    return tasks[a].due != NO_DATE && tasks[b].due == NO_DATE;
  });

  // Later: dated tasks by date, then undated ones in file order.
  std::stable_sort(laterRows.begin(), laterRows.end(), [&](const uint16_t a, const uint16_t b) {
    const Day da = tasks[a].due;
    const Day db = tasks[b].due;
    if (da == db) return false;
    if (da == NO_DATE) return false;
    if (db == NO_DATE) return true;
    return da < db;
  });

  // Past seven, Today's overflow leads Later.
  if (todayRows.size() > static_cast<size_t>(MAX_TODAY)) {
    laterRows.insert(laterRows.begin(), todayRows.begin() + MAX_TODAY, todayRows.end());
    todayRows.resize(MAX_TODAY);
  }

  view.todayCount = static_cast<uint16_t>(todayRows.size());
  view.laterCount = static_cast<uint16_t>(laterRows.size());
  view.doneCount = static_cast<uint16_t>(doneRows.size());
  view.order.insert(view.order.end(), todayRows.begin(), todayRows.end());
  view.order.insert(view.order.end(), laterRows.begin(), laterRows.end());
  view.order.insert(view.order.end(), doneRows.begin(), doneRows.end());
}

Section sectionOfRow(const View& view, const int row) {
  const int open = view.openCount();
  if (row >= open) return Section::Done;
  if (row == 0) return Section::FirstMove;
  return row < view.todayCount ? Section::Today : Section::Later;
}

bool rowStartsSection(const View& view, const int row) {
  if (row < 0 || row >= static_cast<int>(view.order.size())) return false;
  if (row == 0) return true;
  return sectionOfRow(view, row) != sectionOfRow(view, row - 1);
}

const char* sectionName(const Section section) {
  switch (section) {
    case Section::FirstMove:
      return "First move";
    case Section::Today:
      return "Today";
    case Section::Later:
      return "Later";
    case Section::Done:
      return "Done";
  }
  return "";
}

void formatDueLabel(const Day due, const Day today, char* buf, const size_t bufSize) {
  if (bufSize == 0) return;
  buf[0] = '\0';
  if (due == NO_DATE) return;
  int y;
  int m;
  int d;
  civilFromDays(due, y, m, d);
  if (today == NO_DATE || due < today) {
    snprintf(buf, bufSize, "%02d-%02d", m, d);
    return;
  }
  const int ahead = static_cast<int>(due - today);
  if (ahead == 0) {
    snprintf(buf, bufSize, "today");
  } else if (ahead == 1) {
    snprintf(buf, bufSize, "tomorrow");
  } else if (ahead < 7) {
    snprintf(buf, bufSize, "%s %dd", WEEKDAY_SHORT[weekdayOf(due)], ahead);
  } else {
    snprintf(buf, bufSize, "%02d-%02d %dd", m, d, ahead);
  }
}

void formatLongDate(const Day day, char* buf, const size_t bufSize) {
  if (bufSize == 0) return;
  buf[0] = '\0';
  if (day == NO_DATE) return;
  int y;
  int m;
  int d;
  civilFromDays(day, y, m, d);
  snprintf(buf, bufSize, "%s %s %d", WEEKDAY_SHORT[weekdayOf(day)], MONTH_SHORT[m - 1], d);
}

int archiveDone(std::vector<Task>& tasks, const Day today, std::string& archive) {
  int undatedDone = 0;
  for (const Task& t : tasks) {
    if (t.done && t.doneOn == NO_DATE) ++undatedDone;
  }
  int undatedToDrop = std::max(0, undatedDone - MAX_UNDATED_DONE);

  int removed = 0;
  std::vector<Task> kept;
  kept.reserve(tasks.size());
  for (Task& t : tasks) {
    bool drop = false;
    if (t.done) {
      if (t.doneOn != NO_DATE) {
        drop = today != NO_DATE && t.doneOn < today;
      } else if (undatedToDrop > 0) {
        drop = true;
        --undatedToDrop;
      }
    }
    if (!drop) {
      kept.push_back(std::move(t));
      continue;
    }
    char date[11] = "----------";
    if (t.doneOn != NO_DATE) formatIsoDate(t.doneOn, date, sizeof(date));
    archive += date;
    archive += ' ';
    archive += t.text;
    archive += '\n';
    ++removed;
  }
  // Every kept task was moved into `kept`, so it always replaces the list.
  tasks = std::move(kept);
  return removed;
}

bool parseSyncReply(const std::string& reply, SyncReply& out) {
  out = SyncReply{};
  // One line at a time: the reply is held whole already, and only the list at
  // its head is read here.
  size_t pos = 0;
  std::string line;
  const auto next = [&] {
    Span at;
    if (!nextLine(reply, pos, at)) return false;
    line.assign(reply, at.at, at.size);
    return true;
  };
  // "name value" with a decimal value that fits the given number of digits.
  const auto number = [&](const char* name, const int maxDigits, long long& value) {
    const size_t nameLen = strlen(name);
    if (!next() || line.compare(0, nameLen, name) != 0 || line.size() <= nameLen + 1 || line[nameLen] != ' ') {
      return false;
    }
    value = 0;
    int digits = 0;
    for (size_t i = nameLen + 1; i < line.size(); ++i, ++digits) {
      if (line[i] < '0' || line[i] > '9' || digits >= maxDigits) return false;
      value = value * 10 + (line[i] - '0');
    }
    return digits > 0;
  };

  long long rev = 0;
  long long time = 0;
  long long count = 0;
  if (!next() || line != "leo-sync 1") return false;
  if (!number("rev", 9, rev) || rev == 0) return false;
  if (!number("time", 12, time)) return false;
  if (!next() || (line != "note" && line.compare(0, 5, "note ") != 0)) return false;
  std::string note = line.size() > 5 ? sanitizeText(line.substr(5)) : std::string();
  if (!number("tasks", 4, count) || count > static_cast<long long>(MAX_TASKS)) return false;

  std::vector<Task> tasks;
  tasks.reserve(static_cast<size_t>(count));
  for (long long i = 0; i < count; ++i) {
    Task task;
    if (!next() || !parseLine(line, task)) return false;
    tasks.push_back(std::move(task));
  }
  if (!next() || line != "end") return false;

  out.rev = static_cast<uint32_t>(rev);
  out.time = time;
  out.note = std::move(note);
  out.tasks = std::move(tasks);
  return true;
}

Day weekStart(const Day day) { return day == NO_DATE ? NO_DATE : day - weekdayOf(day); }

bool meetsShare(const int done, const int total) { return total > 0 && done * 5 >= total * 4; }

void setDone(Task& task, const bool done, const Day today) {
  task.done = done;
  task.doneOn = done ? today : NO_DATE;
}

}  // namespace leo
