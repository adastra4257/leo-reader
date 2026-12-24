// Draws Leo's screens to bitmap files with the reader's fonts.
//   LeoPreview <output folder> [x3]
#include <builtinFonts/leo_mono_8.h>
#include <builtinFonts/leo_sans_10_bold.h>
#include <builtinFonts/leo_sans_10_regular.h>
#include <builtinFonts/leo_sans_12_bold.h>
#include <builtinFonts/leo_sans_12_regular.h>

#include <string>

#include "BitmapCanvas.h"
#include "LeoUi.h"

using namespace leoui;

namespace {
const EpdFontData* FONTS[5] = {&leo_mono_8, &leo_sans_10_regular, &leo_sans_10_bold, &leo_sans_12_regular,
                               &leo_sans_12_bold};
// X4 portrait, unless the second argument is "x3".
int WIDTH = 480;
int HEIGHT = 800;
constexpr int FOOTER = 44;

void footer(Canvas& canvas, const char* a, const char* b, const char* c, const char* d) {
  // Stand-in for the device's own button hints.
  const char* labels[4] = {a, b, c, d};
  const int y = HEIGHT - FOOTER + 6;
  for (int i = 0; i < 4; ++i) {
    const int x = 12 + i * (WIDTH - 16) / 4;
    canvas.fill(x, y, 108, 32, true);
    canvas.fill(x + 1, y + 1, 106, 30, false);
    canvas.text(Font::Small, x + (108 - canvas.textWidth(Font::Small, labels[i])) / 2, y + 7, labels[i]);
  }
}

void save(const BitmapCanvas& canvas, const std::string& folder, const char* name) {
  canvas.writePbm((folder + "/" + name + ".pbm").c_str());
}
}  // namespace

