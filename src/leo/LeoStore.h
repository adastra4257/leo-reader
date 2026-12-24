#pragma once

#include <LeoApps.h>
#include <LeoCalendar.h>
#include <LeoNotes.h>
#include <LeoRoutine.h>
#include <LeoTodo.h>
#include <LeoTrain.h>

#include <string>
#include <vector>

// Leo's files on the SD card, all under /leo:
//   todo.txt    the list (see LeoTodo.h for the format)
//   todo.bak    the list as it was before the last save
//   inbox.txt   new tasks left by the phone page or dropped in by hand;
//               merged into the list and then removed
//   done.txt    archive of finished tasks, append-only
//   note.txt    Leo's line for today, from the last sync
//   routine.txt      the week's routine and today's ticks
//   routine-log.txt  ticks from earlier days the server has not heard of yet
//   calendar.txt     the coming days, from the phone's calendars, as they arrived
//   ui.txt           how the reader looks ("dark=1", "sleep=private")
//   last-server.txt  the address Leo last answered at, tried when the
//                    search finds nothing
//   train.txt        the training program, from the last sync
//   train-state.txt  the session in progress
//   train-log.txt    finished sessions the server has not heard of yet
//   config.txt  optional "key=value" lines: "token" for syncing with Leo
//               ("server" too, to name its address outright), "tz" for a
//               POSIX timezone rule
namespace leostore {

constexpr const char* DIR = "/leo";
constexpr const char* TODO_PATH = "/leo/todo.txt";
constexpr const char* TODO_TMP_PATH = "/leo/todo.tmp";
constexpr const char* TODO_BAK_PATH = "/leo/todo.bak";
constexpr const char* INBOX_PATH = "/leo/inbox.txt";
constexpr const char* DONE_PATH = "/leo/done.txt";
constexpr const char* CONFIG_PATH = "/leo/config.txt";
constexpr const char* NOTE_PATH = "/leo/note.txt";
constexpr const char* ROUTINE_PATH = "/leo/routine.txt";
constexpr const char* ROUTINE_LOG_PATH = "/leo/routine-log.txt";
constexpr const char* UI_PATH = "/leo/ui.txt";
constexpr const char* LAST_SERVER_PATH = "/leo/last-server.txt";
constexpr const char* TRAIN_PATH = "/leo/train.txt";
constexpr const char* TRAIN_STATE_PATH = "/leo/train-state.txt";
constexpr const char* TRAIN_LOG_PATH = "/leo/train-log.txt";
constexpr const char* APPS_DIR = "/leo/apps";
constexpr const char* NOTES_DIR = "/leo/notes";
constexpr const char* CALENDAR_PATH = "/leo/calendar.txt";
constexpr const char* NOTES_KEY_PATH = "/leo/notes-key.txt";

struct Config {
  // Optional base address of Leo's server, e.g. "http://192.168.1.20:8377".
  // Normally left out: the reader finds Leo on whatever network it is on.
  std::string server;
  // The shared secret. Its presence is what makes this reader Leo's.
  std::string token;
  std::string tz;
  bool hasServer() const { return !token.empty(); }
};

// Reads /leo/config.txt. Missing file or keys give empty values.
Config loadConfig();

// Writes `token` into /leo/config.txt, keeping its other lines. Used when a
// phone is paired with a reader that has no token yet.
bool saveToken(const std::string& token);

// The address Leo last answered at ("http://172.16.31.120:8377"), or empty.
std::string lastServer();
void rememberServer(const std::string& server);

enum class Status : uint8_t {
  Ok,
  // No SD card, or the list could not be read. Nothing is shown or saved.
  Unreadable,
  // The list was read but is too large to rewrite safely; it is shown
  // read-only so nothing in it can be lost.
  ReadOnly,
};

// Local calendar day, or leo::NO_DATE while the clock has never been set.
leo::Day today();

// Sets the system clock from a Unix time supplied by the phone page. Returns
// false, changing nothing, when the value is outside 2025-2100.
bool setClock(long long epochSeconds);

// Sets the timezone Leo's dates use. Call once at boot.
void applyTimezone();

// Reads the list, merges the inbox, and writes the result back when anything
// changed. `rev` receives the server revision the list came from (0 if none).
// Finished tasks are archived here only when no server is configured; with a
// server, the next sync clears them, after the server has heard they are done.
Status open(std::vector<leo::Task>& tasks, uint32_t& rev);

// Reads the list as it is on the card, changing nothing.
Status load(std::vector<leo::Task>& tasks, uint32_t& rev);

// Writes the whole list: to a temporary file first, then swapped in, with the
// previous list kept as todo.bak. Returns false when the write failed; the
// list on the card is then unchanged. `rev` must be the value open() gave, or
// the next sync cannot tell what changed here.
bool save(const std::vector<leo::Task>& tasks, uint32_t rev);

// The list as uploaded to Leo's server: exactly what is on the card.
bool readForUpload(std::string& content);

// Stores a complete, already-validated sync reply: the list, the note, the
// clock, and the notes, calendar, apps, routine and training program found in `raw` (the
// reply as received). Returns false if the list could not be saved; the notes,
// calendar and apps may be in place then, and nothing else is changed.
bool applySync(const leo::SyncReply& reply, std::string raw);

// The training program and the session in progress. `program.next` and
// `program.week` already count sessions finished here since the last sync.
// A session left part-done on an earlier day is closed and recorded first.
// Returns false when no program has been synced yet.
bool openTraining(leo::Program& program, leo::Progress& progress);

// The routine, moved to today: ticks from an earlier day are filed for the
// next sync and cleared. Returns false when no routine has been synced yet.
bool openRoutine(leo::Routine& routine);

// Stores the routine with its ticks.
bool saveRoutine(const leo::Routine& routine);

// Hour of the day (0-23), or -1 while the clock has never been set.
int hourNow();

// Dark mode: white on black. Kept on the card.
bool darkMode();
bool setDarkMode(bool dark);

// The sleep screen shows the list until the person turns that off (Apps,
// Settings): then it says only that the reader is asleep. Kept on the card.
bool privateSleep();
bool setPrivateSleep(bool hidden);

// Stores the session in progress.
bool saveProgress(const leo::Progress& progress);

// Records the session as done, for the next sync, and clears the progress.
bool finishSession(const leo::Session& session, const leo::Progress& progress);

// Leo's note from the last sync, or empty.
std::string readNote();

// --- apps: sheets the phone keeps filled (lib/Leo/LeoApps.h) ---

// A note on the card, for Notes in Apps: its title, the line about it (when it
// was last changed) and the first words of it.
struct NoteEntry {
  size_t index = 0;
  std::string title;
  std::string about;
  std::string first;
};
// The notes from the last sync, in the phone's order.
void listNotes(std::vector<NoteEntry>& out);
bool openNote(size_t index, leo::Note& out);

// The events from the last sync, from today on. False when there are none here.
bool openCalendar(std::vector<leo::CalendarEvent>& out);

struct AppEntry {
  std::string id;
  std::string title;
  std::string about;
  // The name of its icon on the Apps tab; empty for none.
  std::string icon;
};

// The apps on the card, by title. Empty when there are none.
void listApps(std::vector<AppEntry>& out);
// False when the app's file is missing or unreadable.
bool openApp(const std::string& id, leo::AppSheet& out);

// Appends one task line to the inbox. Safe at any time.
bool appendInbox(const std::string& line);

}  // namespace leostore
