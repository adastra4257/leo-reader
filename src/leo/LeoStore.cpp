#include "LeoStore.h"

#include <HalClock.h>
#include <HalStorage.h>
#include <Logging.h>
#include <TrustedTime.h>
#include <sys/time.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <ctime>

using leo::Task;

namespace leostore {

namespace {

// Larger than MAX_TASKS full-length lines, so a readable list never trips it.
constexpr size_t MAX_FILE_BYTES = 96 * 1024;
constexpr size_t MAX_INBOX_BYTES = 16 * 1024;
// US Central: where the reader lives. Override with tz= in /leo/config.txt.
constexpr const char* DEFAULT_TZ = "CST6CDT,M3.2.0,M11.1.0";

bool readWhole(const char* path, const size_t cap, std::string& out) {
  out.clear();
  if (!Storage.exists(path)) return false;
  return Storage.readFileToString("LEO", std::string(path), cap, out);
}

bool writeWhole(const char* path, const char* data, const size_t size) {
  HalFile file;
  if (!Storage.openFileForWrite("LEO", path, file)) return false;
  const size_t written = file.write(data, size);
  file.flush();
  const bool closed = file.close();
  return written == size && closed;
}

bool writeWhole(const char* path, const std::string& content) {
  return writeWhole(path, content.data(), content.size());
}

bool appendTo(const char* path, const std::string& content) {
  if (content.empty()) return true;
  Storage.ensureDirectoryExists(DIR);
  HalFile file = Storage.open(path, O_WRONLY | O_CREAT | O_APPEND);
  if (!file) return false;
  const size_t written = file.write(content.data(), content.size());
  file.flush();
  const bool closed = file.close();
  return written == content.size() && closed;
}

std::string appPath(const std::string& id) { return std::string(APPS_DIR) + "/" + id + ".txt"; }

// Ids of the app files on the card: "<id>.txt" with a valid id.
void appIds(std::vector<std::string>& out) {
  out.clear();
  if (!Storage.ready() || !Storage.exists(APPS_DIR)) return;
  auto dir = Storage.open(APPS_DIR);
  if (!dir || !dir.isDirectory()) return;
  char name[leo::MAX_APP_ID_BYTES + 8];
  for (auto file = dir.openNextFile(); file && out.size() < leo::MAX_APPS; file = dir.openNextFile()) {
    if (file.isDirectory()) continue;
    name[0] = '\0';
    file.getName(name, sizeof(name));
    const size_t length = strlen(name);
    if (length <= 4 || strcmp(name + length - 4, ".txt") != 0) continue;
    std::string id(name, length - 4);
    if (leo::validAppId(id)) out.push_back(std::move(id));
  }
  dir.close();
}

// Makes the card's apps exactly `apps`, found in `raw`. Best effort: a file that cannot be
// written is logged and the rest go on.
void replaceApps(const std::string& raw, const std::vector<leo::AppFile>& apps) {
  std::vector<std::string> onCard;
  appIds(onCard);
  for (const std::string& id : onCard) {
    const bool kept = std::any_of(apps.begin(), apps.end(), [&](const leo::AppFile& app) { return app.id == id; });
    if (!kept) Storage.remove(appPath(id).c_str());
  }
  if (apps.empty()) return;
  Storage.ensureDirectoryExists(APPS_DIR);
  for (const leo::AppFile& app : apps) {
    if (!writeWhole(appPath(app.id).c_str(), raw.data() + app.text.at, app.text.size)) {
      LOG_ERR("LEO", "Could not write app %s", app.id.c_str());
    }
  }
}

// Notes are kept by their place in the list the phone sent: 01.txt is the first.
std::string notePath(const size_t index) {
  char path[40];
  snprintf(path, sizeof(path), "%s/%02u.txt", NOTES_DIR, static_cast<unsigned>(index + 1));
  return path;
}

// Makes the card's notes exactly the ones in `raw`. The key goes first and
// comes back last: cut off in between, the next sync brings the notes again.
void replaceNotes(const std::string& raw, const std::string& key, const std::vector<leo::Span>& notes) {
  Storage.remove(NOTES_KEY_PATH);
  if (!notes.empty()) Storage.ensureDirectoryExists(NOTES_DIR);
  // From the last down: 01.txt with no key is how an unfinished set is known.
  for (size_t i = leo::MAX_NOTES; i > notes.size(); --i) {
    const std::string path = notePath(i - 1);
    if (Storage.exists(path.c_str())) Storage.remove(path.c_str());
  }
  bool whole = true;
  for (size_t i = 0; i < notes.size(); ++i) {
    if (!writeWhole(notePath(i).c_str(), raw.data() + notes[i].at, notes[i].size)) {
      LOG_ERR("LEO", "Could not write note %u", static_cast<unsigned>(i + 1));
      whole = false;
    }
  }
  if (whole) writeWhole(NOTES_KEY_PATH, key + "\n");
}

// Reads todo.txt. When it is missing, a save was interrupted between its two
// renames: todo.tmp is then the complete new list (it is only swapped in after
// reading back correctly) and todo.bak the one before it.
Status readList(std::vector<Task>& tasks, uint32_t& rev) {
  tasks.clear();
  rev = 0;
  if (!Storage.ready()) return Status::Unreadable;

  const bool hasMain = Storage.exists(TODO_PATH);
  const bool hasBackup = Storage.exists(TODO_BAK_PATH);
  const bool hasPending = !hasMain && Storage.exists(TODO_TMP_PATH);
  if (!hasMain && !hasBackup && !hasPending) return Status::Ok;  // first run: an empty list

  std::string content;
  for (const char* path : {TODO_PATH, TODO_TMP_PATH, TODO_BAK_PATH}) {
    if (path == TODO_TMP_PATH && !hasPending) continue;
    if (!Storage.exists(path)) continue;
    HalFile probe;
    if (!Storage.openFileForRead("LEO", path, probe)) continue;
    const size_t size = probe.fileSize();
    probe.close();
    if (size == 0) {
      // An empty todo.txt beside a backup is a failed write, not a cleared list.
      if (path != TODO_BAK_PATH && hasBackup) continue;
      return Status::Ok;
    }
    if (size > MAX_FILE_BYTES) {
      LOG_ERR("LEO", "%s is too large (%u bytes)", path, static_cast<unsigned>(size));
      return Status::Unreadable;
    }
    if (!readWhole(path, MAX_FILE_BYTES, content)) continue;
    if (path != TODO_PATH) LOG_ERR("LEO", "todo.txt unusable; using %s", path);
    return leo::parseFile(content, tasks, &rev) ? Status::Ok : Status::ReadOnly;
  }
  return Status::Unreadable;
}

}  // namespace

int hourNow() {
  const int64_t now = trustedtime::trustedNow();
  if (now == 0) return -1;
  const time_t t = static_cast<time_t>(now);
  struct tm local{};
  localtime_r(&t, &local);
  return local.tm_hour;
}

namespace {

bool uiHas(const char* setting) {
  std::string text;
  return Storage.ready() && readWhole(UI_PATH, 64, text) && text.find(setting) != std::string::npos;
}

// Both settings are written each time: the file is short, and one must not lose the other.
bool saveUi(const bool dark, const bool hidden) {
  if (!Storage.ready()) return false;
  Storage.ensureDirectoryExists(DIR);
  return writeWhole(UI_PATH, std::string(dark ? "dark=1\n" : "dark=0\n") + (hidden ? "sleep=private\n" : ""));
}

}  // namespace

bool darkMode() { return uiHas("dark=1"); }
bool setDarkMode(const bool dark) { return saveUi(dark, privateSleep()); }

bool privateSleep() { return uiHas("sleep=private"); }
bool setPrivateSleep(const bool hidden) { return saveUi(darkMode(), hidden); }

bool saveToken(const std::string& token) {
  if (!Storage.ready() || token.empty()) return false;
  std::string text;
  readWhole(CONFIG_PATH, 2048, text);
  std::string out;
  bool replaced = false;
  size_t pos = 0;
  while (pos < text.size()) {
    size_t eol = text.find('\n', pos);
    if (eol == std::string::npos) eol = text.size();
    std::string line = text.substr(pos, eol - pos);
    size_t start = 0;
    while (start < line.size() && (line[start] == ' ' || line[start] == '\t')) ++start;
    if (line.compare(start, 6, "token=") == 0) {
      if (!replaced) out += "token=" + token + "\n";
      replaced = true;
    } else if (!line.empty()) {
      out += line + "\n";
    }
    pos = eol + 1;
  }
  if (!replaced) out += "token=" + token + "\n";
  Storage.ensureDirectoryExists(DIR);
  return writeWhole(CONFIG_PATH, out);
}

std::string lastServer() {
  std::string text;
  if (!Storage.ready() || !readWhole(LAST_SERVER_PATH, 128, text)) return std::string();
  while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' ')) text.pop_back();
  return text.rfind("http://", 0) == 0 || text.rfind("https://", 0) == 0 ? text : std::string();
}

