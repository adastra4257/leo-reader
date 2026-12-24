#pragma once

#include <LeoRoutine.h>
#include <LeoTodo.h>
#include <LeoTrain.h>
#include <LeoUi.h>

#include <array>
#include <atomic>
#include <functional>
#include <string>
#include <vector>

#include "activities/Activity.h"
#include "components/OptionPopup.h"
#include "leo/LeoStore.h"
#include "util/ButtonNavigator.h"

// Leo on the reader: five tabs.
//   Today    Leo's note, the first move, what is due now
//   List     everything, and adding a task
//   Routine  today's routine, by part of the day
//   Train    the day's session from the training rotation
//   Apps     sync, Books (the CrossPoint reader), Notes, Calendar, the apps Leo keeps filled, Settings
// Notes, Calendar, an app or Settings opens as a page inside the Apps tab, and a note as a
// page inside Notes; Back closes it. In a note the side buttons turn its pages.
// The side buttons move through a tab, the front left/right buttons change
// tab, Confirm acts on the selected row, and holding Confirm opens its actions.
// Drawing is in lib/Leo/LeoUi; this class holds the state and the input.
class LeoActivity final : public Activity {
 public:
  // cleanFirstPaint: the panel still shows the sleep image, so the first
  // paint clears it with a half refresh, as Home does after a wake.
  explicit LeoActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, bool cleanFirstPaint = false);

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  enum class What : uint8_t {
    Task,
    AddTask,
    Notes,          // on Apps: opens the list of notes
    Note,           // on the list of notes: opens notes[index]
    RoutineLink,    // on Today: a routine part's week; jumps to that part
    GymLink,        // on Today: the gym's week; jumps to Train
    RoutineSwitch,  // on Routine: the row of parts
    RoutineItem,
    Exercise,
    FinishSession,
    PhoneSync,  // over Bluetooth, with the Leo app
    PhonePair,
    Phone,
    Appearance,
    SleepScreen,  // on Settings: the list or nothing while asleep
    Calendar,     // on Apps: opens the coming days
    Books,
    App,       // on Apps: opens the sheet of apps[index]
    Settings,  // on Apps: opens the settings page
    Info,
  };

  // What the Apps tab shows: its list, or a page opened from it.
  enum class Page : uint8_t { List, Settings, Sheet, Notes, Note, Calendar };

  // One row of the current tab: the strings it shows and what it stands for.
  struct Item {
    What what = What::Info;
    // Index into `tasks` or into the session's exercises.
    int index = -1;
    leoui::RowKind kind = leoui::RowKind::Task;
    std::string text;
    std::string detail;
    std::string value;
    // On the Apps tab, where the items are drawn as tiles.
    leoui::Icon icon = leoui::Icon::Letter;
    const char* section = nullptr;
    bool done = false;
    std::array<leo::DayMark, 7> week{};
  };

  static constexpr int TABS = static_cast<int>(leoui::Tab::Count);
  // Its own, so that a closed note leaves the list of notes where it was.
  static constexpr int NOTE_SLOT = TABS + 1;

  void reload();
  // Empties what is on screen. The rows and tiles point into `items`: always all three.
  void dropRows();
  // Applies a change to the model with the render task locked out.
  void edit(const std::function<void()>& change);
  // Rebuilds the current tab's rows from the model.
  void rebuild();
  // Rebuilds, then saves the list; reloads from the card if the save failed.
  void commitTasks();

  void buildToday();
  // The "This week" block on Today: each routine part and the gym.
  void addHabits();
  void buildList();
  void buildNotes();
  void buildCalendar();
  void buildRoutine();
  void buildTrain();
  void buildApps();
  void buildSettings();
  void buildSheet();
  void openPage(Page next, int index);
  // The slot of `selected` and `top` in use: the tab's, or the open page's.
  int slot() const { return !pageOpen() ? static_cast<int>(tab) : page == Page::Note ? NOTE_SLOT : TABS; }
  bool pageOpen() const { return tab == leoui::Tab::Apps && page != Page::List; }
  bool noteOpen() const { return tab == leoui::Tab::Apps && page == Page::Note; }
  Item taskItem(int taskIndex, int row) const;

  void moveSelection(int delta);
  void switchTab(int delta);
  void activate();
  void openActions();
  bool canEdit();

  void toggleTask(int taskIndex);
  void startAdd();
  void showTaskActions(int taskIndex);
  void showDueOptions(int taskIndex);
  void startTypedDue(int taskIndex);
  void startEdit(int taskIndex);
  void confirmDelete(int taskIndex);
  void toggleRoutineItem(int item);
  void nextRoutinePart();
  void toggleExercise(int exercise);
  void showLoadOptions(int exercise);
  void finishSession();
  void showNotice(const char* message);

  // --- model ---
  std::vector<leo::Task> tasks;
  leo::View view;
  leostore::Status status = leostore::Status::Ok;
  leo::Day today = leo::NO_DATE;
  uint32_t rev = 0;
  std::string note;
  leo::Program program;
  leo::Progress progress;
  bool hasProgram = false;
  leo::Routine routine;
  bool hasRoutine = false;
  // Routine and Gym show only when the phone has sent them (it sends nothing
  // for one the person turned off in the app).
  bool tabShown(leoui::Tab t) const {
    return (t != leoui::Tab::Routine || hasRoutine) && (t != leoui::Tab::Train || hasProgram);
  }
  // Index into routine.parts of the part shown on the Routine tab.
  int routinePart = 0;
  bool dark = false;
  bool hiddenAsleep = false;
  // The apps on the card, and the one that is open.
  std::vector<leostore::AppEntry> apps;
  leo::AppSheet sheet;
  // The notes on the card, and the one that is open.
  std::vector<leostore::NoteEntry> notes;
  leo::Note openedNote;
  // The coming days, while their page is open, and the names of those days.
  std::vector<leo::CalendarEvent> events;
  std::vector<std::string> dayNames;
  Page page = Page::List;

  // --- what is on screen ---
  leoui::Tab tab = leoui::Tab::Today;
  std::vector<Item> items;
  std::vector<leoui::Row> rows;
  // The Apps tab draws its items as tiles; filled with `rows`.
  std::vector<leoui::Tile> tiles;
  // One per tab, and one more for an open page, and one for a note (its page number).
  int selected[TABS + 2] = {};
  // Names of today's routine parts, for the row that switches between them.
  std::vector<const char*> partLabels;
  std::vector<int> partIndexes;
  // Written by the render task after each draw; read by the main task.
  std::atomic<int> top[TABS + 2] = {};
  std::atomic<int> visibleRows{1};
  std::atomic<int> notePages{1};
  // Page turns in a note until the next cleaning refresh.
  int pagesUntilClean = 1;
  char statusText[24] = "";
  std::string heading;
  std::string headingLabel;
  std::array<leo::DayMark, 7> headingWeek{};

  OptionPopup popup;
  ButtonNavigator buttonNavigator;
  bool cleanFirstPaint;
};
