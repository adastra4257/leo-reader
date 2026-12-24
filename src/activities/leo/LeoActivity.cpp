#include "LeoActivity.h"

#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <HalPowerManager.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cstdio>

#include "CrossPointSettings.h"
#include "LeoPhoneActivity.h"
#include "MappedInputManager.h"
#include "activities/reader/ReaderUtils.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "components/UITheme.h"
#include "leo/GfxCanvas.h"

using leo::Task;
using leoui::Tab;

namespace {
constexpr unsigned long HOLD_FOR_ACTIONS_MS = 600;
// Days offered in the due-date picker, starting today.
constexpr int DUE_PICKER_DAYS = 13;
// Room kept above the bottom edge for the device's button hints.
constexpr int FOOTER_EXTRA = 8;

int tabIndex(const Tab tab) { return static_cast<int>(tab); }
}  // namespace

LeoActivity::LeoActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const bool cleanFirstPaint)
    : Activity("Leo", renderer, mappedInput), cleanFirstPaint(cleanFirstPaint) {}

void LeoActivity::onEnter() {
  Activity::onEnter();
  reload();
  requestUpdate();
}

// --- model -------------------------------------------------------------------

void LeoActivity::edit(const std::function<void()>& change) {
  RenderLock lock(*this);
  change();
  // The rows and tiles point into `items`, and `items` copies from the model. Drop them
  // under the same lock; rebuild() makes them again.
  dropRows();
}

void LeoActivity::dropRows() {
  rows.clear();
  tiles.clear();
  items.clear();
}

void LeoActivity::reload() {
  const leo::Day now = leostore::today();
  std::vector<Task> loaded;
  uint32_t loadedRev = 0;
  const leostore::Status loadedStatus = leostore::open(loaded, loadedRev);
  std::string loadedNote = leostore::readNote();
  leo::Program loadedProgram;
  leo::Progress loadedProgress;
  const bool training = leostore::openTraining(loadedProgram, loadedProgress);
  leo::Routine loadedRoutine;
  const bool hasLoadedRoutine = leostore::openRoutine(loadedRoutine);
  const bool darkNow = leostore::darkMode();
  const bool hiddenNow = leostore::privateSleep();
  std::vector<leostore::AppEntry> loadedApps;
  leostore::listApps(loadedApps);
  std::vector<leostore::NoteEntry> loadedNotes;
  leostore::listNotes(loadedNotes);
  // Open on the part of the routine that fits the hour.
  const int part = hasLoadedRoutine ? leo::partForNow(loadedRoutine, now, leostore::hourNow()) : -1;
  edit([&] {
    routine = std::move(loadedRoutine);
    hasRoutine = hasLoadedRoutine;
    dark = darkNow;
    hiddenAsleep = hiddenNow;
    apps = std::move(loadedApps);
    notes = std::move(loadedNotes);
    if (part >= 0) routinePart = part;
    today = now;
    tasks = std::move(loaded);
    status = loadedStatus;
    rev = loadedRev;
    note = std::move(loadedNote);
    program = std::move(loadedProgram);
    progress = std::move(loadedProgress);
    hasProgram = training;
    if (!tabShown(tab)) tab = Tab::Today;
  });
  rebuild();
}

bool LeoActivity::canEdit() {
  if (status == leostore::Status::Ok) return true;
  showNotice(status == leostore::Status::ReadOnly
                 ? "The list is too long to change here. Trim /leo/todo.txt on a computer."
                 : "The list could not be read. Check the SD card.");
  return false;
}

void LeoActivity::commitTasks() {
  rebuild();
  if (!leostore::save(tasks, rev)) {
    LOG_ERR("LEO", "Save failed; reloading the list from the card");
    reload();
    showNotice("Could not save. The list is as it was. Check the SD card.");
    return;
  }
  requestUpdate();
}

// --- rows --------------------------------------------------------------------

LeoActivity::Item LeoActivity::taskItem(const int taskIndex, const int row) const {
  const Task& task = tasks[taskIndex];
  Item item;
  item.what = What::Task;
  item.index = taskIndex;
  item.text = task.text;
  item.done = task.done;
  if (!task.done) {
    char due[16];
    leo::formatDueLabel(task.due, today, due, sizeof(due));
    item.value = due[0] != '\0' ? due : (task.pinned ? "pinned" : "");
  }
  (void)row;
  return item;
}

void LeoActivity::buildToday() {
  const int open = view.openCount();
  // The first move is always shown, even when nothing is due yet.
  const int shown = open == 0 ? 0 : std::max<int>(view.todayCount, 1);
  for (int row = 0; row < shown; ++row) {
    Item item = taskItem(view.order[row], row);
    if (row == 0) {
      item.kind = leoui::RowKind::Card;
      const Task& first = tasks[view.order[0]];
      char due[16];
      leo::formatDueLabel(first.due, today, due, sizeof(due));
      item.value = due[0] == '\0' ? "" : std::string("Due ") + due;
    } else if (row == 1) {
      item.section = "Today";
    }
    items.push_back(std::move(item));
    if (row == 0) addHabits();
  }
  // With nothing open there is no card, but the habits still show.
  if (open == 0) addHabits();
  for (int row = open; row < static_cast<int>(view.order.size()); ++row) {
    Item item = taskItem(view.order[row], row);
    if (row == open) item.section = "Done";
    items.push_back(std::move(item));
  }
}

