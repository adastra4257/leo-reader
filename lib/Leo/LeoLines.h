#pragma once
// Reading a sync reply line by line where it lies. A reply can be half of the
// free memory, so the blocks in it are found as positions, not as copies.
#include <cstddef>
#include <cstring>
#include <string>

namespace leo {

// Where a block, or one file in it, sits in the reply.
struct Span {
  size_t at = 0;
  size_t size = 0;
};

// The line at `pos`, without its ending; moves `pos` past it. False at the end.
inline bool nextLine(const std::string& text, size_t& pos, Span& line) {
  if (pos >= text.size()) return false;
  line.at = pos;
  size_t eol = text.find('\n', pos);
  pos = eol == std::string::npos ? text.size() : eol + 1;
  if (eol == std::string::npos) eol = text.size();
  if (eol > line.at && text[eol - 1] == '\r') --eol;
  line.size = eol - line.at;
  return true;
}

inline bool startsWith(const std::string& text, const Span& line, const char* prefix) {
  const size_t size = strlen(prefix);
  return line.size >= size && text.compare(line.at, size, prefix) == 0;
}

inline bool isLine(const std::string& text, const Span& line, const char* whole) {
  return line.size == strlen(whole) && startsWith(text, line, whole);
}

// The number written at text[at, end), of one to four digits.
inline bool shortNumber(const std::string& text, size_t at, const size_t end, size_t& value) {
  if (at >= end || end - at > 4) return false;
  value = 0;
  for (; at < end; ++at) {
    if (text[at] < '0' || text[at] > '9') return false;
    value = value * 10 + static_cast<size_t>(text[at] - '0');
  }
  return true;
}

// Moves `pos` past `count` lines. False when there are fewer.
inline bool skipLines(const std::string& text, size_t& pos, size_t count) {
  Span line;
  for (; count > 0; --count) {
    if (!nextLine(text, pos, line)) return false;
  }
  return true;
}

}  // namespace leo
