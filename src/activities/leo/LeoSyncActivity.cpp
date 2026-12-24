#include "LeoSyncActivity.h"

#include <GfxRenderer.h>
#include <HalPowerManager.h>
#include <I18n.h>
#include <LeoSign.h>
#include <LeoTodo.h>
#include <LeoUi.h>
#include <Logging.h>
#include <SecureHttpClient.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <esp_random.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "MappedInputManager.h"
#include "SilentRestart.h"
#include "activities/network/WifiSelectionActivity.h"
#include "components/UITheme.h"
#include "leo/GfxCanvas.h"
#include "leo/LeoStore.h"

namespace {
// Leo answers the challenge at once; the upload waits on its database.
constexpr uint32_t HELLO_TIMEOUT_MS = 8000;
constexpr uint32_t SYNC_TIMEOUT_MS = 20000;
// Leo's service answers "leo?" datagrams on this port with "leo! <http port>".
constexpr uint16_t DISCOVERY_PORT = 8377;
// A Raspberry Pi with WiFi power saving can take seconds to hear a broadcast.
constexpr int DISCOVERY_ROUNDS = 6;
constexpr uint32_t DISCOVERY_WAIT_MS = 800;

// Finds Leo's service on the network the reader is on right now, so no
// address has to be configured and none goes stale when the network changes.
// Returns its base address ("http://172.20.10.9:8377"), or empty.
std::string discoverServer() {
  WiFiUDP udp;
  if (!udp.begin(DISCOVERY_PORT + 1)) return std::string();
  std::string found;
  const IPAddress targets[] = {WiFi.broadcastIP(), IPAddress(255, 255, 255, 255)};
  for (int round = 0; round < DISCOVERY_ROUNDS && found.empty(); ++round) {
    for (const IPAddress& target : targets) {
      udp.beginPacket(target, DISCOVERY_PORT);
      udp.write(reinterpret_cast<const uint8_t*>("leo?"), 4);
      udp.endPacket();
    }
    const unsigned long deadline = millis() + DISCOVERY_WAIT_MS;
    while (found.empty() && static_cast<long>(deadline - millis()) > 0) {
      const int size = udp.parsePacket();
      if (size <= 0) {
        delay(20);
        continue;
      }
      char reply[24] = {0};
      const int length = udp.read(reply, sizeof(reply) - 1);
      if (length < 6 || strncmp(reply, "leo! ", 5) != 0) continue;
      const int port = atoi(reply + 5);
      if (port <= 0 || port > 65535) continue;
      char address[48];
      const IPAddress from = udp.remoteIP();
      snprintf(address, sizeof(address), "http://%u.%u.%u.%u:%d", from[0], from[1], from[2], from[3], port);
      found = address;
    }
  }
  udp.stop();
  return found;
}

// One handshake and upload with one address.
struct Exchange {
  int status = 0;         // HTTP status; 0 or less is silence or a dropped connection
  bool reached = false;   // Leo answered the challenge
  bool impostor = false;  // something answered that does not hold the token
  bool complete = false;
  std::string nonce;
  std::string reply;
};

Exchange exchange(const std::string& server, const std::string& token, const std::string& upload) {
  Exchange result;
  char challenge[33];
  for (int i = 0; i < 4; ++i) snprintf(challenge + 8 * i, 9, "%08lx", static_cast<unsigned long>(esp_random()));
  {
    freeink::SecureHttpClient http;
    http.setInsecure();
    http.setTimeout(HELLO_TIMEOUT_MS);
    if (!http.begin(server + "/reader/sync?c=" + challenge)) return result;
    result.status = http.sendRequest("GET", std::string());
    const std::string hello = result.status == 200 ? http.getString() : std::string();
    http.end();
    if (result.status != 200) return result;  // silence, or an old Leo: the caller decides
    if (!leo::checkHello(token, challenge, hello, result.nonce)) {
      // Something answered that does not hold the token: nothing is sent to it.
      LOG_ERR("LEO", "Sync: %s did not prove it is Leo", server.c_str());
      result.impostor = true;
      result.status = 0;
      return result;
    }
  }
  result.reached = true;
  freeink::SecureHttpClient http;
  http.setInsecure();
  http.setTimeout(SYNC_TIMEOUT_MS);
  if (!http.begin(server + "/reader/sync")) {
    result.status = 0;
    return result;
  }
  http.addHeader("X-Leo-Nonce", result.nonce);
  http.addHeader("X-Leo-Sig", leo::syncSign(token, "up", result.nonce, upload));
  http.addHeader("Content-Type", "text/plain; charset=utf-8");
  result.status = http.sendRequest("POST", upload);
  result.complete = http.responseComplete();
  if (result.status == 200) result.reply = http.getString();
  http.end();
  return result;
}
}  // namespace