void LeoActivity::addHabits() {
  // Each part of today's routine and the gym, with its week. Confirm opens it.
  bool first = true;
  if (hasRoutine) {
    for (const int part : leo::partsToday(routine, today)) {
      Item habit;
      habit.what = What::RoutineLink;
      habit.index = part;
      habit.kind = leoui::RowKind::Habit;
      habit.text = routine.parts[part].name;
      leo::routineWeek(routine.parts[part], today, habit.week.data());
      if (first) habit.section = "This week";
      first = false;
      items.push_back(std::move(habit));
    }
  }
  if (hasProgram) {
    Item gym;
    gym.what = What::GymLink;
    gym.kind = leoui::RowKind::Habit;
    gym.text = "Gym";
    leo::trainWeek(program, today, gym.week.data());
    if (first) gym.section = "This week";
    items.push_back(std::move(gym));
  }
}

namespace {
// "3 of 5 this week": days met out of the days the habit is planned for.
std::string weekCount(const std::array<leo::DayMark, 7>& week) {
  int met = 0;
  int planned = 0;
  for (const leo::DayMark mark : week) {
    met += mark == leo::DayMark::Met || mark == leo::DayMark::TodayMet ? 1 : 0;
    planned += mark == leo::DayMark::Off ? 0 : 1;
  }
  char text[32];
  snprintf(text, sizeof(text), "%d of %d this week", met, planned);
  return text;
}
}  // namespace

void LeoActivity::buildList() {
  for (int row = 0; row < static_cast<int>(view.order.size()); ++row) {
    Item item = taskItem(view.order[row], row);
    const leo::Section section = leo::sectionOfRow(view, row);
    if (row == 0 && section != leo::Section::Done) {
      item.section = view.todayCount > 0 ? "Today" : "Later";
    } else if (row > 0 && leo::rowStartsSection(view, row) && section != leo::Section::Today) {
      item.section = leo::sectionName(section);
    } else if (row == 0) {
      item.section = "Done";
    }
    items.push_back(std::move(item));
  }
  Item add;
  add.what = What::AddTask;
  add.kind = leoui::RowKind::Action;
  add.text = "Add a task";
  add.value = "+";
  add.section = "New";
  items.push_back(std::move(add));
}

void LeoActivity::buildNotes() {
  heading = "Notes";
  headingLabel.clear();
  for (size_t i = 0; i < notes.size(); ++i) {
    Item item;
    item.what = What::Note;
    item.index = static_cast<int>(i);
    item.kind = leoui::RowKind::Action;
    item.text = notes[i].title;
    item.detail = notes[i].first;
    // The day it changed. A longer line about it is on its page.
    if (notes[i].about.size() <= 8) item.value = notes[i].about;
    items.push_back(std::move(item));
  }
}

void LeoActivity::buildCalendar() {
  heading = "Calendar";
  headingLabel = events.empty() ? "" : "As your phone had it at the last sync";
  dayNames.clear();
  // The rows point at these: they must not move once the first is in.
  dayNames.reserve(events.size());
  leo::Day day = leo::NO_DATE;
  for (const leo::CalendarEvent& event : events) {
    Item item;
    item.kind = leoui::RowKind::Action;
    item.text = event.title;
    item.value = leo::eventTime(event);
    if (event.day != day) {
      day = event.day;
      char date[16];
      leo::formatLongDate(day, date, sizeof(date));
      const char* near = today == leo::NO_DATE ? "" : day == today ? "Today, " : day == today + 1 ? "Tomorrow, " : "";
      dayNames.push_back(std::string(near) + date);
      item.section = dayNames.back().c_str();
    }
    items.push_back(std::move(item));
  }
}

void LeoActivity::buildRoutine() {
  heading.clear();
  headingLabel.clear();
  partLabels.clear();
  partIndexes.clear();
  if (!hasRoutine) return;
  partIndexes = leo::partsToday(routine, today);
  if (partIndexes.empty()) return;
  if (std::find(partIndexes.begin(), partIndexes.end(), routinePart) == partIndexes.end()) {
    routinePart = partIndexes.front();
  }
  for (const int index : partIndexes) partLabels.push_back(routine.parts[index].name.c_str());

  const leo::RoutinePart& part = routine.parts[routinePart];
  heading = part.name;
  leo::routineWeek(part, today, headingWeek.data());
  headingLabel = today == leo::NO_DATE ? "Every day shown" : weekCount(headingWeek);

  Item switcher;
  switcher.what = What::RoutineSwitch;
  switcher.kind = leoui::RowKind::Segments;
  items.push_back(std::move(switcher));
  for (const int index : leo::itemsToday(part, today)) {
    Item item;
    item.what = What::RoutineItem;
    item.index = index;
    item.text = part.items[index].name;
    item.done = part.items[index].done;
    items.push_back(std::move(item));
  }
}

