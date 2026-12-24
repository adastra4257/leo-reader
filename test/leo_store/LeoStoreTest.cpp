// LeoStore against an in-memory SD card: what is on the card after each
// operation, including the ones that fail partway.
#include <gtest/gtest.h>

#include <cstring>
#include <string>
#include <vector>

#include "HalClock.h"
#include "HalStorage.h"
#include "LeoStore.h"
#include "TrustedTime.h"

using leo::Task;
using leostore::Status;

// --- fake device ------------------------------------------------------------

namespace {
FakeCard g_card;
int64_t g_now = 0;
}  // namespace

FakeCard& card() { return g_card; }
HalClock halClock;
HalStorage& HalStorage::getInstance() {
  static HalStorage instance;
  return instance;
}
int64_t trustedtime::trustedNow() { return g_now; }
void trustedtime::note() {}

int HalFile::read(void* buf, const size_t count) {
  const std::string& data = card().files[path_];
  const size_t n = std::min(count, data.size());
  memcpy(buf, data.data(), n);
  return static_cast<int>(n);
}
size_t HalFile::write(const void* buf, size_t count) {
  if (!valid_ || !writable_) return 0;
  ++card().writes;
  if (card().shortWrite == path_) count /= 2;
  card().files[path_].append(static_cast<const char*>(buf), count);
  return count;
}
bool HalStorage::remove(const char* path) {
  if (card().failRemove == path) return false;
  return card().files.erase(path) > 0;
}
bool HalStorage::rename(const char* from, const char* to) {
  if (card().failRenameTo == to || !card().files.count(from) || card().files.count(to)) return false;
  card().files[to] = card().files[from];
  card().files.erase(from);
  return true;
}
bool HalStorage::openFileForRead(const char*, const char* path, HalFile& file) {
  const bool ok = card().mounted && card().files.count(path) > 0;
  file = HalFile(path, false, ok);
  return ok;
}
bool HalStorage::openFileForWrite(const char*, const char* path, HalFile& file) {
  const bool ok = card().mounted && card().failOpenForWrite != path;
  if (ok) card().files[path].clear();
  file = HalFile(path, true, ok);
  return ok;
}
HalFile HalFile::folder(const std::string& path) {
  HalFile dir(path, false, true);
  dir.directory_ = true;
  const std::string prefix = path + "/";
  for (const auto& entry : card().files) {
    if (entry.first.compare(0, prefix.size(), prefix) == 0 &&
        entry.first.find('/', prefix.size()) == std::string::npos) {
      dir.children_.push_back(entry.first);
    }
  }
  return dir;
}
HalFile HalStorage::open(const char* path, const int flags) {
  if (card().mounted && card().dirs.count(path) > 0) return HalFile::folder(path);
  if (!card().mounted || card().failOpenForWrite == path) return HalFile(path, true, false);
  if (!(flags & O_APPEND)) card().files[path].clear();
  card().files[path];
  return HalFile(path, true, true);
}
bool HalStorage::readFileToString(const char*, const std::string& path, const size_t cap, std::string& out) {
  out.clear();
  const auto it = card().files.find(path);
  if (!card().mounted || it == card().files.end() || it->second.empty() || it->second.size() > cap) return false;
  out = it->second;
  return true;
}

// --- helpers ----------------------------------------------------------------

namespace {
constexpr int64_t NOON_UTC_2026_11_16 = 20773LL * 86400 + 12 * 3600;  // any timezone west of UTC+12 agrees on the day

class LeoStoreTest : public ::testing::Test {
 protected:
  void SetUp() override {
    g_card = FakeCard{};
    g_now = NOON_UTC_2026_11_16;
    setenv("TZ", "UTC0", 1);
    tzset();
  }
  static std::string& file(const char* path) { return g_card.files[path]; }
  uint32_t rev = 0;
  static bool has(const char* path) { return g_card.files.count(path) > 0; }
  static std::vector<std::string> texts(const std::vector<Task>& tasks) {
    std::vector<std::string> out;
    for (const Task& t : tasks) out.push_back(t.text);
    return out;
  }
  static std::vector<Task> list(std::initializer_list<const char*> names) {
    std::vector<Task> tasks;
    for (const char* name : names) {
      Task t;
      t.text = name;
      tasks.push_back(t);
    }
    return tasks;
  }
};

using Texts = std::vector<std::string>;
}  // namespace

// --- tests ------------------------------------------------------------------

TEST_F(LeoStoreTest, TodayComesFromTheClock) {
  EXPECT_EQ(leostore::today(), leo::daysFromCivil(2026, 11, 16));
  g_now = 0;
  EXPECT_EQ(leostore::today(), leo::NO_DATE);
}

TEST_F(LeoStoreTest, FirstRunIsAnEmptyListAndWritesNothing) {
  std::vector<Task> tasks;
  EXPECT_EQ(leostore::open(tasks, rev), Status::Ok);
  EXPECT_TRUE(tasks.empty());
  EXPECT_TRUE(g_card.files.empty());
}

TEST_F(LeoStoreTest, NoCardIsUnreadableAndSaveFails) {
  g_card.mounted = false;
  std::vector<Task> tasks;
  EXPECT_EQ(leostore::open(tasks, rev), Status::Unreadable);
  EXPECT_FALSE(leostore::save(list({"a"}), 0));
  EXPECT_FALSE(leostore::appendInbox("a"));
}

