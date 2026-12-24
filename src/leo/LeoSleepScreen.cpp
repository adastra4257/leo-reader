#include "LeoSleepScreen.h"

#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <HalPowerManager.h>
#include <HalStorage.h>
#include <LeoTodo.h>
#include <LeoUi.h>

#include <array>
#include <string>
#include <vector>

#include "GfxCanvas.h"
#include "LeoStore.h"
#include "activities/RenderLock.h"

namespace leosleep {

namespace {
// More rows than fit on any supported panel; drawing stops at the bottom edge.
constexpr int MAX_ROWS = 24;
}  // namespace

bool draw(GfxRenderer& renderer) {
  if (leostore::privateSleep()) {
    char date[16];
    leo::formatLongDate(leostore::today(), date, sizeof(date));
    renderer.setOrientation(GfxRenderer::Orientation::Portrait);
    renderer.clearScreen();
    GfxCanvas canvas(renderer);
    leoui::drawPrivateSleep(canvas, date, powerManager.getBatteryPercentage());
    if (leostore::darkMode()) renderer.invertScreen();
    return true;
  }
  std::vector<leo::Task> tasks;
  uint32_t rev = 0;
  // load(), not open(): going to sleep must not rewrite anything on the card.
  // An unreadable list shows as an empty one: the plain screen.
  leostore::load(tasks, rev);
  const leo::Day today = leostore::today();
  leo::View view;
  leo::buildView(tasks, today, view);
  const int open = view.openCount();

  // A book may have left the screen rotated; the list is always portrait.
  renderer.setOrientation(GfxRenderer::Orientation::Portrait);

  const int count = std::min(open, MAX_ROWS);
  std::vector<std::array<char, 24>> values(static_cast<size_t>(count));
  std::vector<leoui::Row> rows(static_cast<size_t>(count));
  for (int i = 0; i < count; ++i) {
    const leo::Task& task = tasks[view.order[i]];
    char due[16];
    leo::formatDueLabel(task.due, today, due, sizeof(due));
    leoui::Row& row = rows[i];
    row.text = task.text.c_str();
    if (i == 0) {
      row.kind = leoui::RowKind::Card;
      snprintf(values[i].data(), values[i].size(), "%s%s", due[0] != '\0' ? "Due " : "", due);
    } else {
      snprintf(values[i].data(), values[i].size(), "%s", due[0] != '\0' ? due : (task.pinned ? "pinned" : ""));
      const leo::Section section = leo::sectionOfRow(view, i);
      if (i == 1 || section != leo::sectionOfRow(view, i - 1)) row.section = leo::sectionName(section);
    }
    row.value = values[i][0] != '\0' ? values[i].data() : nullptr;
  }

  char date[16];
  leo::formatLongDate(today, date, sizeof(date));
  const std::string note = leostore::readNote();

  renderer.clearScreen();
  GfxCanvas canvas(renderer);
  leoui::drawSleep(canvas, date, note.c_str(), rows.data(), count, powerManager.getBatteryPercentage());
  if (leostore::darkMode()) renderer.invertScreen();
  return true;
}

namespace {
constexpr const char* FRAME_PATH = "/leo/sleep-frame.bin";
}

void saveFrame(GfxRenderer& renderer) {
  HalFile file;
  if (!Storage.openFileForWrite("LEO", FRAME_PATH, file)) return;
  const size_t size = renderer.getBufferSize();
  const size_t written = file.write(renderer.getFrameBuffer(), size);
  file.close();
  if (written != size) Storage.remove(FRAME_PATH);
}

bool showBooting(GfxRenderer& renderer) {
  if (!Storage.exists(FRAME_PATH)) return false;
  HalFile file;
  if (!Storage.openFileForRead("LEO", FRAME_PATH, file)) return false;
  const size_t size = renderer.getBufferSize();
  const bool whole = file.fileSize() == size && file.read(renderer.getFrameBuffer(), size) == static_cast<int>(size);
  file.close();
  // Used once: the next wake must not show an old frame.
  Storage.remove(FRAME_PATH);
  if (!whole) {
    renderer.clearScreen();
    return false;
  }
  RenderLock lock;
  renderer.setOrientation(GfxRenderer::Orientation::Portrait);
  // The panel already shows this frame; make it the baseline without a refresh.
  renderer.cleanupGrayscaleWithFrameBuffer();
  GfxCanvas canvas(renderer);
  leoui::drawStatusPill(canvas, "Booting", leostore::darkMode());
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  return true;
}

void showBootScreen(GfxRenderer& renderer) {
  // A cold start: the panel may show anything, so this is a clean refresh.
  Storage.remove(FRAME_PATH);
  RenderLock lock;
  renderer.setOrientation(GfxRenderer::Orientation::Portrait);
  const bool dark = leostore::darkMode();
  GfxCanvas canvas(renderer);
  if (draw(renderer)) {
    // The list as it will look asleep, with the pill changed. draw() has
    // already inverted the frame in dark mode.
    leoui::drawStatusPill(canvas, "Booting", dark);
  } else {
    // Nothing open: the masthead and the pill alone.
    char date[16];
    leo::formatLongDate(leostore::today(), date, sizeof(date));
    renderer.clearScreen();
    leoui::drawMessage(canvas, date, "", "", 0, powerManager.getBatteryPercentage());
    leoui::drawStatusPill(canvas, "Booting", false);
    if (dark) renderer.invertScreen();
  }
  renderer.displayBuffer(HalDisplay::HALF_REFRESH);
}

}  // namespace leosleep