void LeoActivity::buildTrain() {
  heading.clear();
  headingLabel.clear();
  if (!hasProgram) return;
  const leo::Session& session = program.sessions[program.next];
  heading = session.name;
  leo::trainWeek(program, today, headingWeek.data());
  char label[40];
  if (program.goal > 0) {
    snprintf(label, sizeof(label), "%d of %d this week", program.week, program.goal);
  } else {
    snprintf(label, sizeof(label), "%d this week", program.week);
  }
  headingLabel = label;

  for (int i = 0; i < static_cast<int>(session.exercises.size()); ++i) {
    const leo::Exercise& exercise = session.exercises[i];
    Item item;
    item.what = What::Exercise;
    item.index = i;
    item.text = exercise.name;
    item.detail = exercise.target;
    const std::string& load = leo::effectiveLoad(session, progress, static_cast<size_t>(i));
    item.value = load.empty() ? "set load" : load;
    item.done = i < static_cast<int>(progress.done.size()) && progress.done[i];
    items.push_back(std::move(item));
  }
  Item finish;
  finish.what = What::FinishSession;
  finish.kind = leoui::RowKind::Action;
  finish.text = "Finish session";
  char count[24];
  snprintf(count, sizeof(count), "%d of %d", progress.doneCount(), static_cast<int>(session.exercises.size()));
  finish.value = count;
  finish.section = "Session";
  items.push_back(std::move(finish));
}

void LeoActivity::buildApps() {
  Item phoneSync;
  phoneSync.what = What::PhoneSync;
  phoneSync.kind = leoui::RowKind::Action;
  phoneSync.icon = leoui::Icon::Sync;
  phoneSync.text = "Sync";
  phoneSync.detail = "With Leo on your phone, by Bluetooth";
  items.push_back(std::move(phoneSync));

  Item books;
  books.what = What::Books;
  books.kind = leoui::RowKind::Action;
  books.icon = leoui::Icon::Books;
  books.text = "Books";
  books.detail = "Read, with CrossPoint";
  items.push_back(std::move(books));

  // Always here, notes or none: its page says where they come from.
  Item noteList;
  noteList.what = What::Notes;
  noteList.kind = leoui::RowKind::Action;
  noteList.icon = leoui::Icon::Note;
  noteList.text = "Notes";
  noteList.detail = "What Leo wrote up on your phone";
  items.push_back(std::move(noteList));

  Item calendar;
  calendar.what = What::Calendar;
  calendar.kind = leoui::RowKind::Action;
  calendar.icon = leoui::Icon::Calendar;
  calendar.text = "Calendar";
  calendar.detail = "The next two weeks, from your phone";
  items.push_back(std::move(calendar));

  for (size_t i = 0; i < apps.size(); ++i) {
    Item app;
    app.what = What::App;
    app.index = static_cast<int>(i);
    app.kind = leoui::RowKind::Action;
    app.icon = leoui::iconNamed(apps[i].icon.c_str());
    app.text = apps[i].title;
    app.detail = apps[i].about;
    items.push_back(std::move(app));
  }

  Item settings;
  settings.what = What::Settings;
  settings.kind = leoui::RowKind::Action;
  settings.icon = leoui::Icon::Settings;
  settings.text = "Settings";
  settings.detail = "Pairing, appearance, versions";
  items.push_back(std::move(settings));
}

void LeoActivity::buildSettings() {
  heading = "Settings";
  headingLabel.clear();

  Item phonePair;
  phonePair.what = What::PhonePair;
  phonePair.kind = leoui::RowKind::Action;
  phonePair.section = "Phone";
  phonePair.text = "Pair with phone";
  phonePair.detail = "Once, so the app may sync with this reader";
  items.push_back(std::move(phonePair));

  Item appearance;
  appearance.what = What::Appearance;
  appearance.kind = leoui::RowKind::Action;
  appearance.text = "Appearance";
  appearance.value = dark ? "Dark" : "Light";
  appearance.section = "Reader";
  items.push_back(std::move(appearance));

  Item asleep;
  asleep.what = What::SleepScreen;
  asleep.kind = leoui::RowKind::Action;
  asleep.text = "While asleep";
  asleep.value = hiddenAsleep ? "Show nothing" : "Show the list";
  items.push_back(std::move(asleep));

  Item revision;
  revision.kind = leoui::RowKind::Action;
  revision.text = "List revision";
  char number[16];
  snprintf(number, sizeof(number), "%u", static_cast<unsigned>(rev));
  revision.value = rev == 0 ? "not synced" : number;
  revision.section = "About";
  items.push_back(std::move(revision));

  Item firmware;
  firmware.kind = leoui::RowKind::Action;
  firmware.text = "Firmware";
  firmware.value = CROSSPOINT_VERSION;
  items.push_back(std::move(firmware));
}