TEST_F(LeoStoreTest, SaveThenLoadRoundTripsAndKeepsABackup) {
  ASSERT_TRUE(leostore::save(list({"one", "two"}), 0));
  EXPECT_FALSE(has(leostore::TODO_TMP_PATH));
  EXPECT_FALSE(has(leostore::TODO_BAK_PATH));  // nothing to back up yet

  ASSERT_TRUE(leostore::save(list({"one", "two", "three"}), 0));
  EXPECT_FALSE(has(leostore::TODO_TMP_PATH));
  std::vector<Task> tasks;
  EXPECT_EQ(leostore::load(tasks, rev), Status::Ok);
  EXPECT_EQ(texts(tasks), (Texts{"one", "two", "three"}));

  // The backup is the list before the last save.
  std::vector<Task> backup;
  ASSERT_TRUE(leo::parseFile(file(leostore::TODO_BAK_PATH), backup));
  EXPECT_EQ(texts(backup), (Texts{"one", "two"}));
}

TEST_F(LeoStoreTest, FailedWriteLeavesTheListUntouched) {
  ASSERT_TRUE(leostore::save(list({"keep"}), 0));
  const std::string before = file(leostore::TODO_PATH);

  g_card.failOpenForWrite = leostore::TODO_TMP_PATH;
  EXPECT_FALSE(leostore::save(list({"lost"}), 0));
  EXPECT_EQ(file(leostore::TODO_PATH), before);

  // A write that is cut short is caught by the read-back.
  g_card.failOpenForWrite.clear();
  g_card.shortWrite = leostore::TODO_TMP_PATH;
  EXPECT_FALSE(leostore::save(list({"lost"}), 0));
  EXPECT_EQ(file(leostore::TODO_PATH), before);
  EXPECT_FALSE(has(leostore::TODO_TMP_PATH));
}

TEST_F(LeoStoreTest, InterruptedSwapKeepsTheNewList) {
  ASSERT_TRUE(leostore::save(list({"old"}), 0));
  // Power lost after todo.txt moved to todo.bak, before todo.tmp moved in.
  g_card.failRenameTo = leostore::TODO_PATH;
  EXPECT_FALSE(leostore::save(list({"old", "new"}), 0));
  EXPECT_FALSE(has(leostore::TODO_PATH));
  g_card.failRenameTo.clear();

  // todo.tmp was already verified, so the new list is the one that loads.
  std::vector<Task> tasks;
  EXPECT_EQ(leostore::load(tasks, rev), Status::Ok);
  EXPECT_EQ(texts(tasks), (Texts{"old", "new"}));

  // And the next save puts everything back in its usual place.
  tasks.push_back(list({"next"})[0]);
  ASSERT_TRUE(leostore::save(tasks, 0));
  EXPECT_TRUE(has(leostore::TODO_PATH));
  EXPECT_FALSE(has(leostore::TODO_TMP_PATH));
  std::vector<Task> again;
  EXPECT_EQ(leostore::load(again, rev), Status::Ok);
  EXPECT_EQ(texts(again), (Texts{"old", "new", "next"}));
}

TEST_F(LeoStoreTest, OnlyABackupLeftStillLoads) {
  file(leostore::TODO_BAK_PATH) = "- [ ] survivor\n";
  std::vector<Task> tasks;
  EXPECT_EQ(leostore::load(tasks, rev), Status::Ok);
  EXPECT_EQ(texts(tasks), (Texts{"survivor"}));
}

TEST_F(LeoStoreTest, HalfWrittenTempFileIsIgnoredWhileTheListExists) {
  ASSERT_TRUE(leostore::save(list({"real"}), 0));
  file(leostore::TODO_TMP_PATH) = "- [ ] half wri";  // power lost mid-write
  std::vector<Task> tasks;
  EXPECT_EQ(leostore::load(tasks, rev), Status::Ok);
  EXPECT_EQ(texts(tasks), (Texts{"real"}));
}

TEST_F(LeoStoreTest, FailedBackupRenameChangesNothing) {
  ASSERT_TRUE(leostore::save(list({"old"}), 0));
  g_card.failRenameTo = leostore::TODO_BAK_PATH;
  EXPECT_FALSE(leostore::save(list({"new"}), 0));
  std::vector<Task> tasks;
  EXPECT_EQ(leostore::load(tasks, rev), Status::Ok);
  EXPECT_EQ(texts(tasks), (Texts{"old"}));
}

TEST_F(LeoStoreTest, EmptyListFileBesideABackupUsesTheBackup) {
  file(leostore::TODO_BAK_PATH) = "- [ ] survivor\n";
  file(leostore::TODO_PATH) = "";
  std::vector<Task> tasks;
  EXPECT_EQ(leostore::load(tasks, rev), Status::Ok);
  EXPECT_EQ(texts(tasks), (Texts{"survivor"}));
}

TEST_F(LeoStoreTest, HandWrittenFileLoads) {
  file(leostore::TODO_PATH) = "buy litter\r\n\r\n# note\r\nMidterm @2026-11-18\r\n";
  std::vector<Task> tasks;
  EXPECT_EQ(leostore::open(tasks, rev), Status::Ok);
  ASSERT_EQ(tasks.size(), 2u);
  EXPECT_EQ(tasks[1].text, "Midterm");
  EXPECT_EQ(tasks[1].due, leo::daysFromCivil(2026, 11, 18));
  // Opening an unchanged list does not rewrite it.
  EXPECT_EQ(g_card.writes, 0);
}