void rememberServer(const std::string& server) {
  if (server.empty() || server == lastServer() || !Storage.ready()) return;
  Storage.ensureDirectoryExists(DIR);
  writeWhole(LAST_SERVER_PATH, server + "\n");
}

leo::Day today() {
  const int64_t now = trustedtime::trustedNow();
  if (now == 0) return leo::NO_DATE;
  const time_t t = static_cast<time_t>(now);
  struct tm local{};
  localtime_r(&t, &local);
  return leo::daysFromCivil(local.tm_year + 1900, local.tm_mon + 1, local.tm_mday);
}

bool setClock(const long long epochSeconds) {
  // Same plausibility window as TrustedTime: 2025-01-01 to 2100-01-01 UTC.
  if (epochSeconds < 1735689600LL || epochSeconds > 4102444800LL) return false;
  const timeval tv = {static_cast<time_t>(epochSeconds), 0};
  settimeofday(&tv, nullptr);
  trustedtime::note();  // persist, so the date survives a power-off
  return true;
}

Config loadConfig() {
  Config config;
  std::string text;
  if (!Storage.ready() || !readWhole(CONFIG_PATH, 2048, text)) return config;
  size_t pos = 0;
  while (pos < text.size()) {
    size_t eol = text.find('\n', pos);
    if (eol == std::string::npos) eol = text.size();
    std::string line = text.substr(pos, eol - pos);
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) line.pop_back();
    size_t start = 0;
    while (start < line.size() && (line[start] == ' ' || line[start] == '\t')) ++start;
    const size_t equals = line.find('=', start);
    if (equals != std::string::npos && line[start] != '#') {
      const std::string key = line.substr(start, equals - start);
      std::string value = line.substr(equals + 1);
      if (key == "server") {
        // No trailing slash: paths are appended as "/reader/sync".
        while (!value.empty() && value.back() == '/') value.pop_back();
        config.server = value;
      } else if (key == "token") {
        config.token = value;
      } else if (key == "tz") {
        config.tz = value;
      }
    }
    pos = eol + 1;
  }
  return config;
}