void LeoActivity::buildSheet() {
  heading = sheet.title;
  headingLabel = sheet.about;
  // The rows point at the sheet's strings, which outlive them: the sheet
  // changes only in openPage, which clears the rows first.
  for (const leo::AppRow& line : sheet.rows) {
    Item item;
    item.kind = leoui::RowKind::Action;
    item.text = line.text;
    item.detail = line.detail;
    // A long value has no room at the right: the text wraps when selected.
    if (line.value.size() <= 20) {
      item.value = line.value;
    } else {
      item.text += ": " + line.value;
    }
    item.section = line.section.empty() ? nullptr : line.section.c_str();
    items.push_back(std::move(item));
  }
}

// Opens a page inside the Apps tab, or goes back to its list. `index`
// is into `apps` for a sheet, into `notes` for a note.
void LeoActivity::openPage(const Page next, const int index) {
  leo::AppSheet loaded;
  leo::Note loadedNote;
  std::vector<leo::CalendarEvent> loadedEvents;
  if (next == Page::Calendar) leostore::openCalendar(loadedEvents);
  if (next == Page::Sheet) {
    if (index < 0 || index >= static_cast<int>(apps.size()) || !leostore::openApp(apps[index].id, loaded)) {
      showNotice("That app could not be opened. Sync with phone to bring it back.");
      return;
    }
  }
  if (next == Page::Note) {
    if (index < 0 || index >= static_cast<int>(notes.size()) || !leostore::openNote(notes[index].index, loadedNote)) {
      showNotice("That note could not be opened. Check the SD card.");
      return;
    }
  }
  // Back from a note: the list of notes stays where it was.
  const bool backToNotes = page == Page::Note && next == Page::Notes;
  {
    RenderLock lock(*this);
    dropRows();
    sheet = std::move(loaded);
    openedNote = std::move(loadedNote);
    events = std::move(loadedEvents);
    page = next;
    if (next != Page::Note && !backToNotes) {
      selected[TABS] = 0;
      top[TABS].store(0);
    }
    selected[NOTE_SLOT] = 0;
    notePages.store(1);
    if (next == Page::Note) pagesUntilClean = SETTINGS.getRefreshFrequency();
  }
  rebuild();
  requestUpdate();
}

void LeoActivity::rebuild() {
  RenderLock lock(*this);
  leo::buildView(tasks, today, view);
  dropRows();
  switch (tab) {
    case Tab::Today:
      buildToday();
      break;
    case Tab::List:
      buildList();
      break;
    case Tab::Routine:
      buildRoutine();
      break;
    case Tab::Train:
      buildTrain();
      break;
    case Tab::Apps:
    default:
      if (page == Page::Settings) {
        buildSettings();
      } else if (page == Page::Sheet) {
        buildSheet();
      } else if (page == Page::Notes) {
        buildNotes();
      } else if (page == Page::Calendar) {
        buildCalendar();
      } else if (page == Page::Note) {
        // Drawn as text, not rows.
      } else {
        buildApps();
      }
      break;
  }

  // `items` is complete: the rows may point into it now.
  rows.reserve(items.size());
  for (const Item& item : items) {
    leoui::Row row;
    row.kind = item.kind;
    row.text = item.text.c_str();
    row.detail = item.detail.empty() ? nullptr : item.detail.c_str();
    row.value = item.value.empty() ? nullptr : item.value.c_str();
    row.section = item.section;
    row.done = item.done;
    if (item.kind == leoui::RowKind::Habit) row.week = item.week.data();
    if (item.kind == leoui::RowKind::Segments) {
      row.segments = partLabels.data();
      row.segmentCount = static_cast<int>(partLabels.size());
      const auto found = std::find(partIndexes.begin(), partIndexes.end(), routinePart);
      row.activeSegment = found == partIndexes.end() ? 0 : static_cast<int>(found - partIndexes.begin());
    }
    rows.push_back(row);
  }
  if (tab == Tab::Apps && page == Page::List) {
    tiles.reserve(items.size());
    for (const Item& item : items) {
      leoui::Tile tile;
      tile.label = item.text.c_str();
      tile.detail = item.detail.empty() ? nullptr : item.detail.c_str();
      tile.icon = item.icon;
      tiles.push_back(tile);
    }
  }

  char date[16];
  leo::formatLongDate(today, date, sizeof(date));
  snprintf(statusText, sizeof(statusText), "%s",
           status == leostore::Status::ReadOnly     ? "Read-only"
           : status == leostore::Status::Unreadable ? "No list"
           : date[0] != '\0'                        ? date
                                                    : "Clock not set");

  if (noteOpen()) return;  // its slot is a page number
  int& current = selected[slot()];
  const int count = static_cast<int>(items.size());
  current = count == 0 ? 0 : std::max(0, std::min(current, count - 1));
}

// --- input -------------------------------------------------------------------