TEST_F(LeoStoreTest, OverfullListIsReadOnlyAndNeverRewritten) {
  std::string big;
  for (size_t i = 0; i < leo::MAX_TASKS + 5; ++i) big += "task " + std::to_string(i) + "\n";
  file(leostore::TODO_PATH) = big;
  file(leostore::INBOX_PATH) = "new\n";
  std::vector<Task> tasks;
  EXPECT_EQ(leostore::open(tasks, rev), Status::ReadOnly);
  EXPECT_EQ(tasks.size(), leo::MAX_TASKS);
  EXPECT_EQ(file(leostore::TODO_PATH), big);
  EXPECT_TRUE(has(leostore::INBOX_PATH));
  EXPECT_EQ(g_card.writes, 0);
}

TEST_F(LeoStoreTest, HugeFileIsUnreadableAndUntouched) {
  file(leostore::TODO_PATH) = std::string(200 * 1024, 'x');
  std::vector<Task> tasks;
  EXPECT_EQ(leostore::open(tasks, rev), Status::Unreadable);
  EXPECT_TRUE(tasks.empty());
  EXPECT_EQ(file(leostore::TODO_PATH).size(), 200u * 1024u);
}

TEST_F(LeoStoreTest, InboxIsMergedSavedThenRemoved) {
  ASSERT_TRUE(leostore::save(list({"have"}), 0));
  ASSERT_TRUE(leostore::appendInbox("Calc II Test 4 @2026-11-23"));
  ASSERT_TRUE(leostore::appendInbox("  text   Carlos ! "));
  EXPECT_EQ(file(leostore::INBOX_PATH), "Calc II Test 4 @2026-11-23\ntext Carlos !\n");

  std::vector<Task> tasks;
  EXPECT_EQ(leostore::open(tasks, rev), Status::Ok);
  EXPECT_EQ(texts(tasks), (Texts{"have", "Calc II Test 4", "text Carlos"}));
  EXPECT_EQ(tasks[1].due, leo::daysFromCivil(2026, 11, 23));
  EXPECT_TRUE(tasks[2].pinned);
  EXPECT_FALSE(has(leostore::INBOX_PATH));

  std::vector<Task> onCard;
  EXPECT_EQ(leostore::load(onCard, rev), Status::Ok);
  EXPECT_EQ(texts(onCard), texts(tasks));
}

TEST_F(LeoStoreTest, InboxSurvivesAFailedSave) {
  ASSERT_TRUE(leostore::save(list({"have"}), 0));
  ASSERT_TRUE(leostore::appendInbox("new one"));
  g_card.failOpenForWrite = leostore::TODO_TMP_PATH;

  std::vector<Task> tasks;
  EXPECT_EQ(leostore::open(tasks, rev), Status::Ok);
  // The screen shows what is stored, and the inbox waits for next time.
  EXPECT_EQ(texts(tasks), (Texts{"have"}));
  EXPECT_TRUE(has(leostore::INBOX_PATH));

  g_card.failOpenForWrite.clear();
  EXPECT_EQ(leostore::open(tasks, rev), Status::Ok);
  EXPECT_EQ(texts(tasks), (Texts{"have", "new one"}));
  EXPECT_FALSE(has(leostore::INBOX_PATH));
}

TEST_F(LeoStoreTest, InboxLeftBehindByAPowerCutDoesNotDuplicate) {
  ASSERT_TRUE(leostore::appendInbox("once @2026-11-20"));
  // The list is saved but the inbox cannot be removed (power cut at that point).
  g_card.failRemove = leostore::INBOX_PATH;
  std::vector<Task> tasks;
  EXPECT_EQ(leostore::open(tasks, rev), Status::Ok);
  EXPECT_EQ(texts(tasks), (Texts{"once"}));
  EXPECT_TRUE(has(leostore::INBOX_PATH));

  g_card.failRemove.clear();
  EXPECT_EQ(leostore::open(tasks, rev), Status::Ok);
  EXPECT_EQ(texts(tasks), (Texts{"once"}));
  EXPECT_FALSE(has(leostore::INBOX_PATH));
}

TEST_F(LeoStoreTest, ATaskCheckedOffIsNotReAddedByAStaleInbox) {
  file(leostore::TODO_PATH) = "- [x] once @2026-11-20 =2026-11-16\n";
  file(leostore::INBOX_PATH) = "once @2026-11-20\n";
  std::vector<Task> tasks;
  EXPECT_EQ(leostore::open(tasks, rev), Status::Ok);
  ASSERT_EQ(tasks.size(), 1u);
  EXPECT_TRUE(tasks[0].done);
}

TEST_F(LeoStoreTest, FinishedTasksMoveToTheArchive) {
  file(leostore::TODO_PATH) = "- [ ] open\n- [x] yesterday =2026-11-15\n- [x] today =2026-11-16\n";
  std::vector<Task> tasks;
  EXPECT_EQ(leostore::open(tasks, rev), Status::Ok);
  EXPECT_EQ(texts(tasks), (Texts{"open", "today"}));
  EXPECT_EQ(file(leostore::DONE_PATH), "2026-11-15 yesterday\n");

  std::vector<Task> onCard;
  EXPECT_EQ(leostore::load(onCard, rev), Status::Ok);
  EXPECT_EQ(texts(onCard), (Texts{"open", "today"}));
}