void applyTimezone() {
  const std::string tz = loadConfig().tz;
  // A reader with a real clock has its own timezone setting; leave it alone
  // unless the config file asks otherwise.
  if (tz.empty() && halClock.isAvailable()) return;
  setenv("TZ", tz.empty() ? DEFAULT_TZ : tz.c_str(), 1);
  tzset();
}

Status load(std::vector<Task>& tasks, uint32_t& rev) { return readList(tasks, rev); }

bool save(const std::vector<Task>& tasks, const uint32_t rev) {
  if (!Storage.ready()) return false;
  Storage.ensureDirectoryExists(DIR);
  const std::string content = leo::serializeFile(tasks, rev);

  if (!writeWhole(TODO_TMP_PATH, content)) {
    LOG_ERR("LEO", "Could not write todo.tmp");
    Storage.remove(TODO_TMP_PATH);
    return false;
  }
  // Read the temporary file back before it replaces anything.
  std::string check;
  if (!readWhole(TODO_TMP_PATH, MAX_FILE_BYTES, check) || check != content) {
    LOG_ERR("LEO", "todo.tmp did not read back as written");
    Storage.remove(TODO_TMP_PATH);
    return false;
  }
  check = std::string();

  if (Storage.exists(TODO_PATH)) {
    Storage.remove(TODO_BAK_PATH);
    if (!Storage.rename(TODO_PATH, TODO_BAK_PATH)) {
      LOG_ERR("LEO", "Could not move todo.txt to todo.bak");
      Storage.remove(TODO_TMP_PATH);
      return false;
    }
  }
  if (!Storage.rename(TODO_TMP_PATH, TODO_PATH)) {
    // todo.bak still holds the previous list and readList() falls back to it.
    LOG_ERR("LEO", "Could not move todo.tmp to todo.txt");
    return false;
  }
  return true;
}