void LeoActivity::moveSelection(const int delta) {
  if (noteOpen()) {
    // Pages turn one way or the other and stop at the ends.
    const int next = std::max(0, std::min(selected[NOTE_SLOT] + delta, notePages.load() - 1));
    if (next == selected[NOTE_SLOT]) return;
    {
      RenderLock lock(*this);
      selected[NOTE_SLOT] = next;
    }
    requestUpdate();
    return;
  }
  const int count = static_cast<int>(items.size());
  if (count == 0) return;
  {
    RenderLock lock(*this);
    int& current = selected[slot()];
    current = (current + delta + count) % count;
  }
  requestUpdate();
}

void LeoActivity::switchTab(const int delta) {
  {
    RenderLock lock(*this);
    do {
      tab = static_cast<Tab>((tabIndex(tab) + delta + TABS) % TABS);
    } while (!tabShown(tab));
    dropRows();
    page = Page::List;
  }
  rebuild();
  requestUpdate();
}

void LeoActivity::loop() {
  if (popup.handleInput(mappedInput, [this] { requestUpdate(); })) return;

  if (mappedInput.wasLongPressed(MappedInputManager::Button::Confirm, HOLD_FOR_ACTIONS_MS)) {
    openActions();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    activate();
    return;
  }
  // Front left/right change tab; the side buttons move through the rows.
  if (mappedInput.wasPressed(MappedInputManager::Button::Left)) {
    switchTab(-1);
    return;
  }
  if (mappedInput.wasPressed(MappedInputManager::Button::Right)) {
    switchTab(+1);
    return;
  }
  // Leo is the root screen: Back returns to the Today tab and its first move.
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    // An open page closes first: a note to the notes, the rest to the apps.
    if (pageOpen()) {
      openPage(noteOpen() ? Page::Notes : Page::List, -1);
      return;
    }
    if (tab != Tab::Today || selected[0] != 0) {
      {
        RenderLock lock(*this);
        tab = Tab::Today;
        selected[0] = 0;
        dropRows();
      }
      rebuild();
      requestUpdate();
    }
    return;
  }
  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Up}, [this] { moveSelection(-1); });
  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Down}, [this] { moveSelection(+1); });
}

void LeoActivity::activate() {
  const int current = selected[slot()];
  if (popup.isActive() || current < 0 || current >= static_cast<int>(items.size())) return;
  const What what = items[current].what;
  const int index = items[current].index;
  switch (what) {
    case What::Task:
      toggleTask(index);
      break;
    case What::AddTask:
      startAdd();
      break;
    case What::RoutineLink: {
      {
        RenderLock lock(*this);
        tab = Tab::Routine;
        routinePart = index;
        // Land on the first item, past the row of parts.
        selected[tabIndex(Tab::Routine)] = 1;
        dropRows();
      }
      rebuild();
      requestUpdate();
      break;
    }
    case What::GymLink: {
      {
        RenderLock lock(*this);
        tab = Tab::Train;
        dropRows();
      }
      rebuild();
      requestUpdate();
      break;
    }
    case What::RoutineSwitch:
      nextRoutinePart();
      break;
    case What::RoutineItem:
      toggleRoutineItem(index);
      break;
    case What::Appearance: {
      const bool wanted = !dark;
      if (!leostore::setDarkMode(wanted)) {
        showNotice("Could not save. Check the SD card.");
        break;
      }
      edit([&] { dark = wanted; });
      rebuild();
      requestUpdate();
      break;
    }
    case What::SleepScreen: {
      const bool wanted = !hiddenAsleep;
      if (!leostore::setPrivateSleep(wanted)) {
        showNotice("Could not save. Check the SD card.");
        break;
      }
      edit([&] { hiddenAsleep = wanted; });
      rebuild();
      requestUpdate();
      break;
    }
    case What::Exercise:
      toggleExercise(index);
      break;
    case What::FinishSession:
      finishSession();
      break;
    case What::PhoneSync:
    case What::PhonePair: {
      // Ends by restarting the reader, like the WiFi sync.
      const auto mode = items[current].what == What::PhoneSync ? leoble::Mode::Sync : leoble::Mode::Pair;
      if (auto activity = makeUniqueNoThrow<LeoPhoneActivity>(renderer, mappedInput, mode)) {
        startActivityForResult(std::move(activity), nullptr);
      }
      break;
    }
    case What::Phone:
      // File Transfer serves the Leo page at /leo. Leaving it restarts the
      // reader, which comes back up on this screen.
      activityManager.goToFileTransfer();
      break;
    case What::Books:
      activityManager.goHome();
      break;
    case What::Notes:
      openPage(Page::Notes, -1);
      break;
    case What::Note:
      openPage(Page::Note, index);
      break;
    case What::Calendar:
      openPage(Page::Calendar, -1);
      break;
    case What::App:
      openPage(Page::Sheet, index);
      break;
    case What::Settings:
      openPage(Page::Settings, -1);
      break;
    case What::Info:
      break;
  }
}

void LeoActivity::openActions() {
  const int current = selected[slot()];
  if (popup.isActive() || current < 0 || current >= static_cast<int>(items.size())) return;
  if (items[current].what == What::Task) showTaskActions(items[current].index);
  if (items[current].what == What::Exercise) showLoadOptions(items[current].index);
}