TEST_F(LeoStoreTest, ArchiveFailureKeepsTheTaskInTheList) {
  file(leostore::TODO_PATH) = "- [x] yesterday =2026-11-15\n";
  g_card.failOpenForWrite = leostore::DONE_PATH;
  std::vector<Task> tasks;
  EXPECT_EQ(leostore::open(tasks, rev), Status::Ok);
  EXPECT_EQ(texts(tasks), (Texts{"yesterday"}));
  EXPECT_FALSE(has(leostore::DONE_PATH) && !file(leostore::DONE_PATH).empty());
}

TEST_F(LeoStoreTest, WithoutAClockNothingIsArchivedAndShortDatesStayText) {
  g_now = 0;
  file(leostore::TODO_PATH) = "- [x] yesterday =2026-11-15\n";
  file(leostore::INBOX_PATH) = "quiz @11-20\nreal @2026-11-20\n";
  std::vector<Task> tasks;
  EXPECT_EQ(leostore::open(tasks, rev), Status::Ok);
  EXPECT_EQ(texts(tasks), (Texts{"yesterday", "quiz @11-20", "real"}));
  EXPECT_EQ(tasks[2].due, leo::daysFromCivil(2026, 11, 20));
  EXPECT_FALSE(has(leostore::DONE_PATH));
}

TEST_F(LeoStoreTest, ClockRejectsImplausibleTimes) {
  EXPECT_FALSE(leostore::setClock(0));
  EXPECT_FALSE(leostore::setClock(1000000000LL));  // 2001
  EXPECT_FALSE(leostore::setClock(5000000000LL));  // 2128
}

TEST_F(LeoStoreTest, RevisionSurvivesEverySave) {
  file(leostore::TODO_PATH) = "# rev 43\n- [ ] a ^x1\n";
  std::vector<Task> tasks;
  EXPECT_EQ(leostore::open(tasks, rev), Status::Ok);
  EXPECT_EQ(rev, 43u);
  tasks[0].done = true;
  ASSERT_TRUE(leostore::save(tasks, rev));
  uint32_t again = 0;
  EXPECT_EQ(leostore::load(tasks, again), Status::Ok);
  EXPECT_EQ(again, 43u);
  EXPECT_EQ(tasks[0].id, "x1");
  // Merging the inbox keeps it too.
  file(leostore::INBOX_PATH) = "new one\n";
  EXPECT_EQ(leostore::open(tasks, again), Status::Ok);
  EXPECT_EQ(again, 43u);
  EXPECT_NE(file(leostore::TODO_PATH).find("# rev 43"), std::string::npos);
}

TEST_F(LeoStoreTest, ConfigIsReadForgivingly) {
  EXPECT_FALSE(leostore::loadConfig().hasServer());
  file(leostore::CONFIG_PATH) =
      "# my reader\r\n server=http://192.168.1.20:8377/ \r\ntoken=abc123\r\ntz=EST5EDT\r\nnonsense\r\n";
  const leostore::Config config = leostore::loadConfig();
  EXPECT_EQ(config.server, "http://192.168.1.20:8377");
  EXPECT_EQ(config.token, "abc123");
  EXPECT_EQ(config.tz, "EST5EDT");
  EXPECT_TRUE(config.hasServer());
  file(leostore::CONFIG_PATH) = "server=http://x\n";
  EXPECT_FALSE(leostore::loadConfig().hasServer());  // no token: not configured
}

TEST_F(LeoStoreTest, WithAServerFinishedTasksWaitForTheSync) {
  file(leostore::CONFIG_PATH) = "server=http://192.168.1.20:8377\ntoken=abc\n";
  file(leostore::TODO_PATH) = "# rev 7\n- [x] yesterday =2026-11-15 ^d1\n- [ ] open ^o1\n";
  std::vector<Task> tasks;
  EXPECT_EQ(leostore::open(tasks, rev), Status::Ok);
  EXPECT_EQ(texts(tasks), (Texts{"yesterday", "open"}));
  EXPECT_FALSE(has(leostore::DONE_PATH));

  // The upload is the list as it stands, check-off included.
  std::string upload;
  ASSERT_TRUE(leostore::readForUpload(upload));
  EXPECT_NE(upload.find("# rev 7"), std::string::npos);
  EXPECT_NE(upload.find("- [x] yesterday =2026-11-15 ^d1"), std::string::npos);
}

TEST_F(LeoStoreTest, ApplyingASyncReplacesTheListAndTheNote) {
  file(leostore::TODO_PATH) = "# rev 7\n- [ ] old ^o1\n";
  file(leostore::NOTE_PATH) = "yesterday's note\n";
  leo::SyncReply reply;
  ASSERT_TRUE(leo::parseSyncReply(
      "leo-sync 1\nrev 8\ntime 0\nnote one problem tonight.\ntasks 1\n- [ ] new > ^n1\nend\n", reply));
  ASSERT_TRUE(leostore::applySync(reply, ""));
  std::vector<Task> tasks;
  EXPECT_EQ(leostore::load(tasks, rev), Status::Ok);
  EXPECT_EQ(rev, 8u);
  EXPECT_EQ(texts(tasks), (Texts{"new"}));
  EXPECT_TRUE(tasks[0].lead);
  EXPECT_EQ(leostore::readNote(), "one problem tonight.");
  // The list before the sync is still there as the backup.
  EXPECT_NE(file(leostore::TODO_BAK_PATH).find("old"), std::string::npos);

  // An empty note clears the old one.
  ASSERT_TRUE(leo::parseSyncReply("leo-sync 1\nrev 9\ntime 0\nnote \ntasks 0\nend\n", reply));
  ASSERT_TRUE(leostore::applySync(reply, ""));
  EXPECT_EQ(leostore::readNote(), "");
}

