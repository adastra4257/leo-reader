#include "LeoRoutine.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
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

std::string lowered(const std::string& text) {
  std::string out = text;
  for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return out;
}

bool hasUnticked(const RoutinePart& part, const Day today) {
  for (const RoutineItem& item : part.items) {
    if (appliesOn(item, today) && !item.done) return true;
  }
  return false;
}

}  // namespace

std::string extractRoutineBlock(const std::string& text) {
  const std::vector<std::string> lines = splitLines(text);
  for (size_t first = 0; first < lines.size(); ++first) {
    if (lines[first] != "routine 1") continue;
    std::string block;
    for (size_t i = first; i < lines.size(); ++i) {
      block += lines[i];
      block += '\n';
      if (lines[i] == "endroutine") return block;
    }
    return std::string();
  }
  return std::string();
}

bool parseRoutine(const std::string& text, Routine& out) {
  out = Routine{};
  const std::string block = extractRoutineBlock(text);
  if (block.empty()) return false;
  const std::vector<std::string> lines = splitLines(block);
  if (lines.size() < 3 || lines[1].compare(0, 4, "day ") != 0) return false;
  out.day = parseIsoDate(lines[1].c_str() + 4, lines[1].size() - 4);

  for (size_t i = 2; i + 1 < lines.size(); ++i) {
    const std::string& line = lines[i];
    if (line.compare(0, 5, "part ") == 0) {
      const std::string name = sanitizeText(line.substr(5));
      if (name.empty() || out.parts.size() >= MAX_ROUTINE_PARTS) return false;
      out.parts.push_back(RoutinePart{name, {}});
      continue;
    }
    if (line.compare(0, 4, "met ") == 0 || line == "met") {
      // "met 2026-11-15 2026-11-14": dates that cannot be read are skipped.
      if (out.parts.empty()) return false;
      for (size_t start = 4; start + 10 <= line.size(); start += 11) {
        const Day day = parseIsoDate(line.c_str() + start, 10);
        if (day != NO_DATE) out.parts.back().met.push_back(day);
      }
      continue;
    }
    // "- <mask> <x|o> <name>"
    if (line.compare(0, 2, "- ") != 0 || out.parts.empty()) return false;
    size_t pos = 2;
    int mask = 0;
    int digits = 0;
    while (pos < line.size() && line[pos] >= '0' && line[pos] <= '9' && digits < 3) {
      mask = mask * 10 + (line[pos] - '0');
      ++pos;
      ++digits;
    }
    if (digits == 0 || mask <= 0 || mask > EVERY_DAY) return false;
    if (pos + 3 > line.size() || line[pos] != ' ' || (line[pos + 1] != 'x' && line[pos + 1] != 'o') ||
        line[pos + 2] != ' ') {
      return false;
    }
    RoutineItem item;
    item.days = static_cast<uint8_t>(mask);
    item.done = line[pos + 1] == 'x';
    item.name = sanitizeText(line.substr(pos + 3));
    RoutinePart& part = out.parts.back();
    if (item.name.empty() || part.items.size() >= MAX_ROUTINE_ITEMS) return false;
    part.items.push_back(std::move(item));
  }
  for (const RoutinePart& part : out.parts) {
    if (part.items.empty()) return false;
  }
  return true;
}

std::string serializeRoutine(const Routine& routine) {
  char date[11] = "-";
  if (routine.day != NO_DATE) formatIsoDate(routine.day, date, sizeof(date));
  std::string text = "routine 1\nday ";
  text += date;
  text += '\n';
  for (const RoutinePart& part : routine.parts) {
    text += "part ";
    text += part.name;
    text += '\n';
    if (!part.met.empty()) {
      text += "met";
      for (const Day day : part.met) {
        char met[11];
        formatIsoDate(day, met, sizeof(met));
        text += ' ';
        text += met;
      }
      text += '\n';
    }
    for (const RoutineItem& item : part.items) {
      char head[12];
      snprintf(head, sizeof(head), "- %u %c ", static_cast<unsigned>(item.days), item.done ? 'x' : 'o');
      text += head;
      text += item.name;
      text += '\n';
    }
  }
  text += "endroutine\n";
  return text;
}

bool appliesOn(const RoutineItem& item, const Day today) {
  if (today == NO_DATE) return true;
  return (item.days >> weekdayOf(today)) & 1;
}

std::vector<int> itemsToday(const RoutinePart& part, const Day today) {
  std::vector<int> out;
  for (size_t i = 0; i < part.items.size(); ++i) {
    if (appliesOn(part.items[i], today)) out.push_back(static_cast<int>(i));
  }
  return out;
}