Status open(std::vector<Task>& tasks, uint32_t& rev) {
  const Status status = readList(tasks, rev);
  if (status != Status::Ok) return status;

  const leo::Day now = today();
  bool changed = false;

  std::string inboxText;
  bool inboxPresent = false;
  if (Storage.exists(INBOX_PATH)) {
    inboxPresent = readWhole(INBOX_PATH, MAX_INBOX_BYTES, inboxText);
    if (!inboxPresent) LOG_ERR("LEO", "inbox.txt is unreadable or too large; left in place");
  }
  if (inboxPresent) {
    std::vector<Task> incoming;
    size_t pos = 0;
    while (pos < inboxText.size()) {
      size_t eol = inboxText.find('\n', pos);
      if (eol == std::string::npos) eol = inboxText.size();
      Task task;
      if (leo::parseInboxLine(inboxText.substr(pos, eol - pos), now, task)) incoming.push_back(std::move(task));
      pos = eol + 1;
    }
    if (leo::mergeTasks(tasks, incoming) > 0) changed = true;
  }

  std::string archive;
  const std::vector<Task> beforeArchive = tasks;
  // With a server, a finished task stays until the server has been told.
  if (!loadConfig().hasServer() && leo::archiveDone(tasks, now, archive) > 0) {
    // Archive first: if the save below fails, the tasks are still in the list
    // and get archived again next time, which only repeats a line in done.txt.
    if (appendTo(DONE_PATH, archive)) {
      changed = true;
    } else {
      tasks = beforeArchive;
    }
  }

  if (changed && !save(tasks, rev)) {
    // Show what is on the card rather than a list that was never stored.
    return readList(tasks, rev);
  }
  // The inbox goes only after its tasks are safely in the list. If power is
  // lost before this line, the next merge finds them already present.
  if (inboxPresent) Storage.remove(INBOX_PATH);
  return Status::Ok;
}

bool readForUpload(std::string& content) {
  content.clear();
  std::vector<Task> tasks;
  uint32_t rev = 0;
  // Through open(): the inbox is merged first, and a list that cannot be read
  // or is over capacity is not uploaded as if it were whole.
  if (open(tasks, rev) != Status::Ok) return false;
  content = leo::serializeFile(tasks, rev);

  // Which notes are here, so the phone sends them only when they changed.
  std::string notesKey;
  if (!readWhole(NOTES_KEY_PATH, 32, notesKey) || notesKey.empty()) notesKey = "0\n";
  // A set that did not arrive whole has no key: ask for it even if it was the last one.
  if (notesKey == "0\n" && Storage.exists(notePath(0).c_str())) notesKey = "none\n";
  content += "#notes " + notesKey;
  if (content.back() != '\n') content += '\n';

  // Which calendar is here, the same way. A file cut short has no key.
  std::string calendarKey = "0";
  if (Storage.exists(CALENDAR_PATH)) {
    std::string block;
    std::vector<leo::CalendarEvent> events;
    if (!readWhole(CALENDAR_PATH, leo::MAX_CALENDAR_BYTES, block) ||
        !leo::parseCalendar(block, leo::NO_DATE, calendarKey, events)) {
      calendarKey = "none";
    }
  }
  content += "#cal " + calendarKey + "\n";

  // What was ticked on the routine, today and on days not yet reported.
  std::string routineLines;
  readWhole(ROUTINE_LOG_PATH, 4096, routineLines);
  leo::Routine routine;
  if (openRoutine(routine)) {
    // openRoutine() may just have filed an earlier day; read the log again.
    readWhole(ROUTINE_LOG_PATH, 4096, routineLines);
    routineLines += leo::routineLogLines(routine);
  }
  for (size_t pos = 0; pos < routineLines.size();) {
    size_t eol = routineLines.find('\n', pos);
    if (eol == std::string::npos) eol = routineLines.size();
    if (eol > pos) {
      content += "#routine ";
      content.append(routineLines, pos, eol - pos);
      content += '\n';
    }
    pos = eol + 1;
  }

  // Finished sessions ride along as "#train" lines, which the list format
  // treats as comments.
  std::string log;
  if (readWhole(TRAIN_LOG_PATH, 4096, log)) {
    size_t pos = 0;
    while (pos < log.size()) {
      size_t eol = log.find('\n', pos);
      if (eol == std::string::npos) eol = log.size();
      if (eol > pos) {
        content += "#train ";
        content.append(log, pos, eol - pos);
        content += '\n';
      }
      pos = eol + 1;
    }
  }
  return true;
}