TEST_F(LeoStoreTest, AFailedSyncSaveKeepsTheOldListAndNote) {
  file(leostore::TODO_PATH) = "# rev 7\n- [ ] old ^o1\n";
  file(leostore::NOTE_PATH) = "old note\n";
  leo::SyncReply reply;
  ASSERT_TRUE(leo::parseSyncReply("leo-sync 1\nrev 8\ntime 0\nnote new note\ntasks 1\n- [ ] new ^n1\nend\n", reply));
  g_card.failOpenForWrite = leostore::TODO_TMP_PATH;
  EXPECT_FALSE(leostore::applySync(reply, ""));
  std::vector<Task> tasks;
  EXPECT_EQ(leostore::load(tasks, rev), Status::Ok);
  EXPECT_EQ(rev, 7u);
  EXPECT_EQ(texts(tasks), (Texts{"old"}));
  EXPECT_EQ(leostore::readNote(), "old note");
}

TEST_F(LeoStoreTest, UnreadableListIsNeverUploaded) {
  g_card.mounted = false;
  std::string upload = "stale";
  EXPECT_FALSE(leostore::readForUpload(upload));
  EXPECT_TRUE(upload.empty());
}

namespace {
const char* const PROGRAM_BLOCK =
    "train 1\nnext 0\nweek 1\ngoal 4\n"
    "session Upper A\n- Chest press | 3 x 8-12 | 88 lb\n- Lat pulldown | 3 x 8-12 |\n"
    "session Lower A\n- Squat machine | 3 x 8-12 |\n"
    "endtrain\n";
}

TEST_F(LeoStoreTest, NoProgramUntilASyncBringsOne) {
  leo::Program program;
  leo::Progress progress;
  EXPECT_FALSE(leostore::openTraining(program, progress));

  leo::SyncReply reply;
  const std::string raw = std::string("leo-sync 1\nrev 2\ntime 0\nnote \ntasks 0\nend\n") + PROGRAM_BLOCK;
  ASSERT_TRUE(leo::parseSyncReply(raw, reply));
  ASSERT_TRUE(leostore::applySync(reply, raw));
  ASSERT_TRUE(leostore::openTraining(program, progress));
  EXPECT_EQ(program.sessions.size(), 2u);
  EXPECT_EQ(program.next, 0);
  EXPECT_EQ(progress.doneCount(), 0);
}

TEST_F(LeoStoreTest, ASessionCanBePausedFinishedAndUploaded) {
  file(leostore::TRAIN_PATH) = PROGRAM_BLOCK;
  leo::Program program;
  leo::Progress progress;
  ASSERT_TRUE(leostore::openTraining(program, progress));

  // Mark one exercise, change its load, sleep, wake: it is still there.
  progress.day = leostore::today();
  progress.done[0] = true;
  progress.loads[0] = "93 lb";
  ASSERT_TRUE(leostore::saveProgress(progress));
  leo::Progress resumed;
  ASSERT_TRUE(leostore::openTraining(program, resumed));
  EXPECT_TRUE(resumed.done[0]);
  EXPECT_EQ(resumed.loads[0], "93 lb");

  // Finish: the rotation moves on here, before any sync.
  ASSERT_TRUE(leostore::finishSession(program.sessions[0], resumed));
  EXPECT_FALSE(has(leostore::TRAIN_STATE_PATH));
  ASSERT_TRUE(leostore::openTraining(program, progress));
  EXPECT_EQ(program.next, 1);
  EXPECT_EQ(program.week, 2);
  EXPECT_EQ(progress.doneCount(), 0);

  // The upload carries the finished session as a comment line.
  std::string upload;
  ASSERT_TRUE(leostore::readForUpload(upload));
  EXPECT_NE(upload.find("#train 2026-11-16 | Upper A | Chest press=93 lb\n"), std::string::npos);

  // The sync that answers it replaces the program and clears the log.
  const std::string raw = std::string("leo-sync 1\nrev 2\ntime 0\nnote \ntasks 0\nend\n") +
                          "train 1\nnext 1\nweek 2\ngoal 4\nsession Upper A\n- Chest press | 3 x 8-12 | 93 lb\n"
                          "session Lower A\n- Squat machine | 3 x 8-12 |\nendtrain\n";
  leo::SyncReply reply;
  ASSERT_TRUE(leo::parseSyncReply(raw, reply));
  ASSERT_TRUE(leostore::applySync(reply, raw));
  EXPECT_FALSE(has(leostore::TRAIN_LOG_PATH));
  ASSERT_TRUE(leostore::openTraining(program, progress));
  EXPECT_EQ(program.next, 1);  // not counted twice
  EXPECT_EQ(program.week, 2);
  EXPECT_EQ(program.sessions[0].exercises[0].load, "93 lb");
}

