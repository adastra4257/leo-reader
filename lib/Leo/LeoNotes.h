#pragma once
// The notes under Apps: what Leo wrote up on the phone, to read here.
// No device code. Must match Sources/LeoCore/ReaderNotes.swift in the app.
//
// The upload says which set of notes this reader has, "#notes <key>" ("0" for
// none). When the phone's set is another one, it follows in the reply, whole:
//
//   notes 1 9f3a12bc
//   note 4
//   # Calc II test 4
//   > Dec 22
//   = Plan
//   o 10.2 and 10.3 practice set
//   endnotes
//
// The first two characters of a line say what it is: "# " title, "> " a line
// about it, "= " heading, ". " paragraph, "- " bullet, "o " open box, "x "
// ticked box. A note is kept on the card as these lines.
#include <cstddef>
#include <string>
#include <vector>

#include "LeoLines.h"

namespace leo {

constexpr size_t MAX_NOTES = 16;
constexpr size_t MAX_NOTE_BYTES = 8 * 1024;
constexpr size_t MAX_NOTES_KEY_BYTES = 16;

struct NoteLine {
  // '=', '.', '-', 'o' or 'x' as above.
  char kind = '.';
  std::string text;
};

struct Note {
  std::string title;
  std::string about;
  std::vector<NoteLine> lines;
};

void parseNote(const std::string& text, Note& out);

// Only the title, the line about it and the first line of the body.
void parseNoteHead(const std::string& text, std::string& title, std::string& about, std::string& first);

enum class NotesBlock : unsigned char {
  Absent,  // the same notes as here, or a phone that sends none: leave them
  Broken,  // cut short or malformed: leave them
  Ok,
};

struct FoundNotes {
  NotesBlock state = NotesBlock::Absent;
  std::string key;
  std::vector<Span> notes;
  // The whole block, when `state` is Ok.
  Span block;
};

// Finds the notes in a sync reply without copying them.
FoundNotes findNotes(const std::string& reply);

}  // namespace leo