void LeoActivity::showNotice(const char* message) {
  static const char* const OK[] = {"OK"};
  popup.showMessage("Leo", message, OK, 1, 0, [this](int) { requestUpdate(); });
  requestUpdate();
}

// --- tasks -------------------------------------------------------------------

void LeoActivity::toggleTask(const int taskIndex) {
  if (taskIndex < 0 || taskIndex >= static_cast<int>(tasks.size()) || !canEdit()) return;
  edit([&] {
    Task& task = tasks[taskIndex];
    leo::setDone(task, !task.done, today);
    // A finished task no longer needs its place in Today.
    if (task.done) {
      task.pinned = false;
      task.lead = false;
    }
  });
  commitTasks();
}

void LeoActivity::startAdd() {
  if (!canEdit()) return;
  if (tasks.size() >= leo::MAX_TASKS) {
    showNotice("The list is full. Finish or delete something first.");
    return;
  }
  auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, "New task (add @fri or @11-20)", "",
                                                           leo::MAX_TEXT_BYTES, InputType::Text);
  if (!keyboard) {
    LOG_ERR("LEO", "OOM: keyboard");
    return;
  }
  startActivityForResult(std::move(keyboard), [this](const ActivityResult& result) {
    if (result.isCancelled) return;
    Task task;
    if (!leo::parseQuickAdd(std::get<KeyboardResult>(result.data).text, today, task)) return;
    edit([&] { tasks.push_back(std::move(task)); });
    commitTasks();
  });
}

void LeoActivity::showTaskActions(const int taskIndex) {
  if (taskIndex < 0 || taskIndex >= static_cast<int>(tasks.size()) || popup.isActive() || !canEdit()) return;
  const Task& task = tasks[taskIndex];
  if (task.done) {
    static const char* const OPTIONS[] = {"Reopen", "Delete"};
    popup.show("Task", task.text.c_str(), OPTIONS, 2, 0, [this, taskIndex](const int choice) {
      if (choice == 0) toggleTask(taskIndex);
      if (choice == 1) confirmDelete(taskIndex);
    });
  } else {
    const char* const options[] = {task.pinned ? "Take out of Today" : "Put in Today", "Due date", "Edit", "Delete"};
    popup.show("Task", task.text.c_str(), options, 4, 0, [this, taskIndex](const int choice) {
      if (taskIndex >= static_cast<int>(tasks.size())) return;
      switch (choice) {
        case 0:
          edit([&] { tasks[taskIndex].pinned = !tasks[taskIndex].pinned; });
          commitTasks();
          break;
        case 1:
          showDueOptions(taskIndex);
          break;
        case 2:
          startEdit(taskIndex);
          break;
        case 3:
          confirmDelete(taskIndex);
          break;
        default:
          break;
      }
    });
  }
  requestUpdate();
}

void LeoActivity::showDueOptions(const int taskIndex) {
  // Row 0 clears the date and the last row opens the keyboard; between them
  // are the coming days, which need the clock.
  std::vector<std::string> labels;
  labels.emplace_back("No date");
  const int days = today == leo::NO_DATE ? 0 : DUE_PICKER_DAYS;
  for (int offset = 0; offset < days; ++offset) {
    if (offset == 0) {
      labels.emplace_back("Today");
    } else if (offset == 1) {
      labels.emplace_back("Tomorrow");
    } else {
      char buf[16];
      leo::formatLongDate(today + offset, buf, sizeof(buf));
      labels.emplace_back(buf);
    }
  }
  labels.emplace_back("Type a date");

  std::vector<const char*> options;
  options.reserve(labels.size());
  for (const std::string& label : labels) options.push_back(label.c_str());

  popup.show("Due date", options.data(), static_cast<int>(options.size()), days > 0 ? 1 : 0,
             [this, taskIndex, days](const int choice) {
               if (taskIndex >= static_cast<int>(tasks.size())) return;
               if (choice == days + 1) {
                 startTypedDue(taskIndex);
                 return;
               }
               edit([&] { tasks[taskIndex].due = choice == 0 ? leo::NO_DATE : today + (choice - 1); });
               commitTasks();
             });
  requestUpdate();
}

void LeoActivity::startTypedDue(const int taskIndex) {
  const char* prompt = today == leo::NO_DATE ? "Due date  (2026-11-20)" : "Due date  (11-20, fri, 2026-11-20)";
  auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, prompt, "", 10, InputType::Text);
  if (!keyboard) {
    LOG_ERR("LEO", "OOM: keyboard");
    return;
  }
  startActivityForResult(std::move(keyboard), [this, taskIndex](const ActivityResult& result) {
    if (result.isCancelled || taskIndex >= static_cast<int>(tasks.size())) return;
    const leo::Day due = leo::parseLooseDate(std::get<KeyboardResult>(result.data).text, today);
    if (due == leo::NO_DATE) {
      showNotice("That date could not be read. Nothing changed.");
      return;
    }
    edit([&] { tasks[taskIndex].due = due; });
    commitTasks();
  });
}