TEST_F(LeoStoreTest, ASessionLeftPartDoneStaysOpenOnALaterDay) {
  file(leostore::TRAIN_PATH) = PROGRAM_BLOCK;
  file(leostore::TRAIN_STATE_PATH) = "session 0\nday 2026-11-13\nx \no \n";
  leo::Program program;
  leo::Progress progress;
  ASSERT_TRUE(leostore::openTraining(program, progress));
  EXPECT_EQ(program.next, 0);
  EXPECT_EQ(progress.session, 0);
  EXPECT_EQ(progress.doneCount(), 1);
  EXPECT_FALSE(has(leostore::TRAIN_LOG_PATH));  // nothing recorded until "Finish session"
  EXPECT_TRUE(has(leostore::TRAIN_STATE_PATH));

  // Nothing done on the earlier day: it was never started, so it starts afresh.
  file(leostore::TRAIN_STATE_PATH) = "session 0\nday 2026-11-13\no \no \n";
  ASSERT_TRUE(leostore::openTraining(program, progress));
  EXPECT_EQ(program.next, 0);
  EXPECT_EQ(progress.doneCount(), 0);
  EXPECT_FALSE(has(leostore::TRAIN_LOG_PATH));
  EXPECT_FALSE(has(leostore::TRAIN_STATE_PATH));
}

TEST_F(LeoStoreTest, AnOlderServerLeavesTrainingAlone) {
  file(leostore::TRAIN_PATH) = PROGRAM_BLOCK;
  file(leostore::TRAIN_LOG_PATH) = "2026-11-16 | Upper A | Chest press\n";
  leo::SyncReply reply;
  const std::string raw = "leo-sync 1\nrev 2\ntime 0\nnote \ntasks 0\nend\n";  // no training block
  ASSERT_TRUE(leo::parseSyncReply(raw, reply));
  ASSERT_TRUE(leostore::applySync(reply, raw));
  EXPECT_EQ(file(leostore::TRAIN_PATH), PROGRAM_BLOCK);
  EXPECT_TRUE(has(leostore::TRAIN_LOG_PATH));  // kept until a server takes it
}

namespace {
const char* const ROUTINE_BLOCK =
    "routine 1\nday 2026-11-16\npart Morning\n- 127 o Wake up\n- 62 o Gym\npart Night\n- 127 o Floss\nendroutine\n";
}

TEST_F(LeoStoreTest, RoutineTicksSurviveSleepAndReachTheUpload) {
  leo::Routine routine;
  EXPECT_FALSE(leostore::openRoutine(routine));  // nothing synced yet
  file(leostore::ROUTINE_PATH) = ROUTINE_BLOCK;
  ASSERT_TRUE(leostore::openRoutine(routine));
  routine.parts[0].items[0].done = true;
  ASSERT_TRUE(leostore::saveRoutine(routine));

  leo::Routine again;
  ASSERT_TRUE(leostore::openRoutine(again));
  EXPECT_TRUE(again.parts[0].items[0].done);

  std::string upload;
  ASSERT_TRUE(leostore::readForUpload(upload));
  EXPECT_NE(upload.find("#routine 2026-11-16 | Morning | Wake up\n"), std::string::npos);
}

TEST_F(LeoStoreTest, ANewDayFilesYesterdaysTicksAndClearsThem) {
  file(leostore::ROUTINE_PATH) =
      "routine 1\nday 2026-11-15\npart Morning\n- 127 x Wake up\n- 62 o Gym\npart Night\n- 127 x Floss\nendroutine\n";
  leo::Routine routine;
  ASSERT_TRUE(leostore::openRoutine(routine));
  EXPECT_FALSE(routine.parts[0].items[0].done);
  EXPECT_EQ(routine.day, leostore::today());
  EXPECT_EQ(file(leostore::ROUTINE_LOG_PATH), "2026-11-15 | Morning | Wake up\n2026-11-15 | Night | Floss\n");
  // Opening again the same day files nothing more.
  ASSERT_TRUE(leostore::openRoutine(routine));
  EXPECT_EQ(file(leostore::ROUTINE_LOG_PATH), "2026-11-15 | Morning | Wake up\n2026-11-15 | Night | Floss\n");

  // Both the old day and today go up; the sync that answers clears the log.
  routine.parts[0].items[1].done = true;
  ASSERT_TRUE(leostore::saveRoutine(routine));
  std::string upload;
  ASSERT_TRUE(leostore::readForUpload(upload));
  EXPECT_NE(upload.find("#routine 2026-11-15 | Night | Floss\n"), std::string::npos);
  EXPECT_NE(upload.find("#routine 2026-11-16 | Morning | Gym\n"), std::string::npos);

  const std::string raw =
      std::string("leo-sync 1\nrev 2\ntime 0\nnote \ntasks 0\nend\n") +
      "routine 1\nday 2026-11-16\npart Morning\n- 127 x Wake up\n- 62 o Gym\n- 127 o New\nendroutine\n";
  leo::SyncReply reply;
  ASSERT_TRUE(leo::parseSyncReply(raw, reply));
  ASSERT_TRUE(leostore::applySync(reply, raw));
  EXPECT_FALSE(has(leostore::ROUTINE_LOG_PATH));
  ASSERT_TRUE(leostore::openRoutine(routine));
  ASSERT_EQ(routine.parts.size(), 1u);
  EXPECT_TRUE(routine.parts[0].items[0].done);   // ticked on the server side
  EXPECT_TRUE(routine.parts[0].items[1].done);   // ticked here, kept
  EXPECT_FALSE(routine.parts[0].items[2].done);  // new item
}