void LeoSyncActivity::onEnter() {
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

void LeoSyncActivity::onExit() {
  Activity::onExit();
  // Same teardown as ClockSyncActivity: a restart is how the WiFi stack's
  // memory comes back on this hardware. The reader restarts into Leo, which
  // reads the list that was just stored.
  if (wifiStartedHere && WiFi.getMode() != WIFI_MODE_NULL) {
    WiFi.disconnect(false);
    delay(30);
    silentRestart();
  }
}

void LeoSyncActivity::fail(const char* reason) {
  LOG_ERR("LEO", "Sync failed: %s", reason);
  snprintf(detail, sizeof(detail), "%s", reason);
  state = State::Failed;
  requestUpdate();
}

void LeoSyncActivity::runSync() {
  const leostore::Config config = leostore::loadConfig();
  if (!config.hasServer()) return fail("No token in /leo/config.txt");
  if (WiFi.status() != WL_CONNECTED) return fail("WiFi is not connected");

  std::string upload;
  if (!leostore::readForUpload(upload)) return fail("The list could not be read");

  // Leo is looked for on this network first; then the address it last
  // answered at, for a network that loses the search; then an address
  // written in config.txt.
  std::string servers[3] = {discoverServer(), leostore::lastServer(), config.server};
  for (int i = 1; i < 3; ++i) {
    for (int j = 0; j < i; ++j) {
      if (servers[i] == servers[j]) servers[i].clear();
    }
  }
  LOG_INF("LEO", "Sync: found '%s', last '%s', configured '%s'", servers[0].c_str(), servers[1].c_str(),
          config.server.c_str());

  // The token never leaves the reader. Leo first proves it holds the token by
  // answering a random challenge; only then is the list sent, signed, and Leo's
  // reply is accepted only with Leo's signature (lib/Leo/LeoSign.h).
  Exchange result;
  bool impostor = false;
  bool anyServer = false;
  for (const std::string& server : servers) {
    if (server.empty()) continue;
    anyServer = true;
    result = exchange(server, config.token, upload);
    if (result.status <= 0 && result.reached) {
      // Leo answered and then the connection dropped: once more, from a new
      // challenge. Sending the same changes twice is harmless on Leo's side.
      LOG_ERR("LEO", "Sync: %s dropped the upload; trying again", server.c_str());
      delay(500);
      result = exchange(server, config.token, upload);
    }
    impostor = impostor || result.impostor;
    // Any answer from a server settles it; only silence moves on to the next.
    if (result.status > 0) {
      if (result.status == 200 && server != config.server) leostore::rememberServer(server);
      break;
    }
  }
  upload = std::string();
  const int status = result.status;
  const bool complete = result.complete;
  const std::string& nonce = result.nonce;
  std::string& reply = result.reply;

  if (!anyServer) return fail("Leo was not found on this WiFi");
  if (status <= 0 && impostor) return fail("Something posed as Leo; nothing was sent");
  if (status <= 0) return fail("Could not reach Leo");
  if (status == 403) return fail("Leo refused the token");
  if (status == 404) return fail("Leo needs updating (leo update)");
  if (status != 200) {
    char reason[40];
    snprintf(reason, sizeof(reason), "Leo answered %d", status);
    return fail(reason);
  }

  leo::SyncReply parsed;
  if (!complete) return fail("The reply arrived incomplete");
  if (!leo::checkReply(config.token, nonce, reply)) return fail("The reply was not signed by Leo");
  if (!leo::parseSyncReply(reply, parsed)) return fail("The reply arrived incomplete");
  if (!leostore::applySync(parsed, std::move(reply))) return fail("Could not save. Check the SD card.");
  reply = std::string();

  snprintf(detail, sizeof(detail), "The list and training plan are current.");
  LOG_INF("LEO", "Synced: rev %u, %u tasks", static_cast<unsigned>(parsed.rev),
          static_cast<unsigned>(parsed.tasks.size()));
  state = State::Done;
  requestUpdate();
}

void LeoSyncActivity::loop() {
  if (state == State::Syncing) {
    // Paint "Syncing" before the blocking request.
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

void LeoSyncActivity::render(RenderLock&&) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int footer = metrics.buttonHintsHeight + 8;

  renderer.clearScreen();
  GfxCanvas canvas(renderer);
  switch (state) {
    case State::Syncing:
      leoui::drawMessage(canvas, "Sync", "Syncing", "Trading lists with Leo.", footer,
                         powerManager.getBatteryPercentage());
      break;
    case State::Done:
      leoui::drawMessage(canvas, "Sync", "Synced", detail, footer, powerManager.getBatteryPercentage());
      break;
    case State::Failed: {
      const std::string message = std::string(detail) + ". Your list is unchanged.";
      leoui::drawMessage(canvas, "Sync", "Not synced", message.c_str(), footer, powerManager.getBatteryPercentage());
      break;
    }
  }

  if (state != State::Syncing) {
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  }
  if (leostore::darkMode()) renderer.invertScreen();
  renderer.displayBuffer();
}
