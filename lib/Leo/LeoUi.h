#pragma once

#include <string>
#include <vector>

#include "LeoCanvas.h"
#include "LeoNotes.h"
#include "LeoTodo.h"

// How Leo's screens look. Everything is drawn here, against leoui::Canvas, so
// the reader and the preview tool show the same thing.
//
// The visual language: a masthead and a strip of tabs, the active one a
// black pill; small labels led by a short dash; rounded shapes; solid black
// as the one accent (the active tab, the first move). The selected row has a
// rounded bar at its left edge. Dark mode inverts the finished frame.
namespace leoui {

struct Area {
  int x = 0;
  int y = 0;
  int w = 0;
  int h = 0;
  int bottom() const { return y + h; }
  int right() const { return x + w; }
};

enum class Tab : uint8_t { Today, List, Routine, Train, Apps, Count };

struct Frame {
  Tab tab = Tab::Today;
  // Right side of the masthead, e.g. "Mon Nov 16".
  const char* status = "";
  // Height the caller keeps for the device's button hints.
  int footerHeight = 0;
  // Battery level 0-100, drawn as an icon at the far right; -1 for none.
  int battery = -1;
  // Tabs left out of the strip: Routine and Gym when the phone sends none.
  bool shown[static_cast<int>(Tab::Count)] = {true, true, true, true, true};
};

// Draws the masthead and tab strip on a cleared canvas. Returns the area left
// for the screen's content.
Area drawFrame(Canvas& canvas, const Frame& frame);

enum class RowKind : uint8_t {
  Task,      // checkbox, text, value at the right
  Card,      // the first move: a black block with large wrapped text
  Action,    // no checkbox; a command or a setting, value at the right
  Segments,  // a row of pills, one active: a switch between views
  Habit,     // a name and its week, Sunday to Saturday, as small marks
};

struct Row {
  RowKind kind = RowKind::Task;
  const char* text = "";
  // Second, smaller line under the text. nullptr for a one-line row.
  const char* detail = nullptr;
  // Right-aligned, drawn small. nullptr for none.
  const char* value = nullptr;
  // Label drawn above this row, opening a section. nullptr for none.
  const char* section = nullptr;
  bool done = false;
  // Habit rows only: seven marks, Sunday first.
  const leo::DayMark* week = nullptr;
  // Segments rows only.
  const char* const* segments = nullptr;
  int segmentCount = 0;
  int activeSegment = 0;
};

struct RowsResult {
  // First row drawn. Feed back in as `top` on the next draw.
  int top = 0;
  // Rows that fitted, for paging.
  int visible = 0;
};

// Draws rows from `top`, first moving `top` so the selected row is on screen.
// `selected` < 0 draws no selection.
RowsResult drawRows(Canvas& canvas, const Area& area, const Row* rows, int count, int selected, int top);

// A block of wrapped body text under a dash label ("Leo's note"). Returns the
// area below it. Draws nothing and returns `area` when `text` is empty.
Area drawNote(Canvas& canvas, const Area& area, const char* label, const char* text, int maxLines);

// A screen heading: large title at the left, small label at the right, and,
// when `week` is given, the week from Sunday to Saturday underneath: one mark
// per day under its initials. Returns the area below it.
//   filled         met          ring          today, not met yet
//   ring + dot     today, met   thin ring     a past day not met
//   small dot      later this week              dash  not planned that day
Area drawHeading(Canvas& canvas, const Area& area, const char* title, const char* label, const leo::DayMark* week);

// What a tile on the Apps tab shows. An app names its icon in its file
// ("@ target"); one that names none shows the first letter of its title.
enum class Icon : uint8_t { Letter, Sync, Books, Settings, Target, Plan, List, Calc, Note, Calendar };

// The icon an app's file names, or Letter for a name that is not known.
Icon iconNamed(const char* name);

struct Tile {
  const char* label = "";
  // One line under the grid while the tile is selected. nullptr for none.
  const char* detail = nullptr;
  Icon icon = Icon::Letter;
};

// Draws tiles three to a row from row `top`, first moving `top` so the
// selected tile is on screen: each a rounded box holding its icon, its label
// underneath. The selected tile is solid black. Its label and detail are
// written in full at the foot of the area.
RowsResult drawTiles(Canvas& canvas, const Area& area, const Tile* tiles, int count, int selected, int top);

// The head of a page opened from a tab: a dash label saying where it came
// from ("Apps"), the page's title on up to two lines, and up to two lines about
// it. Returns the
// area below it.
Area drawPageHead(Canvas& canvas, const Area& area, const char* from, const char* title, const char* about);

// One page of a note, in running text. The first page opens with its head;
// later ones with a small line saying which note this is. The page number
// stands at the foot when there is more than one. A `page` past the end shows
// the last. Returns how many pages the note has.
int drawNotePage(Canvas& canvas, const Area& area, const leo::Note& note, int page);

// A screen with no tabs: the masthead, then a centered message. For progress
// and result screens (syncing, setting the clock).
void drawMessage(Canvas& canvas, const char* status, const char* title, const char* detail, int footerHeight,
                 int battery = -1);

// Centered message for an empty or unavailable screen.
void drawEmpty(Canvas& canvas, const Area& area, const char* title, const char* detail);

// The sleep screen: masthead, note, the first move as a card, then as many
// rows as fit. `rows[0]` is the first move.
void drawSleep(Canvas& canvas, const char* status, const char* note, const Row* rows, int count, int battery = -1);

// The sleep screen of someone who keeps their list to themselves: the
// masthead and a line saying how to see it, nothing from the list.
void drawPrivateSleep(Canvas& canvas, const char* status, int battery = -1);

// The status pill at the foot of the sleep screen: "Sleeping" while asleep,
// "Booting..." while starting. Clears its strip first, so one can replace the
// other. `onDark` draws it for a frame that is already inverted (dark mode).
void drawStatusPill(Canvas& canvas, const char* text, bool onDark);

// Word-wraps into at most `maxLines` lines of `maxWidth` pixels; the last line
// ends in "..." when text is left over.
std::vector<std::string> wrap(const Canvas& canvas, Font font, const char* text, int maxWidth, int maxLines);
// Cuts to fit, ending in "..." when shortened.
std::string fit(const Canvas& canvas, Font font, const char* text, int maxWidth);

}  // namespace leoui