TEST_F(LeoStoreTest, AppearanceIsRemembered) {
  EXPECT_FALSE(leostore::darkMode());
  ASSERT_TRUE(leostore::setDarkMode(true));
  EXPECT_TRUE(leostore::darkMode());
  // The sleep screen shows the list until told not to, and neither setting undoes the other.
  EXPECT_FALSE(leostore::privateSleep());
  ASSERT_TRUE(leostore::setPrivateSleep(true));
  EXPECT_TRUE(leostore::privateSleep());
  EXPECT_TRUE(leostore::darkMode());
  ASSERT_TRUE(leostore::setDarkMode(false));
  EXPECT_FALSE(leostore::darkMode());
  EXPECT_TRUE(leostore::privateSleep());
  ASSERT_TRUE(leostore::setPrivateSleep(false));
  EXPECT_FALSE(leostore::privateSleep());
}

// --- apps ---------------------------------------------------------------------

TEST_F(LeoStoreTest, TheAppsOnTheCardAreThePhonesAfterASync) {
  const std::string head = "leo-sync 1\nrev 2\ntime 0\nnote \ntasks 0\nend\n";
  leo::SyncReply reply;
  std::string raw =
      head + "apps 2\napp scope 3\n# Scope dial-in\n> .308\n300 yd = 19 clicks\napp jobs 1\n# Job plan\nendapps\n";
  ASSERT_TRUE(leo::parseSyncReply(raw, reply));
  ASSERT_TRUE(leostore::applySync(reply, raw));

  std::vector<leostore::AppEntry> apps;
  leostore::listApps(apps);
  ASSERT_EQ(apps.size(), 2u);
  EXPECT_EQ(apps[0].title, "Job plan");
  EXPECT_EQ(apps[1].id, "scope");
  EXPECT_EQ(apps[1].about, ".308");
  leo::AppSheet sheet;
  ASSERT_TRUE(leostore::openApp("scope", sheet));
  ASSERT_EQ(sheet.rows.size(), 1u);
  EXPECT_EQ(sheet.rows[0].value, "19 clicks");
  EXPECT_FALSE(leostore::openApp("../todo", sheet));

  // A reply with no apps block (an older app) leaves them; one cut short does too.
  ASSERT_TRUE(leostore::applySync(reply, head));
  ASSERT_TRUE(leostore::applySync(reply, head + "apps 1\napp jobs 4\n# Job plan\n"));
  leostore::listApps(apps);
  EXPECT_EQ(apps.size(), 2u);

  // The phone dropped one: it goes from the card.
  raw = head + "apps 1\napp jobs 2\n# Job plan\nPour the slab = Thu\nendapps\n";
  ASSERT_TRUE(leostore::applySync(reply, raw));
  leostore::listApps(apps);
  ASSERT_EQ(apps.size(), 1u);
  EXPECT_EQ(apps[0].id, "jobs");
  ASSERT_TRUE(leostore::applySync(reply, head + "apps 0\nendapps\n"));
  leostore::listApps(apps);
  EXPECT_TRUE(apps.empty());
}

TEST_F(LeoStoreTest, NotesArriveOnceAndAreAskedForAgainWhenCutOff) {
  const std::string head = "leo-sync 1\nrev 2\ntime 0\nnote \ntasks 0\nend\n";
  const std::string two = head +
                          "notes 2 aabbccdd\nnote 3\n# Plan\n> Dec 22\n- one\nnote 1\n# B\nendnotes\n"
                          "apps 1\napp jobs 2\n# Job plan\nnotes 1 ab\nendapps\n";
  leo::SyncReply reply;
  ASSERT_TRUE(leo::parseSyncReply(two, reply));
  std::string upload;
  ASSERT_TRUE(leostore::readForUpload(upload));
  EXPECT_NE(upload.find("#notes 0\n"), std::string::npos) << upload;

  ASSERT_TRUE(leostore::applySync(reply, two));
  std::vector<leostore::NoteEntry> notes;
  leostore::listNotes(notes);
  ASSERT_EQ(notes.size(), 2u);
  EXPECT_EQ(notes[0].title, "Plan");
  EXPECT_EQ(notes[0].first, "one");
  std::vector<leostore::AppEntry> apps;
  leostore::listApps(apps);
  ASSERT_EQ(apps.size(), 1u);  // read after the notes were taken out
  leo::Note note;
  ASSERT_TRUE(leostore::openNote(1, note));
  EXPECT_EQ(note.title, "B");
  EXPECT_FALSE(leostore::openNote(5, note));
  ASSERT_TRUE(leostore::readForUpload(upload));
  EXPECT_NE(upload.find("#notes aabbccdd\n"), std::string::npos) << upload;

  // Nothing new, or cut short: they stay.
  ASSERT_TRUE(leostore::applySync(reply, head));
  ASSERT_TRUE(leostore::applySync(reply, head + "notes 1 ee\nnote 4\n# X\n"));
  leostore::listNotes(notes);
  EXPECT_EQ(notes.size(), 2u);

  // The card refuses one: no key, so the next sync asks again.
  card().failOpenForWrite = "/leo/notes/01.txt";
  ASSERT_TRUE(leostore::applySync(reply, head + "notes 1 ee\nnote 1\n# X\nendnotes\n"));
  card().failOpenForWrite.clear();
  ASSERT_TRUE(leostore::readForUpload(upload));
  EXPECT_NE(upload.find("#notes none\n"), std::string::npos) << upload;

  ASSERT_TRUE(leostore::applySync(reply, head + "notes 0 0\nendnotes\n"));
  leostore::listNotes(notes);
  EXPECT_TRUE(notes.empty());
}

