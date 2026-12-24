#include "LeoNotes.h"

#include "LeoTodo.h"

namespace leo {

namespace {

// Calls `use(kind, words)` for each line until it returns false.
template <typename Use>
void eachLine(const std::string& text, Use use) {
  size_t pos = 0;
  Span line;
  while (nextLine(text, pos, line)) {
    if (line.size < 3 || text[line.at + 1] != ' ') continue;
    if (!use(text[line.at], text.substr(line.at + 2, line.size - 2))) return;
  }
}

bool isBody(const char kind) { return kind == '=' || kind == '.' || kind == '-' || kind == 'o' || kind == 'x'; }

}  // namespace

void parseNote(const std::string& text, Note& out) {
  out = Note{};
  eachLine(text, [&out](const char kind, std::string words) {
    if (kind == '#' && out.title.empty()) out.title = sanitizeText(words);
    if (kind == '>' && out.about.empty()) out.about = sanitizeText(words);
    // Not sanitizeText: it cuts at the length of a task.
    if (isBody(kind)) out.lines.push_back(NoteLine{kind, std::move(words)});
    return true;
  });
  if (out.title.empty()) out.title = "Note";
}

void parseNoteHead(const std::string& text, std::string& title, std::string& about, std::string& first) {
  title.clear();
  about.clear();
  first.clear();
  eachLine(text, [&](const char kind, const std::string& words) {
    if (kind == '#' && title.empty()) title = sanitizeText(words);
    if (kind == '>' && about.empty()) about = sanitizeText(words);
    if (isBody(kind) && kind != '=') first = sanitizeText(words);
    return first.empty();
  });
  if (title.empty()) title = "Note";
}

FoundNotes findNotes(const std::string& reply) {
  FoundNotes out;
  size_t pos = 0;
  size_t count = 0;
  Span line;
  // The block follows the list's "end": a task's words cannot start it.
  bool pastList = false;
  bool found = false;
  while (!found && nextLine(reply, pos, line)) {
    if (isLine(reply, line, "end")) pastList = true;
    if (!pastList || !startsWith(reply, line, "notes ")) continue;
    const size_t end = line.at + line.size;
    const size_t space = reply.find(' ', line.at + 6);
    if (space == std::string::npos || space + 1 >= end || end - space - 1 > MAX_NOTES_KEY_BYTES) continue;
    if (!shortNumber(reply, line.at + 6, space, count)) continue;
    out.key = reply.substr(space + 1, end - space - 1);
    out.block.at = line.at;
    found = true;
  }
  if (!found) return out;
  const auto broken = [&] {
    out.notes.clear();
    out.state = NotesBlock::Broken;
    return out;
  };
  if (count > MAX_NOTES) return broken();
  for (size_t i = 0; i < count; ++i) {
    size_t lines = 0;
    if (!nextLine(reply, pos, line) || !startsWith(reply, line, "note ") ||
        !shortNumber(reply, line.at + 5, line.at + line.size, lines)) {
      return broken();
    }
    Span note;
    note.at = pos;
    if (!skipLines(reply, pos, lines)) return broken();
    note.size = pos - note.at;
    if (note.size > MAX_NOTE_BYTES) return broken();
    out.notes.push_back(note);
  }
  if (!nextLine(reply, pos, line) || !isLine(reply, line, "endnotes")) return broken();
  out.block.size = pos - out.block.at;
  out.state = NotesBlock::Ok;
  return out;
}

}  // namespace leo
