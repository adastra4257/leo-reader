#include "LeoPhoneActivity.h"

#include <BlePageTurner.h>
#include <GfxRenderer.h>
#include <HalMemory.h>
#include <HalPowerManager.h>
#include <I18n.h>
#include <LeoLink.h>
#include <LeoSign.h>
#include <LeoTodo.h>
#include <LeoUi.h>
#include <Logging.h>
#include <WiFi.h>
#include <esp_random.h>

#include <algorithm>
#include <cstdio>
#include <string>

#include "MappedInputManager.h"
#include "SilentRestart.h"
#include "components/UITheme.h"
#include "leo/GfxCanvas.h"
#include "leo/LeoStore.h"

namespace {
// How long the screen waits for the phone, and then for each step of the trade.
constexpr unsigned long WAIT_FOR_PHONE_MS = 120000;
constexpr unsigned long STEP_MS = 30000;

std::string randomHex(const int bytes) {
  std::string out;
  char piece[3];
  for (int i = 0; i < bytes; ++i) {
    snprintf(piece, sizeof(piece), "%02x", static_cast<unsigned>(esp_random() & 0xFF));
    out += piece;
  }
  return out;
}
}  // namespace

void LeoPhoneActivity::enter(const State next) {
  state = next;
  since = millis();
  // Finished either way: stop advertising, so the phone does not come back to a screen that no
  // longer answers. The reader still restarts when the screen closes.
  if ((next == State::Done || next == State::Failed) && radioUp) leoble::stop();
  requestUpdate();
}

void LeoPhoneActivity::onEnter() {
  Activity::onEnter();
  enter(State::Starting);
}

void LeoPhoneActivity::begin() {
  // The page turner and WiFi let go of the radio first.
  bleturner::stopNow(3000);
  if (WiFi.getMode() != WIFI_MODE_NULL) WiFi.mode(WIFI_OFF);

  const leostore::Config config = leostore::loadConfig();
  token = config.token;
  if (mode == leoble::Mode::Pair && token.empty()) {
    // A reader paired only with a phone: its token is made here, once.
    token = randomHex(32);
    if (!leostore::saveToken(token)) return fail("Could not save. Check the SD card.");
  }
  if (token.empty()) return fail("Not paired yet. Choose Pair with phone first");
  passkey = 100000 + esp_random() % 900000;
  if (!leoble::start(mode, token, passkey)) return fail("Bluetooth could not start");
  radioUp = true;
  enter(State::Waiting);
}

void LeoPhoneActivity::onExit() {
  Activity::onExit();
  if (radioUp) {
    leoble::stop();
    delay(30);
    silentRestart();
  }
}

void LeoPhoneActivity::fail(const char* reason) {
  LOG_ERR("LEO", "Phone %s failed: %s", mode == leoble::Mode::Pair ? "pairing" : "sync", reason);
  snprintf(detail, sizeof(detail), "%s", reason);
  enter(State::Failed);
}

void LeoPhoneActivity::succeed(const char* message) {
  snprintf(detail, sizeof(detail), "%s", message);
  enter(State::Done);
}

void LeoPhoneActivity::handle(leoble::Event& event) {
  using Kind = leoble::Event::Kind;
  switch (event.kind) {
    case Kind::Connected:
      if (state == State::Waiting) enter(State::Connected);
      return;
    case Kind::Disconnected:
      if (state == State::Working) return fail("The phone went out of reach");
      if (state == State::Connected) enter(State::Waiting);
      return;
    case Kind::Secured:
      // Pairing: the phone typed the code and read the token over the protected link.
      if (mode == leoble::Mode::Pair) return succeed("Paired. Sync with phone from now on.");
      return;
    case Kind::Broken:
      return fail(event.payload.c_str());
    case Kind::Message:
      break;
  }
  if (mode != leoble::Mode::Sync) return;

  switch (event.messageKind) {
    case 'S': {
      // The phone is ready over an encrypted link: challenge it, as over WiFi.
      challenge = randomHex(16);
      enter(State::Working);
      if (!leoble::send('C', challenge)) return fail("The phone went out of reach");
      return;
    }
    case 'H': {
      if (!leo::checkHello(token, challenge, event.payload, nonce)) {
        leoble::send('E', "not the phone this reader is paired with");
        return fail("That phone is not paired with this reader");
      }
      std::string upload;
      if (!leostore::readForUpload(upload)) return fail("The list could not be read");
      // How long a reply there is room for, in one piece, beside the list read
      // out of it (under twice the upload) and what Bluetooth needs meanwhile.
      // The phone fits the sheets and notes to it.
      const auto heap = HalMemory::getInternalHeap();
      const size_t beside = 20 * 1024 + 2 * upload.size();
      const size_t room = std::min<size_t>(heap.largestBlockBytes > 4096 ? heap.largestBlockBytes - 4096 : 0,
                                           heap.freeBytes > beside ? heap.freeBytes - beside : 0);
      LOG_INF("LEO", "Free heap %zu, largest block %zu", heap.freeBytes, heap.largestBlockBytes);
      upload += "#room " + std::to_string(room / 4096 * 4096) + "\n";
      const std::string signature = leo::syncSign(token, "up", nonce, upload);
      if (!leoble::send('U', leo::link::uploadPayload(nonce, signature, upload))) {
        return fail("The phone went out of reach");
      }
      since = millis();
      return;
    }
    case 'R': {
      std::string reply = std::move(event.payload);
      leo::SyncReply parsed;
      if (!leo::checkReply(token, nonce, reply)) return fail("The reply was not signed by Leo");
      if (!leo::parseSyncReply(reply, parsed)) return fail("The reply arrived incomplete");
      if (!leostore::applySync(parsed, std::move(reply))) return fail("Could not save. Check the SD card.");
      LOG_INF("LEO", "Synced with phone: rev %u, %u tasks", static_cast<unsigned>(parsed.rev),
              static_cast<unsigned>(parsed.tasks.size()));
      return succeed("The list and training plan are current.");
    }
    case 'E':
      snprintf(detail, sizeof(detail), "Phone: %s", event.payload.c_str());
      enter(State::Failed);
      return;
    default:
      return fail("The phone sent something this reader does not know");
  }
}