TEST_F(LeoStoreTest, NotesAndAppsLeaveTheRestOfTheReplyReadable) {
  const std::string raw = std::string("leo-sync 1\nrev 2\ntime 0\nnote \ntasks 0\nend\n") + PROGRAM_BLOCK +
                          "notes 1 aabbccdd\nnote 2\n# Plan\n- one\nendnotes\n"
                          "apps 1\napp jobs 3\n# Job plan\ntrain 1\nroutine 1\nendapps\n";
  leo::SyncReply reply;
  ASSERT_TRUE(leo::parseSyncReply(raw, reply));
  ASSERT_TRUE(leostore::applySync(reply, raw));
  EXPECT_EQ(file("/leo/notes/01.txt"), "# Plan\n- one\n");
  EXPECT_EQ(file("/leo/apps/jobs.txt"), "# Job plan\ntrain 1\nroutine 1\n");
  leo::Program program;
  leo::Progress progress;
  ASSERT_TRUE(leostore::openTraining(program, progress));
  EXPECT_EQ(program.sessions.size(), 2u);
  EXPECT_FALSE(has(leostore::ROUTINE_PATH));  // a sheet's words are not a routine
}

TEST_F(LeoStoreTest, NotesHalfClearedAreAskedForAgain) {
  // The power went while the notes were being cleared: the key first, then the last file.
  file("/leo/notes/01.txt") = "# Plan\n";
  std::string upload;
  ASSERT_TRUE(leostore::readForUpload(upload));
  EXPECT_NE(upload.find("#notes none\n"), std::string::npos) << upload;
  // The first file is the last to go, so what is left is always noticed.
  file("/leo/notes/02.txt") = "# B\n";
  card().failRemove = "/leo/notes/01.txt";
  const std::string raw = "leo-sync 1\nrev 2\ntime 0\nnote \ntasks 0\nend\nnotes 0 0\nendnotes\n";
  leo::SyncReply reply;
  ASSERT_TRUE(leo::parseSyncReply(raw, reply));
  ASSERT_TRUE(leostore::applySync(reply, raw));
  EXPECT_FALSE(has("/leo/notes/02.txt"));
}

TEST_F(LeoStoreTest, TheCalendarArrivesOnceAndIsAskedForAgainWhenCutOff) {
  const std::string head = "leo-sync 1\nrev 2\ntime 0\nnote \ntasks 0\nend\n";
  const std::string week = "cal 2 aabbccdd\ne 2099-12-24 - - Break\ne 2099-12-25 09:00 09:45 Staff meeting\nendcal\n";
  const std::string raw = head + PROGRAM_BLOCK + "notes 1 11223344\nnote 1\n# Plan\nendnotes\n" + week +
                          "apps 1\napp jobs 2\n# Job plan\ncal 1 ee\nendapps\n";
  leo::SyncReply reply;
  ASSERT_TRUE(leo::parseSyncReply(raw, reply));
  std::string upload;
  ASSERT_TRUE(leostore::readForUpload(upload));
  EXPECT_NE(upload.find("#cal 0\n"), std::string::npos) << upload;
  std::vector<leo::CalendarEvent> events;
  EXPECT_FALSE(leostore::openCalendar(events));

  ASSERT_TRUE(leostore::applySync(reply, raw));
  EXPECT_EQ(file(leostore::CALENDAR_PATH), week);
  ASSERT_TRUE(leostore::openCalendar(events));
  ASSERT_EQ(events.size(), 2u);
  EXPECT_EQ(events[1].title, "Staff meeting");
  // What stood around it was read too.
  std::vector<leostore::AppEntry> apps;
  leostore::listApps(apps);
  EXPECT_EQ(apps.size(), 1u);
  leo::Program program;
  leo::Progress progress;
  EXPECT_TRUE(leostore::openTraining(program, progress));
  ASSERT_TRUE(leostore::readForUpload(upload));
  EXPECT_NE(upload.find("#cal aabbccdd\n"), std::string::npos) << upload;

  // Nothing new, or cut short on the way: it stays.
  ASSERT_TRUE(leostore::applySync(reply, head));
  ASSERT_TRUE(leostore::applySync(reply, head + "cal 2 ee\ne 2099-12-24 - - Break\n"));
  EXPECT_EQ(file(leostore::CALENDAR_PATH), week);
  // Cut short on the card: asked for again.
  file(leostore::CALENDAR_PATH) = week.substr(0, week.size() - 9);
  ASSERT_TRUE(leostore::readForUpload(upload));
  EXPECT_NE(upload.find("#cal none\n"), std::string::npos) << upload;
  // The phone shows no calendar here any more.
  ASSERT_TRUE(leostore::applySync(reply, head + "cal 0 0\nendcal\n"));
  EXPECT_FALSE(has(leostore::CALENDAR_PATH));
}
