// Draws Leo's screens to bitmap files with the reader's fonts.
//   LeoPreview <output folder>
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
// X4 portrait.
constexpr int WIDTH = 480;
constexpr int HEIGHT = 800;
constexpr int FOOTER = 44;

void footer(Canvas& canvas, const char* a, const char* b, const char* c, const char* d) {
  // Stand-in for the device's own button hints.
  const char* labels[4] = {a, b, c, d};
  const int y = HEIGHT - FOOTER + 6;
  for (int i = 0; i < 4; ++i) {
    const int x = 12 + i * 116;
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
    const Area area = drawFrame(canvas, Frame{Tab::System, "Wed Nov 18", FOOTER});
    const Row rows[] = {
        {RowKind::Action, "Sync with phone", "Over Bluetooth, with the Leo app", nullptr, "Phone", false},
        {RowKind::Action, "Pair with phone", "Once, so the app may sync with this reader", nullptr, nullptr, false},
        {RowKind::Action, "Appearance", nullptr, "Light", "Reader", false},
        {RowKind::Action, "Books", "The CrossPoint reader", nullptr, nullptr, false},
        {RowKind::Action, "List revision", nullptr, "43", "About", false},
        {RowKind::Action, "Firmware", nullptr, "2.0.0-leo.19", nullptr, false},
    };
    drawRows(canvas, area, rows, 6, 0, 0);
    footer(canvas, "Today", "Open", "< Tab", "Tab >");
    save(canvas, folder, "system");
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
  return 0;
}
