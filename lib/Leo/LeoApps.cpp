#include "LeoApps.h"

#include <cstdlib>
#include <cstring>

#include "LeoTodo.h"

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
  size_t first = 0;
  size_t last = text.size();
  while (first < last && (text[first] == ' ' || text[first] == '\t')) ++first;
  while (last > first && (text[last - 1] == ' ' || text[last - 1] == '\t')) --last;
  return sanitizeText(text.substr(first, last - first));
}

bool startsWith(const std::string& line, const char* prefix) { return line.compare(0, strlen(prefix), prefix) == 0; }

}  // namespace

void parseSheet(const std::string& text, const char* fallbackTitle, AppSheet& out) {
  out = AppSheet{};
  std::string pendingSection;
  for (const std::string& line : splitLines(text)) {
    if (startsWith(line, "## ")) {
      pendingSection = trimmed(line.substr(3));
      continue;
    }
    if (startsWith(line, "# ")) {
      if (out.title.empty()) out.title = trimmed(line.substr(2));
      continue;
    }
    if (startsWith(line, "> ")) {
      if (out.about.empty()) out.about = trimmed(line.substr(2));
      continue;
    }
    if (startsWith(line, "@ ")) {
      if (out.icon.empty()) out.icon = trimmed(line.substr(2));
      continue;
    }
    const std::string body = trimmed(line);
    if (body.empty()) continue;
    const bool indented = line[0] == ' ' || line[0] == '\t';
    if (indented && !out.rows.empty() && pendingSection.empty()) {
      AppRow& above = out.rows.back();
      if (!above.detail.empty()) above.detail += ' ';
      above.detail += body;
      continue;
    }
    if (out.rows.size() >= MAX_APP_ROWS) break;
    AppRow row;
    const size_t split = body.rfind(" = ");
    if (split == std::string::npos) {
      row.text = body;
    } else {
      row.text = trimmed(body.substr(0, split));
      row.value = trimmed(body.substr(split + 3));
    }
    row.section = std::move(pendingSection);
    pendingSection.clear();
    out.rows.push_back(std::move(row));
  }
  if (out.title.empty()) out.title = fallbackTitle;
}

void parseSheetHead(const std::string& text, const char* fallbackTitle, std::string& title, std::string& about,
                    std::string& icon) {
  AppSheet sheet;
  parseSheet(text, fallbackTitle, sheet);
  title = std::move(sheet.title);
  about = std::move(sheet.about);
  icon = std::move(sheet.icon);
}

bool validAppId(const std::string& id) {
  if (id.empty() || id.size() > MAX_APP_ID_BYTES) return false;
  for (const char c : id) {
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return false;
  }
  return true;
}

FoundApps findApps(const std::string& reply) {
  FoundApps out;
  size_t pos = 0;
  size_t count = 0;
  Span line;
  // The block follows the list's "end": a task's text cannot start it.
  bool pastList = false;
  bool found = false;
  while (!found && nextLine(reply, pos, line)) {
    if (isLine(reply, line, "end")) pastList = true;
    if (!pastList || !startsWith(reply, line, "apps ")) continue;
    if (!shortNumber(reply, line.at + 5, line.at + line.size, count)) continue;
    out.block.at = line.at;
    found = true;
  }
  if (!found) return out;
  const auto broken = [&] {
    out.apps.clear();
    out.state = AppsBlock::Broken;
    return out;
  };
  if (count > MAX_APPS) return broken();
  for (size_t i = 0; i < count; ++i) {
    if (!nextLine(reply, pos, line) || !startsWith(reply, line, "app ")) return broken();
    const size_t space = reply.find(' ', line.at + 4);
    if (space == std::string::npos || space >= line.at + line.size) return broken();
    AppFile file;
    file.id = reply.substr(line.at + 4, space - line.at - 4);
    size_t lines = 0;
    if (!validAppId(file.id) || !shortNumber(reply, space + 1, line.at + line.size, lines)) return broken();
    file.text.at = pos;
    if (!skipLines(reply, pos, lines)) return broken();
    file.text.size = pos - file.text.at;
    if (file.text.size > MAX_APP_BYTES) return broken();
    out.apps.push_back(std::move(file));
  }
  if (!nextLine(reply, pos, line) || !isLine(reply, line, "endapps")) return broken();
  out.block.size = pos - out.block.at;
  out.state = AppsBlock::Ok;
  return out;
}

}  // namespace leo
