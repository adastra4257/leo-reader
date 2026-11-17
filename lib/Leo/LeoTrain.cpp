#include "LeoTrain.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace leo {

namespace {

std::vector<std::string> splitLines(const std::string& text) {
  std::vector<std::string> lines;
  size_t pos = 0;
  while (pos < text.size()) {
    size_t eol = text.find('\n', pos);
    if (eol == std::string::npos) eol = text.size();
    std::string line = text.substr(pos, eol - pos);
    if (!line.empty() && line.back() == '\r') line.pop_back();
    lines.push_back(std::move(line));
    pos = eol + 1;
  }
  return lines;
}

std::string trimmed(const std::string& text) {
  size_t start = 0;
  size_t end = text.size();
  while (start < end && (text[start] == ' ' || text[start] == '\t')) ++start;
  while (end > start && (text[end - 1] == ' ' || text[end - 1] == '\t')) --end;
  return text.substr(start, end - start);
}

// "name 12" -> 12. False unless the line is exactly that, with 1-4 digits.
bool numberLine(const std::string& line, const char* name, int& value) {
  const size_t nameLen = strlen(name);
  if (line.compare(0, nameLen, name) != 0 || line.size() <= nameLen + 1 || line[nameLen] != ' ') return false;
  value = 0;
  int digits = 0;
  for (size_t i = nameLen + 1; i < line.size(); ++i, ++digits) {
    if (line[i] < '0' || line[i] > '9' || digits >= 4) return false;
    value = value * 10 + (line[i] - '0');
  }
  return digits > 0;
}

}  // namespace

std::string extractProgramBlock(const std::string& text) {
  const std::vector<std::string> lines = splitLines(text);
  for (size_t first = 0; first < lines.size(); ++first) {
    if (lines[first] != "train 1") continue;
    std::string block;
    for (size_t i = first; i < lines.size(); ++i) {
      block += lines[i];
      block += '\n';
      if (lines[i] == "endtrain") return block;
    }
    return std::string();  // started but never closed: cut short
  }
  return std::string();
}

bool parseProgram(const std::string& text, Program& out) {
  out = Program{};
  const std::string block = extractProgramBlock(text);
  if (block.empty()) return false;
  const std::vector<std::string> lines = splitLines(block);
  // "train 1", next, week, goal, sessions..., "endtrain"
  if (lines.size() < 5) return false;
  if (!numberLine(lines[1], "next", out.next) || !numberLine(lines[2], "week", out.week) ||
      !numberLine(lines[3], "goal", out.goal)) {
    return false;
  }
  for (size_t i = 4; i + 1 < lines.size(); ++i) {
    const std::string& line = lines[i];
    int mask = 0;
    if (numberLine(line, "gymdays", mask)) {
      if (mask > 0 && mask <= 0x7F) out.gymDays = static_cast<uint8_t>(mask);
      continue;
    }
    if (line.compare(0, 5, "days ") == 0 || line == "days") {
      for (size_t start = 5; start + 10 <= line.size(); start += 11) {
        const Day day = parseIsoDate(line.c_str() + start, 10);
        if (day != NO_DATE) out.days.push_back(day);
      }
      continue;
    }
    if (line.compare(0, 8, "session ") == 0) {
      const std::string name = sanitizeText(line.substr(8));
      if (name.empty() || out.sessions.size() >= MAX_SESSIONS) return false;
      out.sessions.push_back(Session{name, {}});
    } else if (line.compare(0, 2, "- ") == 0) {
      if (out.sessions.empty()) return false;
      Session& session = out.sessions.back();
      if (session.exercises.size() >= MAX_EXERCISES) return false;
      const size_t firstBar = line.find('|');
      const size_t secondBar = firstBar == std::string::npos ? std::string::npos : line.find('|', firstBar + 1);
      Exercise exercise;
      exercise.name = sanitizeText(line.substr(2, firstBar == std::string::npos ? std::string::npos : firstBar - 2));
      if (firstBar != std::string::npos) {
        exercise.target = sanitizeText(
            line.substr(firstBar + 1, secondBar == std::string::npos ? std::string::npos : secondBar - firstBar - 1));
      }
      if (secondBar != std::string::npos) exercise.load = sanitizeText(line.substr(secondBar + 1));
      if (exercise.name.empty()) return false;
      session.exercises.push_back(std::move(exercise));
    } else {
      return false;
    }
  }
  for (const Session& session : out.sessions) {
    if (session.exercises.empty()) return false;
  }
  if (out.sessions.empty()) {
    out.next = 0;
  } else {
    out.next %= static_cast<int>(out.sessions.size());
  }
  return true;
}