bool applySync(const leo::SyncReply& reply, std::string raw) {
  // The notes, calendar and apps first: they stand apart from the list, can be most of
  // the reply, and the steps after this copy what is left of it.
  {
    const leo::FoundNotes found = leo::findNotes(raw);
    if (found.state == leo::NotesBlock::Ok) {
      replaceNotes(raw, found.key, found.notes);
      raw.erase(found.block.at, found.block.size);
    }
  }
  {
    const leo::FoundCalendar found = leo::findCalendar(raw);
    if (found.state == leo::CalendarBlock::Ok) {
      if (found.key == "0") {
        Storage.remove(CALENDAR_PATH);
      } else if (!writeWhole(CALENDAR_PATH, raw.data() + found.block.at, found.block.size)) {
        LOG_ERR("LEO", "Could not write calendar.txt");
      }
      raw.erase(found.block.at, found.block.size);
    }
  }
  {
    // With no apps block (an older app) or a broken one, the card's stay.
    const leo::FoundApps found = leo::findApps(raw);
    if (found.state == leo::AppsBlock::Ok) {
      replaceApps(raw, found.apps);
      raw.erase(found.block.at, found.block.size);
    }
  }
  // A copy of the right size: shrink_to_fit does nothing without exceptions.
  std::string(raw.data(), raw.size()).swap(raw);

  if (!save(reply.tasks, reply.rev)) return false;

  // The server has now recorded every session in the log (it answered the
  // upload that carried them), and its program already counts them.
  // The routine: the server's version of the week, with ticks from both
  // sides for today. Earlier days were in the upload it has just answered.
  leo::Routine fresh;
  if (leo::parseRoutine(raw, fresh)) {
    leo::Routine local;
    if (openRoutine(local)) leo::mergeTicks(fresh, local);
    if (saveRoutine(fresh)) {
      Storage.remove(ROUTINE_LOG_PATH);
    } else {
      LOG_ERR("LEO", "Could not write routine.txt");
    }
  }

  const std::string block = leo::extractProgramBlock(raw);
  if (!block.empty()) {
    if (writeWhole(TRAIN_PATH, block)) {
      Storage.remove(TRAIN_LOG_PATH);
    } else {
      LOG_ERR("LEO", "Could not write train.txt");
    }
  }

  // The list is the part that matters; the note and the clock are best effort.
  if (reply.note.empty()) {
    Storage.remove(NOTE_PATH);
  } else if (!writeWhole(NOTE_PATH, reply.note + "\n")) {
    LOG_ERR("LEO", "Could not write note.txt");
  }
  setClock(reply.time);
  return true;
}

void listApps(std::vector<AppEntry>& out) {
  out.clear();
  std::vector<std::string> ids;
  appIds(ids);
  for (const std::string& id : ids) {
    std::string text;
    if (!readWhole(appPath(id).c_str(), leo::MAX_APP_BYTES, text)) continue;
    AppEntry entry;
    entry.id = id;
    leo::parseSheetHead(text, id.c_str(), entry.title, entry.about, entry.icon);
    out.push_back(std::move(entry));
  }
  std::sort(out.begin(), out.end(), [](const AppEntry& a, const AppEntry& b) { return a.title < b.title; });
}

bool openApp(const std::string& id, leo::AppSheet& out) {
  std::string text;
  if (!leo::validAppId(id) || !Storage.ready() || !readWhole(appPath(id).c_str(), leo::MAX_APP_BYTES, text)) {
    return false;
  }
  leo::parseSheet(text, id.c_str(), out);
  return true;
}

void listNotes(std::vector<NoteEntry>& out) {
  out.clear();
  if (!Storage.ready()) return;
  for (size_t i = 0; i < leo::MAX_NOTES; ++i) {
    std::string text;
    if (!readWhole(notePath(i).c_str(), leo::MAX_NOTE_BYTES, text)) continue;
    NoteEntry entry;
    entry.index = i;
    leo::parseNoteHead(text, entry.title, entry.about, entry.first);
    out.push_back(std::move(entry));
  }
}