std::vector<int> partsToday(const Routine& routine, const Day today) {
  std::vector<int> out;
  for (size_t i = 0; i < routine.parts.size(); ++i) {
    if (!itemsToday(routine.parts[i], today).empty()) out.push_back(static_cast<int>(i));
  }
  return out;
}

std::string routineLogLines(const Routine& routine) {
  char date[11] = "-";
  if (routine.day != NO_DATE) formatIsoDate(routine.day, date, sizeof(date));
  std::string out;
  for (const RoutinePart& part : routine.parts) {
    std::string done;
    for (const RoutineItem& item : part.items) {
      if (!item.done) continue;
      if (!done.empty()) done += "; ";
      done += item.name;
    }
    if (done.empty()) continue;
    out += date;
    out += " | ";
    out += part.name;
    out += " | ";
    out += done;
    out += '\n';
  }
  return out;
}

std::string rollOver(Routine& routine, const Day today) {
  if (today == NO_DATE || routine.day == today) return std::string();
  // Ticks with no known day cannot be filed under one; they are dropped with
  // the rest when the day becomes known.
  const std::string log = routine.day == NO_DATE ? std::string() : routineLogLines(routine);
  for (RoutinePart& part : routine.parts) {
    // Remember whether the day just ended was met, for the week tracker, and
    // forget days too old to show.
    if (routine.day != NO_DATE && partMetNow(part, routine.day) &&
        std::find(part.met.begin(), part.met.end(), routine.day) == part.met.end()) {
      part.met.push_back(routine.day);
    }
    part.met.erase(std::remove_if(part.met.begin(), part.met.end(),
                                  [today](const Day day) { return day < today - MET_DAYS_KEPT || day >= today; }),
                   part.met.end());
    for (RoutineItem& item : part.items) item.done = false;
  }
  routine.day = today;
  return log;
}

void mergeTicks(Routine& fresh, const Routine& local) {
  if (fresh.day != local.day) return;
  for (RoutinePart& part : fresh.parts) {
    for (const RoutinePart& old : local.parts) {
      if (lowered(old.name) != lowered(part.name)) continue;
      for (RoutineItem& item : part.items) {
        for (const RoutineItem& before : old.items) {
          if (before.done && lowered(before.name) == lowered(item.name)) item.done = true;
        }
      }
    }
  }
}

bool partMetNow(const RoutinePart& part, const Day day) {
  int total = 0;
  int done = 0;
  for (const RoutineItem& item : part.items) {
    if (!appliesOn(item, day)) continue;
    ++total;
    done += item.done ? 1 : 0;
  }
  return meetsShare(done, total);
}

void routineWeek(const RoutinePart& part, const Day today, DayMark out[7]) {
  for (int i = 0; i < 7; ++i) out[i] = DayMark::Future;
  if (today == NO_DATE) return;
  const Day start = weekStart(today);
  for (int i = 0; i < 7; ++i) {
    const Day day = start + i;
    bool applies = false;
    for (const RoutineItem& item : part.items) applies = applies || ((item.days >> i) & 1);
    if (!applies) {
      out[i] = DayMark::Off;
    } else if (day > today) {
      out[i] = DayMark::Future;
    } else if (day == today) {
      out[i] = partMetNow(part, today) ? DayMark::TodayMet : DayMark::Today;
    } else {
      out[i] = std::find(part.met.begin(), part.met.end(), day) != part.met.end() ? DayMark::Met : DayMark::Open;
    }
  }
}

int partForNow(const Routine& routine, const Day today, const int hour) {
  if (hour >= 0) {
    for (size_t i = 0; i < routine.parts.size(); ++i) {
      const std::string name = lowered(routine.parts[i].name);
      const bool morning = name.find("morning") != std::string::npos || name.find("wake") != std::string::npos;
      const bool night = name.find("night") != std::string::npos || name.find("evening") != std::string::npos ||
                         name.find("bed") != std::string::npos;
      const bool fits =
          (morning && hour < 12) || (night && hour >= 18) || (!morning && !night && hour >= 12 && hour < 18);
      if (fits && hasUnticked(routine.parts[i], today)) return static_cast<int>(i);
    }
    return -1;
  }
  for (size_t i = 0; i < routine.parts.size(); ++i) {
    if (hasUnticked(routine.parts[i], today)) return static_cast<int>(i);
  }
  return -1;
}

}  // namespace leo