void LeoActivity::startEdit(const int taskIndex) {
  auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, "Edit task", tasks[taskIndex].text,
                                                           leo::MAX_TEXT_BYTES, InputType::Text);
  if (!keyboard) {
    LOG_ERR("LEO", "OOM: keyboard");
    return;
  }
  startActivityForResult(std::move(keyboard), [this, taskIndex](const ActivityResult& result) {
    if (result.isCancelled || taskIndex >= static_cast<int>(tasks.size())) return;
    std::string text = leo::sanitizeText(std::get<KeyboardResult>(result.data).text);
    if (text.empty()) return;
    edit([&] { tasks[taskIndex].text = std::move(text); });
    commitTasks();
  });
}

void LeoActivity::confirmDelete(const int taskIndex) {
  if (taskIndex < 0 || taskIndex >= static_cast<int>(tasks.size())) return;
  static const char* const OPTIONS[] = {"Keep", "Delete"};
  popup.show("Delete this task?", tasks[taskIndex].text.c_str(), OPTIONS, 2, 0, [this, taskIndex](const int choice) {
    if (choice != 1 || taskIndex >= static_cast<int>(tasks.size())) return;
    edit([&] {
      if (tasks[taskIndex].id.empty()) {
        tasks.erase(tasks.begin() + taskIndex);
      } else {
        // Leo's server knows this task: keep a "[-]" line so the next sync
        // tells it, instead of the task quietly coming back.
        tasks[taskIndex].deleted = true;
        tasks[taskIndex].pinned = false;
        tasks[taskIndex].lead = false;
      }
    });
    commitTasks();
  });
  requestUpdate();
}

// --- routine -----------------------------------------------------------------

void LeoActivity::toggleRoutineItem(const int item) {
  if (!hasRoutine || routinePart < 0 || routinePart >= static_cast<int>(routine.parts.size())) return;
  if (item < 0 || item >= static_cast<int>(routine.parts[routinePart].items.size())) return;
  edit([&] {
    leo::RoutineItem& entry = routine.parts[routinePart].items[item];
    entry.done = !entry.done;
    // The ticks belong to the day the first one was made.
    if (routine.day == leo::NO_DATE) routine.day = today;
  });
  const bool saved = leostore::saveRoutine(routine);
  rebuild();
  if (!saved) showNotice("Could not save. Check the SD card.");
  requestUpdate();
}

void LeoActivity::nextRoutinePart() {
  if (partIndexes.size() < 2) return;
  const auto found = std::find(partIndexes.begin(), partIndexes.end(), routinePart);
  const size_t position = found == partIndexes.end() ? 0 : static_cast<size_t>(found - partIndexes.begin());
  const int next = partIndexes[(position + 1) % partIndexes.size()];
  edit([&] { routinePart = next; });
  rebuild();
  requestUpdate();
}

// --- training ----------------------------------------------------------------

void LeoActivity::toggleExercise(const int exercise) {
  if (!hasProgram || exercise < 0 || exercise >= static_cast<int>(progress.done.size())) return;
  edit([&] {
    progress.done[exercise] = !progress.done[exercise];
    // The session belongs to the day its first exercise was marked.
    if (progress.day == leo::NO_DATE) progress.day = today;
  });
  const bool saved = leostore::saveProgress(progress);
  rebuild();
  if (!saved) showNotice("Could not save. Check the SD card.");
  requestUpdate();
}

void LeoActivity::showLoadOptions(const int exercise) {
  if (!hasProgram || exercise < 0 || exercise >= static_cast<int>(progress.loads.size()) || popup.isActive()) return;
  const leo::Session& session = program.sessions[program.next];
  static const char* const OPTIONS[] = {"+5", "-5", "+10", "-10"};
  static const int STEPS[] = {5, -5, 10, -10};
  const std::string& load = leo::effectiveLoad(session, progress, static_cast<size_t>(exercise));
  const std::string headline = session.exercises[exercise].name + (load.empty() ? "" : "  " + load);
  popup.show("Load", headline.c_str(), OPTIONS, 4, 0, [this, exercise](const int choice) {
    if (!hasProgram || choice < 0 || choice > 3 || exercise >= static_cast<int>(progress.loads.size())) return;
    const leo::Session& current = program.sessions[program.next];
    const std::string changed =
        leo::adjustLoad(leo::effectiveLoad(current, progress, static_cast<size_t>(exercise)), STEPS[choice]);
    edit([&] { progress.loads[exercise] = changed; });
    const bool saved = leostore::saveProgress(progress);
    rebuild();
    if (!saved) showNotice("Could not save. Check the SD card.");
    requestUpdate();
  });
  requestUpdate();
}

