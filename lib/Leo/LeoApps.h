#pragma once
// Apps on the reader: a sheet of rows that Leo, on the phone, keeps filled.
// No device code.
//
// An app is one text file, /leo/apps/<id>.txt:
//
//   # Scope dial-in
//   > .308, 168 gr, zeroed at 100 yd
//   ## Elevation
//   300 yd = 4.8 MOA up
//     19 clicks
//
// "# " is the title, "> " one line about it, "@ " the name of its icon on the
// Apps tab (target, plan, list, calc, books), "## " opens a section. Any other
// line is a row; " = " splits it into text and a value shown at the right. An
// indented line is the detail of the row above it.
//
// The phone sends the apps after the list in a sync reply:
//
//   apps 1
//   app scope 5
//   ...the five lines of the file...
//   endapps
#include <cstddef>
#include <string>
#include <vector>

#include "LeoLines.h"

namespace leo {

constexpr size_t MAX_APPS = 12;
constexpr size_t MAX_APP_ROWS = 80;
constexpr size_t MAX_APP_BYTES = 8 * 1024;
constexpr size_t MAX_APP_ID_BYTES = 24;

struct AppRow {
  std::string text;
  std::string detail;
  std::string value;
  // Label of the section this row opens; empty for none.
  std::string section;
};

struct AppSheet {
  std::string title;
  std::string about;
  std::string icon;
  std::vector<AppRow> rows;
};

// Reads a sheet. Rows past MAX_APP_ROWS are left out. A sheet with no title
// takes `fallbackTitle`.
void parseSheet(const std::string& text, const char* fallbackTitle, AppSheet& out);

// Only the title, the line about it and the icon's name, for the Apps tab.
void parseSheetHead(const std::string& text, const char* fallbackTitle, std::string& title, std::string& about,
                    std::string& icon);

// Lowercase letters, digits and '-', 1 to MAX_APP_ID_BYTES: safe as a file name.
bool validAppId(const std::string& id);

struct AppFile {
  std::string id;
  // Its lines, in the reply they arrived in.
  Span text;
};

enum class AppsBlock : unsigned char {
  Absent,  // the phone sent no apps block: leave the apps on the card alone
  Broken,  // started but cut short or malformed: leave them alone
  Ok,      // exactly the apps the phone has
};

struct FoundApps {
  AppsBlock state = AppsBlock::Absent;
  std::vector<AppFile> apps;
  // The whole block, when `state` is Ok.
  Span block;
};

// Finds the apps in a sync reply without copying them.
FoundApps findApps(const std::string& reply);

}  // namespace leo