void LeoPhoneActivity::loop() {
  if (state == State::Starting) {
    requestUpdateAndWait();  // paint "Starting" before the radio takes the CPU
    begin();
    return;
  }
  if (state == State::Done || state == State::Failed) {
    int x = 0, y = 0;
    if (mappedInput.wasReleased(MappedInputManager::Button::Back) ||
        mappedInput.wasReleased(MappedInputManager::Button::Confirm) || mappedInput.wasScreenTapped(x, y)) {
      finish();
    }
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finish();
    return;
  }
  leoble::Event event;
  while (state != State::Done && state != State::Failed && leoble::poll(event)) handle(event);
  if (state == State::Done || state == State::Failed) return;
  const unsigned long waited = millis() - since;
  if (state == State::Waiting && waited > WAIT_FOR_PHONE_MS) {
    fail(mode == leoble::Mode::Pair ? "No phone paired in time" : "The phone did not come. Is Leo open nearby?");
  } else if (state != State::Waiting && waited > STEP_MS) {
    fail("The phone stopped answering");
  }
  delay(10);
}

void LeoPhoneActivity::render(RenderLock&&) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int footer = metrics.buttonHintsHeight + 8;
  const bool pairing = mode == leoble::Mode::Pair;
  renderer.clearScreen();
  GfxCanvas canvas(renderer);
  const int battery = powerManager.getBatteryPercentage();
  char code[16];
  snprintf(code, sizeof(code), "%03u %03u", static_cast<unsigned>(passkey / 1000),
           static_cast<unsigned>(passkey % 1000));
  switch (state) {
    case State::Starting:
      leoui::drawMessage(canvas, "Phone", "Starting", "Turning on Bluetooth.", footer, battery);
      break;
    case State::Waiting:
      if (pairing) {
        leoui::drawMessage(canvas, "Pair", code,
                           "In the Leo app: Menu, Connections, Pair a reader. Enter this code when asked.", footer,
                           battery);
      } else {
        leoui::drawMessage(canvas, "Sync", "Looking for your phone", "Keep the phone near, with Leo installed.", footer,
                           battery);
      }
      break;
    case State::Connected:
      if (pairing) {
        leoui::drawMessage(canvas, "Pair", code, "Phone found. Enter this code on it.", footer, battery);
      } else {
        leoui::drawMessage(canvas, "Sync", "Phone found", "Starting the trade.", footer, battery);
      }
      break;
    case State::Working:
      leoui::drawMessage(canvas, "Sync", "Syncing", "Trading lists with Leo on your phone.", footer, battery);
      break;
    case State::Done:
      leoui::drawMessage(canvas, pairing ? "Pair" : "Sync", pairing ? "Paired" : "Synced", detail, footer, battery);
      break;
    case State::Failed: {
      const std::string message = std::string(detail) + (pairing ? "." : ". Your list is unchanged.");
      leoui::drawMessage(canvas, pairing ? "Pair" : "Sync", pairing ? "Not paired" : "Not synced", message.c_str(),
                         footer, battery);
      break;
    }
  }
  if (state == State::Done || state == State::Failed || state == State::Waiting) {
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  }
  if (leostore::darkMode()) renderer.invertScreen();
  renderer.displayBuffer();
}