void LeoActivity::finishSession() {
  if (!hasProgram) return;
  if (progress.doneCount() == 0) {
    showNotice("Mark at least one exercise first. A short session still counts.");
    return;
  }
  const leo::Session& session = program.sessions[program.next];
  if (!leostore::finishSession(session, progress)) {
    showNotice("Could not save the session. Check the SD card.");
    return;
  }
  reload();
  {
    RenderLock lock(*this);
    selected[tabIndex(Tab::Train)] = 0;
  }
  static char message[80];
  snprintf(message, sizeof(message), "Logged. Next up: %s.",
           hasProgram ? program.sessions[program.next].name.c_str() : "the next session");
  showNotice(message);
}

// --- drawing -----------------------------------------------------------------

void LeoActivity::render(RenderLock&&) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int current = slot();

  renderer.clearScreen();
  GfxCanvas canvas(renderer);
  leoui::Frame frame;
  frame.tab = tab;
  frame.status = statusText;
  frame.footerHeight = metrics.buttonHintsHeight + FOOTER_EXTRA;
  frame.battery = powerManager.getBatteryPercentage();
  for (int i = 0; i < TABS; ++i) frame.shown[i] = tabShown(static_cast<Tab>(i));
  leoui::Area area = leoui::drawFrame(canvas, frame);

  bool showRows = true;
  if (tab == Tab::Today) {
    area = leoui::drawNote(canvas, area, "Leo", note.c_str(), 3);
    if (note.empty()) {
      // With no line from Leo the card comes first: keep it off the tab strip.
      area.y += 14;
      area.h -= 14;
    }
    if (rows.empty()) {
      leoui::drawEmpty(canvas, area, "All clear", "Nothing is open. Add a task from the To-do tab.");
      showRows = false;
    }
  } else if (noteOpen()) {
    notePages.store(leoui::drawNotePage(canvas, area, openedNote, selected[NOTE_SLOT]));
    showRows = false;
  } else if (tab == Tab::Routine) {
    if (rows.empty()) {
      leoui::drawEmpty(canvas, area, "No routine yet",
                       hasRoutine ? "Nothing is set for today." : "Sync with phone to load your routine.");
      showRows = false;
    } else {
      area = leoui::drawHeading(canvas, area, heading.c_str(), headingLabel.c_str(),
                                today == leo::NO_DATE ? nullptr : headingWeek.data());
    }
  } else if (tab == Tab::Train) {
    if (!hasProgram) {
      leoui::drawEmpty(canvas, area, "No plan yet", "Sync with phone to load your training plan.");
      showRows = false;
    } else {
      area = leoui::drawHeading(canvas, area, heading.c_str(), headingLabel.c_str(),
                                today == leo::NO_DATE ? nullptr : headingWeek.data());
    }
  } else if (tab == Tab::Apps && page != Page::List) {
    area = leoui::drawPageHead(canvas, area, "Apps", heading.c_str(), headingLabel.c_str());
    if (rows.empty()) {
      if (page == Page::Notes) {
        leoui::drawEmpty(canvas, area, "No notes yet", "Sync with the Leo app, 1.7.0 or later, to bring yours here.");
      } else if (page == Page::Calendar) {
        leoui::drawEmpty(canvas, area, "Nothing coming up",
                         "If your phone has events, let the Leo app read your calendars, then sync.");
      } else {
        leoui::drawEmpty(canvas, area, "Nothing here yet",
                         "Add rows to it in the Leo app, on the Work tab, then sync.");
      }
      showRows = false;
    }
  }
  if (tab == Tab::Apps && page == Page::List && !tiles.empty()) {
    const leoui::RowsResult drawn = leoui::drawTiles(canvas, area, tiles.data(), static_cast<int>(tiles.size()),
                                                     selected[current], top[current].load());
    top[current].store(drawn.top);
    visibleRows.store(drawn.visible);
  } else if (showRows && !rows.empty()) {
    const leoui::RowsResult drawn = leoui::drawRows(canvas, area, rows.data(), static_cast<int>(rows.size()),
                                                    selected[current], top[current].load());
    top[current].store(drawn.top);
    visibleRows.store(drawn.visible);
  }

  const What what = selected[current] >= 0 && selected[current] < static_cast<int>(items.size())
                        ? items[selected[current]].what
                        : What::Info;
  const char* confirm = what == What::Task || what == What::Exercise || what == What::RoutineItem ? "Done"
                        : what == What::RoutineSwitch || what == What::Appearance || what == What::SleepScreen
                            ? "Change"
                        : what == What::Info ? ""
                                             : "Open";
  if (popup.isActive()) {
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    popup.render(renderer);
  } else {
    const char* back = !pageOpen() ? "Today" : noteOpen() ? "Notes" : "Apps";
    const auto labels = mappedInput.mapLabels(back, confirm, "< Tab", "Tab >");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  }
  // Dark mode: the finished frame, popup and hints included, white on black.
  if (dark) renderer.invertScreen();

  if (noteOpen() && !cleanFirstPaint) {
    // A note is read page after page, like a book: clean the screen as often.
    ReaderUtils::displayWithRefreshCycle(renderer, pagesUntilClean);
    return;
  }
  renderer.displayBuffer(cleanFirstPaint ? HalDisplay::HALF_REFRESH : HalDisplay::FAST_REFRESH);
  cleanFirstPaint = false;
}