Day logLineDay(const std::string& line) { return line.size() >= 10 ? parseIsoDate(line.c_str(), 10) : NO_DATE; }

void trainWeek(const Program& program, const Day today, DayMark out[7]) {
  for (int i = 0; i < 7; ++i) out[i] = DayMark::Future;
  if (today == NO_DATE) return;
  const Day start = weekStart(today);
  for (int i = 0; i < 7; ++i) {
    const Day day = start + i;
    const bool done = std::find(program.days.begin(), program.days.end(), day) != program.days.end();
    if (done) {
      // A session on a day off still shows: it happened.
      out[i] = day == today ? DayMark::TodayMet : DayMark::Met;
    } else if (!((program.gymDays >> i) & 1)) {
      out[i] = DayMark::Off;
    } else if (day > today) {
      out[i] = DayMark::Future;
    } else {
      out[i] = day == today ? DayMark::Today : DayMark::Open;
    }
  }
}

int Progress::doneCount() const {
  int count = 0;
  for (const bool flag : done) count += flag ? 1 : 0;
  return count;
}

std::string serializeProgress(const Progress& progress) {
  char line[48];
  snprintf(line, sizeof(line), "session %d\n", progress.session);
  std::string text = line;
  char date[11] = "-";
  if (progress.day != NO_DATE) formatIsoDate(progress.day, date, sizeof(date));
  text += "day ";
  text += date;
  text += '\n';
  for (size_t i = 0; i < progress.done.size(); ++i) {
    text += progress.done[i] ? "x " : "o ";
    if (i < progress.loads.size()) text += progress.loads[i];
    text += '\n';
  }
  return text;
}

bool parseProgress(const std::string& text, const int session, const size_t exerciseCount, Progress& out) {
  out = Progress{};
  out.session = session;
  out.done.assign(exerciseCount, false);
  out.loads.assign(exerciseCount, std::string());

  const std::vector<std::string> lines = splitLines(text);
  int stored = -1;
  if (lines.size() != exerciseCount + 2 || !numberLine(lines[0], "session", stored) || stored != session) {
    return false;
  }
  if (lines[1].compare(0, 4, "day ") != 0) return false;
  Progress parsed = out;
  parsed.day = parseIsoDate(lines[1].c_str() + 4, lines[1].size() - 4);
  for (size_t i = 0; i < exerciseCount; ++i) {
    const std::string& line = lines[i + 2];
    if (line.size() < 2 || (line[0] != 'x' && line[0] != 'o') || line[1] != ' ') return false;
    parsed.done[i] = line[0] == 'x';
    parsed.loads[i] = sanitizeText(line.substr(2));
  }
  out = std::move(parsed);
  return true;
}

const std::string& effectiveLoad(const Session& session, const Progress& progress, const size_t exercise) {
  if (exercise < progress.loads.size() && !progress.loads[exercise].empty()) return progress.loads[exercise];
  return session.exercises[exercise].load;
}

std::string logLine(const Session& session, const Progress& progress) {
  char date[11] = "-";
  if (progress.day != NO_DATE) formatIsoDate(progress.day, date, sizeof(date));
  std::string line = date;
  line += " | ";
  line += session.name;
  line += " | ";
  bool first = true;
  for (size_t i = 0; i < session.exercises.size() && i < progress.done.size(); ++i) {
    if (!progress.done[i]) continue;
    if (!first) line += "; ";
    first = false;
    line += session.exercises[i].name;
    const std::string& load = effectiveLoad(session, progress, i);
    if (!load.empty()) {
      line += '=';
      line += load;
    }
  }
  return line;
}

int countLogLines(const std::string& log) {
  int count = 0;
  for (const std::string& line : splitLines(log)) {
    if (!trimmed(line).empty()) ++count;
  }
  return count;
}

std::string adjustLoad(const std::string& load, const int delta) {
  const std::string text = trimmed(load);
  if (text.empty()) {
    char fresh[16];
    snprintf(fresh, sizeof(fresh), "%d lb", delta > 0 ? delta : 0);
    return fresh;
  }
  size_t digits = 0;
  while (digits < text.size() && text[digits] >= '0' && text[digits] <= '9') ++digits;
  if (digits == 0 || digits > 4) return load;
  int value = atoi(text.substr(0, digits).c_str()) + delta;
  if (value < 0) value = 0;
  char number[16];
  snprintf(number, sizeof(number), "%d", value);
  return std::string(number) + text.substr(digits);
}

}  // namespace leo
