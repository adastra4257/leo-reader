#include "LeoClockActivity.h"

#include <GfxRenderer.h>
#include <HalPowerManager.h>
#include <I18n.h>
#include <LeoTodo.h>
#include <LeoUi.h>
#include <Logging.h>
#include <TrustedTime.h>
#include <WiFi.h>

#include "MappedInputManager.h"
#include "SilentRestart.h"
#include "activities/network/WifiSelectionActivity.h"
#include "components/UITheme.h"
#include "leo/GfxCanvas.h"
#include "leo/LeoStore.h"

namespace {
constexpr uint32_t SYNC_TIMEOUT_MS = 10000;
}

void LeoClockActivity::onEnter() {
  Activity::onEnter();
  state = State::Syncing;
  if (WiFi.status() == WL_CONNECTED) {
    requestUpdate();
    return;
  }
  wifiStartedHere = true;
  startActivityForResult(std::make_unique<WifiSelectionActivity>(renderer, mappedInput),
                         [this](const ActivityResult& result) {
                           if (result.isCancelled) {
                             finish();
                             return;
                           }
                           state = State::Syncing;
                           requestUpdate();
                         });
}

void LeoClockActivity::onExit() {
  Activity::onExit();
  // Same teardown as ClockSyncActivity: a restart is how the WiFi stack's
  // memory comes back on this hardware. The reader restarts into Leo.
  if (wifiStartedHere && WiFi.getMode() != WIFI_MODE_NULL) {
    WiFi.disconnect(false);
    delay(30);
    silentRestart();
  }
}

void LeoClockActivity::runSync() {
  const bool synced = WiFi.status() == WL_CONNECTED && trustedtime::syncNow(SYNC_TIMEOUT_MS);
  if (synced) {
    leo::formatLongDate(leostore::today(), dateLine, sizeof(dateLine));
    state = State::Done;
  } else {
    LOG_ERR("LEO", "Clock sync failed");
    state = State::Failed;
  }
  requestUpdate();
}

void LeoClockActivity::loop() {
  if (state == State::Syncing) {
    if (WiFi.status() != WL_CONNECTED && !wifiStartedHere) return;
    // Paint "Setting the clock" before the blocking sync.
    requestUpdateAndWait();
    runSync();
    return;
  }
  int x = 0;
  int y = 0;
  if (mappedInput.wasReleased(MappedInputManager::Button::Back) ||
      mappedInput.wasReleased(MappedInputManager::Button::Confirm) || mappedInput.wasScreenTapped(x, y)) {
    finish();
  }
}

void LeoClockActivity::render(RenderLock&&) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int footer = metrics.buttonHintsHeight + 8;

  renderer.clearScreen();
  GfxCanvas canvas(renderer);
  switch (state) {
    case State::Syncing:
      leoui::drawMessage(canvas, "Clock", "Setting the clock", "Asking a time server.", footer,
                         powerManager.getBatteryPercentage());
      break;
    case State::Done:
      leoui::drawMessage(canvas, "Clock", "Clock set", dateLine, footer, powerManager.getBatteryPercentage());
      break;
    case State::Failed:
      leoui::drawMessage(canvas, "Clock", "No time server", "The list still works without the date.", footer,
                         powerManager.getBatteryPercentage());
      break;
  }

  if (state != State::Syncing) {
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  }
  if (leostore::darkMode()) renderer.invertScreen();
  renderer.displayBuffer();
}