bool openCalendar(std::vector<leo::CalendarEvent>& out) {
  out.clear();
  std::string text;
  std::string key;
  return Storage.ready() && readWhole(CALENDAR_PATH, leo::MAX_CALENDAR_BYTES, text) &&
         leo::parseCalendar(text, today(), key, out);
}

bool openNote(const size_t index, leo::Note& out) {
  std::string text;
  if (index >= leo::MAX_NOTES || !Storage.ready() || !readWhole(notePath(index).c_str(), leo::MAX_NOTE_BYTES, text)) {
    return false;
  }
  leo::parseNote(text, out);
  return true;
}

bool openRoutine(leo::Routine& routine) {
  routine = leo::Routine{};
  std::string text;
  if (!Storage.ready() || !readWhole(ROUTINE_PATH, 8192, text) || !leo::parseRoutine(text, routine) ||
      routine.parts.empty()) {
    return false;
  }
  const leo::Day now = today();
  if (now != leo::NO_DATE && routine.day != now) {
    // A new day: yesterday's ticks are kept for the server, then cleared. The
    // log is written first, so a power cut cannot lose them.
    leo::Routine moved = routine;
    const std::string log = leo::rollOver(moved, now);
    if (appendTo(ROUTINE_LOG_PATH, log) && saveRoutine(moved)) routine = std::move(moved);
  }
  return true;
}

bool saveRoutine(const leo::Routine& routine) {
  if (!Storage.ready()) return false;
  Storage.ensureDirectoryExists(DIR);
  return writeWhole(ROUTINE_PATH, leo::serializeRoutine(routine));
}

bool openTraining(leo::Program& program, leo::Progress& progress) {
  program = leo::Program{};
  progress = leo::Progress{};
  std::string text;
  if (!Storage.ready() || !readWhole(TRAIN_PATH, 8192, text) || !leo::parseProgram(text, program) ||
      program.sessions.empty()) {
    return false;
  }
  const int sessions = static_cast<int>(program.sessions.size());

  std::string log;
  readWhole(TRAIN_LOG_PATH, 4096, log);
  const int pending = leo::countLogLines(log);
  program.next = (program.next + pending) % sessions;
  program.week += pending;
  // Sessions finished here since the last sync count on the week tracker too.
  for (size_t pos = 0; pos < log.size();) {
    size_t eol = log.find('\n', pos);
    if (eol == std::string::npos) eol = log.size();
    const leo::Day day = leo::logLineDay(log.substr(pos, eol - pos));
    if (day != leo::NO_DATE) program.days.push_back(day);
    pos = eol + 1;
  }

  std::string state;
  readWhole(TRAIN_STATE_PATH, 2048, state);
  const leo::Session& session = program.sessions[program.next];
  const bool resumed = leo::parseProgress(state, program.next, session.exercises.size(), progress);
  const leo::Day now = today();
  if (resumed && progress.day != leo::NO_DATE && now != leo::NO_DATE && progress.day != now &&
      progress.doneCount() == 0) {
    // Opened on an earlier day with nothing done: it was never really started.
    // A session with something done stays open until "Finish session".
    Storage.remove(TRAIN_STATE_PATH);
    leo::parseProgress("", program.next, session.exercises.size(), progress);
  }
  return true;
}

bool saveProgress(const leo::Progress& progress) {
  if (!Storage.ready()) return false;
  Storage.ensureDirectoryExists(DIR);
  return writeWhole(TRAIN_STATE_PATH, leo::serializeProgress(progress));
}

bool finishSession(const leo::Session& session, const leo::Progress& progress) {
  // The log first: if power is lost before the progress is cleared, finishing
  // again only repeats a line the server already has for that day.
  if (!appendTo(TRAIN_LOG_PATH, leo::logLine(session, progress) + "\n")) return false;
  Storage.remove(TRAIN_STATE_PATH);
  return true;
}

std::string readNote() {
  std::string note;
  if (!Storage.ready() || !readWhole(NOTE_PATH, 512, note)) return std::string();
  return leo::sanitizeText(note);
}

bool appendInbox(const std::string& line) {
  const std::string clean = leo::sanitizeText(line);
  if (clean.empty() || !Storage.ready()) return false;
  return appendTo(INBOX_PATH, clean + "\n");
}

}  // namespace leostore