int main(int argc, char** argv) {
  const std::string folder = argc > 1 ? argv[1] : ".";
  if (argc > 2 && std::string(argv[2]) == "x3") {
    WIDTH = 528;
    HEIGHT = 792;
  }
  const char* const NOTE = "5.1 + 5.2 due 11:59pm tonight. Start: one 2x2 eigenvalue example from 5.1.";

  {
    BitmapCanvas canvas(WIDTH, HEIGHT, FONTS);
    Area area = drawFrame(canvas, Frame{Tab::Today, "Wed Nov 18", FOOTER, 72});
    area = drawNote(canvas, area, "Leo", NOTE, 3);
    using leo::DayMark;
    static const DayMark MORNING[7] = {DayMark::Met,    DayMark::Open,   DayMark::Met,   DayMark::Today,
                                       DayMark::Future, DayMark::Future, DayMark::Future};
    static const DayMark NIGHT[7] = {DayMark::Met,    DayMark::Met,    DayMark::Met,   DayMark::Today,
                                     DayMark::Future, DayMark::Future, DayMark::Future};
    static const DayMark GYM[7] = {DayMark::Off,    DayMark::Met,    DayMark::Open, DayMark::TodayMet,
                                   DayMark::Future, DayMark::Future, DayMark::Off};
    Row morning{RowKind::Habit, "Morning", nullptr, nullptr, "This week", false};
    morning.week = MORNING;
    Row night{RowKind::Habit, "Night", nullptr, nullptr, nullptr, false};
    night.week = NIGHT;
    Row gym{RowKind::Habit, "Gym", nullptr, nullptr, nullptr, false};
    gym.week = GYM;
    const Row rows[] = {
        {RowKind::Card, "MATH 2010 HW Section 5.1: Eigenvalues and Eigenvectors", nullptr, "Due today", nullptr, false},
        morning,
        night,
        gym,
        {RowKind::Task, "MATH 2010 HW Section 5.2: The Characteristic Equation", nullptr, "today", "Today", false},
        {RowKind::Task, "MATH 2010 Midterm Exam 2", nullptr, "Wed 2d", nullptr, false},
        {RowKind::Task, "Cut nails", nullptr, "pinned", nullptr, false},
    };
    drawRows(canvas, area, rows, 7, 1, 0);
    footer(canvas, "Today", "Done", "< Tab", "Tab >");
    save(canvas, folder, "today");
    canvas.invert();
    save(canvas, folder, "today-dark");
  }
  {
    BitmapCanvas canvas(WIDTH, HEIGHT, FONTS);
    Frame frame{Tab::Today, "Wed Nov 18", FOOTER, 72};
    frame.shown[static_cast<int>(Tab::Train)] = false;  // Gym turned off in the app
    Area area = drawFrame(canvas, frame);
    area = drawNote(canvas, area, "Leo", NOTE, 3);
    const Row rows[] = {
        {RowKind::Card, "MATH 2010 HW Section 5.1: Eigenvalues and Eigenvectors", nullptr, "Due today", nullptr, false},
        {RowKind::Task, "MATH 2010 HW Section 5.2: The Characteristic Equation", nullptr, "today", "Today", false},
        {RowKind::Task, "MATH 2010 Midterm Exam 2", nullptr, "Wed 2d", nullptr, false},
        {RowKind::Task, "Cut nails", nullptr, "pinned", nullptr, false},
    };
    drawRows(canvas, area, rows, 4, 1, 0);
    footer(canvas, "Today", "Done", "< Tab", "Tab >");
    save(canvas, folder, "today-no-gym");
  }
  {
    BitmapCanvas canvas(WIDTH, HEIGHT, FONTS);
    const Area area = drawFrame(canvas, Frame{Tab::List, "Wed Nov 18", FOOTER, 72});
    const Row rows[] = {
        {RowKind::Task, "MATH 2010 HW Section 5.1: Eigenvalues and Eigenvectors", nullptr, "today", "Today", false},
        {RowKind::Task, "Cut nails", nullptr, "pinned", nullptr, false},
        {RowKind::Task, "MATH 2010 Midterm Exam 2", nullptr, "Wed 2d", "Later", false},
        {RowKind::Task, "ECE 3540 midterm 2", nullptr, "Fri 4d", nullptr, false},
        {RowKind::Task, "Call the dentist", nullptr, nullptr, nullptr, false},
        {RowKind::Task, "Pay the water bill", nullptr, nullptr, "Done", true},
        {RowKind::Action, "Add a task", nullptr, "+", "New", false},
    };
    drawRows(canvas, area, rows, 7, 0, 0);
    footer(canvas, "Today", "Done", "< Tab", "Tab >");
    save(canvas, folder, "todo");
  }
  {
    BitmapCanvas canvas(WIDTH, HEIGHT, FONTS);
    drawMessage(canvas, "Pair", "482 193",
                "In the Leo app: Menu, Connections, Pair a reader. Enter this code when asked.", FOOTER, 72);
    footer(canvas, "Back", "", "", "");
    save(canvas, folder, "pair");
  }
  {
    BitmapCanvas canvas(WIDTH, HEIGHT, FONTS);
    Area area = drawFrame(canvas, Frame{Tab::Today, "Wed Nov 18", FOOTER, 72});
    area = drawNote(canvas, area, "Leo", "Nothing due. Enjoy the evening.", 3);
    drawEmpty(canvas, area, "All clear", "Nothing is open. Add a task from the To-do tab.");
    footer(canvas, "Today", "", "< Tab", "Tab >");
    save(canvas, folder, "today-empty");
  }
  {
    BitmapCanvas canvas(WIDTH, HEIGHT, FONTS);
    Area area = drawFrame(canvas, Frame{Tab::Apps, "Wed Nov 18", FOOTER, 72});
    area = drawPageHead(canvas, area, "Apps", "Notes", nullptr);
    const Row rows[] = {
        {RowKind::Action, "Jotted", "Gilead, from an Ezra Klein episode", nullptr, nullptr, false},
        {RowKind::Action, "Calc II test 4", "Covers 10.1 to 10.4. No notes allowed.", "Nov 17", nullptr, false},
        {RowKind::Action, "Ideas for the garage bench, with the drawers", "Pine top, 2x4 legs, a vise at the left",
         "Nov 12", nullptr, false},
        {RowKind::Action, "Reading list", "Fathers and Sons", "Nov 2", nullptr, false},
    };
    drawRows(canvas, area, rows, 4, 2, 0);
    footer(canvas, "Apps", "Open", "< Tab", "Tab >");
    save(canvas, folder, "notes");
  }
  {
    leo::Note text;
    leo::parseNote(
        "# Calc II test 4: series, power series and Taylor polynomials\n> Nov 17\n"
        ". Covers 10.1 to 10.4. No notes allowed, but the table of series is on the back page of the test.\n"
        "= Plan\nx Rework the 10.1 quiz\no 10.2 and 10.3 practice set, the odd ones first, checking each against the "
        "back "
        "of the book\no Ask about problem 14\n= What to know\n- Ratio test: when the limit is 1 it says nothing\n"
        "- Alternating series: the error is at most the next term\n- Radius and interval of convergence, ends checked "
        "one at a time\n. 1. Write the general term.\n. 2. Take the ratio.\n. 3. Solve for x.\n= From class\n"
        ". The professor said the last question is always a Taylor polynomial of degree three with an error bound, and "
        "that most of the points are for the setup. Write the bound even if the arithmetic goes wrong.\n"
        ". Office hours are Tuesday at two and Thursday at ten. Bring the quiz.\n- Section 10.4 homework is due the "
        "same "
        "day\n- Calculator without a CAS only\n",
        text);
    for (int page = 0; page < 2; ++page) {
      BitmapCanvas canvas(WIDTH, HEIGHT, FONTS);
      const Area area = drawFrame(canvas, Frame{Tab::Apps, "Wed Nov 18", FOOTER, 72});
      drawNotePage(canvas, area, text, page);
      footer(canvas, "Notes", "", "< Tab", "Tab >");
      save(canvas, folder, page == 0 ? "note" : "note-2");
    }
  }
  {
    BitmapCanvas canvas(WIDTH, HEIGHT, FONTS);
    Area area = drawFrame(canvas, Frame{Tab::Routine, "Wed Nov 18", FOOTER});
    static const leo::DayMark WEEK[7] = {leo::DayMark::Met,   leo::DayMark::Open,   leo::DayMark::Met,
                                         leo::DayMark::Today, leo::DayMark::Future, leo::DayMark::Future,
                                         leo::DayMark::Future};
    area = drawHeading(canvas, area, "Morning", "2 of 7 this week", WEEK);
    static const char* const PARTS[] = {"Morning", "Night"};
    Row switcher;
    switcher.kind = RowKind::Segments;
    switcher.segments = PARTS;
    switcher.segmentCount = 2;
    switcher.activeSegment = 0;
    std::vector<Row> rows = {switcher};
    const char* names[] = {"Wake up",     "Gym",         "Protein shake", "Weight", "Shower", "Shave",
                           "Brush teeth", "Moisturizer", "Deodorant",     "Hair",   "Pills"};
    for (int i = 0; i < 11; ++i) rows.push_back({RowKind::Task, names[i], nullptr, nullptr, nullptr, i < 3});
    drawRows(canvas, area, rows.data(), static_cast<int>(rows.size()), 4, 0);
    footer(canvas, "Today", "Done", "< Tab", "Tab >");
    save(canvas, folder, "routine");
  }
  {
    BitmapCanvas canvas(WIDTH, HEIGHT, FONTS);
    Area area = drawFrame(canvas, Frame{Tab::Train, "Wed Nov 18", FOOTER});
    static const leo::DayMark WEEK[7] = {leo::DayMark::Off,      leo::DayMark::Met,    leo::DayMark::Open,
                                         leo::DayMark::TodayMet, leo::DayMark::Future, leo::DayMark::Future,
                                         leo::DayMark::Off};
    area = drawHeading(canvas, area, "Lower A", "2 of 4 this week", WEEK);
    const Row rows[] = {
        {RowKind::Task, "Squat machine", "3 × 8–12", "90 lb", nullptr, true},
        {RowKind::Task, "Dumbbell RDL", "3 × 8–12", "40 lb", nullptr, true},
        {RowKind::Task, "Smith calf raise", "3 × 12–15", "set load", nullptr, false},
        {RowKind::Task, "Cable crunch", "2 × 10–15", "50 lb", nullptr, false},
        {RowKind::Task, "Row, easy", "10 min", nullptr, nullptr, false},
        {RowKind::Action, "Finish session", nullptr, "2 of 5", "Session", false},
    };
    drawRows(canvas, area, rows, 6, 2, 0);
    footer(canvas, "Today", "Done", "< Tab", "Tab >");
    save(canvas, folder, "train");
  }
  {
    BitmapCanvas canvas(WIDTH, HEIGHT, FONTS);
    const Area area = drawFrame(canvas, Frame{Tab::Apps, "Wed Nov 18", FOOTER});
    const Tile tiles[] = {
        {"Sync", "With Leo on your phone, by Bluetooth", Icon::Sync},
        {"Books", "Read, with CrossPoint", Icon::Books},
        {"Notes", "What Leo wrote up on your phone", Icon::Note},
        {"Calendar", "The next two weeks, from your phone", Icon::Calendar},
        {"Job plan", "Three jobs open this week", Icon::Plan},
        {"Scope dial-in", ".308, 168 gr, zeroed at 100 yd", Icon::Target},
        {"Mileage", "This month's trips", Icon::Letter},
        {"Settings", "Pairing, appearance, versions", Icon::Settings},
    };
    drawTiles(canvas, area, tiles, 8, 3, 0);
    footer(canvas, "Today", "Open", "< Tab", "Tab >");
    save(canvas, folder, "apps");
  }
  {
    BitmapCanvas canvas(WIDTH, HEIGHT, FONTS);
    Area area = drawFrame(canvas, Frame{Tab::Apps, "Wed Nov 18", FOOTER});
    area = drawPageHead(canvas, area, "Apps", "Scope dial-in",
                        ".308, 168 gr at 2650 fps, zeroed at 100 yd. Quarter-MOA clicks.");
    const Row rows[] = {
        {RowKind::Action, "200 yd", "8 clicks", "2.0 MOA up", "Elevation", false},
        {RowKind::Action, "300 yd", "19 clicks", "4.8 MOA up", nullptr, false},
        {RowKind::Action, "400 yd", "32 clicks", "8.1 MOA up", nullptr, false},
        {RowKind::Action, "300 yd", "8 clicks into the wind", "2.1 MOA", "Wind, 10 mph full value", false},
        {RowKind::Action, "Checked at the range", nullptr, "Dec 12", "Notes", false},
    };
    drawRows(canvas, area, rows, 5, 1, 0);
    footer(canvas, "Apps", "", "< Tab", "Tab >");
    save(canvas, folder, "app-sheet");
  }
  {
    BitmapCanvas canvas(WIDTH, HEIGHT, FONTS);
    Area area = drawFrame(canvas, Frame{Tab::Apps, "Wed Nov 18", FOOTER});
    area = drawPageHead(canvas, area, "Apps", "Settings", nullptr);
    const Row rows[] = {
        {RowKind::Action, "Pair with phone", "Once, so the app may sync with this reader", nullptr, "Phone", false},
        {RowKind::Action, "Appearance", nullptr, "Light", "Reader", false},
        {RowKind::Action, "While asleep", nullptr, "Show the list", nullptr, false},
        {RowKind::Action, "List revision", nullptr, "43", "About", false},
        {RowKind::Action, "Firmware", nullptr, "2.0.0-leo.23", nullptr, false},
    };
    drawRows(canvas, area, rows, 5, 2, 0);
    footer(canvas, "Apps", "Open", "< Tab", "Tab >");
    save(canvas, folder, "settings");
  }
  {
    BitmapCanvas canvas(WIDTH, HEIGHT, FONTS);
    const Row rows[] = {
        {RowKind::Card, "MATH 2010 HW Section 5.1: Eigenvalues and Eigenvectors", nullptr, "Due today", nullptr, false},
        {RowKind::Task, "MATH 2010 HW Section 5.2: The Characteristic Equation", nullptr, "today", "Today", false},
        {RowKind::Task, "MATH 2010 Midterm Exam 2", nullptr, "Wed 2d", nullptr, false},
        {RowKind::Task, "MATH 2010 Midterm 2 Review: Additional Practice", nullptr, "Wed 2d", "Later", false},
        {RowKind::Task, "ECE 3540 midterm 2", nullptr, "Fri 4d", nullptr, false},
        {RowKind::Task, "Calc II Test 4", nullptr, "11-23 7d", nullptr, false},
    };
    drawSleep(canvas, "Wed Nov 18", NOTE, rows, 6, 72);
    save(canvas, folder, "sleep");
    drawStatusPill(canvas, "Booting", false);
    save(canvas, folder, "sleep-booting");
    canvas.invert();
    drawStatusPill(canvas, "Booting", true);
    save(canvas, folder, "sleep-booting-dark");
  }
  {
    BitmapCanvas canvas(WIDTH, HEIGHT, FONTS);
    drawSleep(canvas, "Wed Nov 18", "", nullptr, 0, 72);
    save(canvas, folder, "sleep-plain");
  }
  {
    BitmapCanvas canvas(WIDTH, HEIGHT, FONTS);
    drawPrivateSleep(canvas, "Wed Nov 18", 72);
    save(canvas, folder, "sleep-private");
  }
  {
    BitmapCanvas canvas(WIDTH, HEIGHT, FONTS);
    Area area = drawFrame(canvas, Frame{Tab::Apps, "Wed Nov 18", FOOTER});
    area = drawPageHead(canvas, area, "Apps", "Calendar", "As your phone had it at the last sync");
    const Row rows[] = {
        {RowKind::Action, "Early release", nullptr, "all day", "Today, Wed Nov 18", false},
        {RowKind::Action, "Staff meeting", nullptr, "7:30-8:00 AM", nullptr, false},
        {RowKind::Action, "Reading group, room 12", nullptr, "8:05-8:35 AM", nullptr, false},
        {RowKind::Action, "Assistive technology check with the third grade team", nullptr, "11:30-12:15 PM", nullptr,
         false},
        {RowKind::Action, "Night class", nullptr, "4:00-8:00 PM", nullptr, false},
        {RowKind::Action, "Dentist", nullptr, "9:00-9:45 AM", "Tomorrow, Thu Nov 19", false},
        {RowKind::Action, "Progress reports due", nullptr, "all day", "Fri Nov 20", false},
        {RowKind::Action, "Planning", nullptr, "1:00-2:00 PM", nullptr, false},
    };
    drawRows(canvas, area, rows, 8, 3, 0);
    footer(canvas, "Apps", "", "< Tab", "Tab >");
    save(canvas, folder, "calendar");
  }
  return 0;
}
