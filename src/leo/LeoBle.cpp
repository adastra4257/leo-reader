#include "LeoBle.h"

#include <Arduino.h>
#include <LeoLink.h>
#include <Logging.h>
#include <NimBLEDevice.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <deque>

namespace leoble {
namespace {

// The largest MTU asked for; iOS settles at 185 or more, and each piece is that less 3.
constexpr uint16_t WANTED_MTU = 247;
constexpr size_t MAX_QUEUED = 8;

SemaphoreHandle_t lock = nullptr;
std::deque<Event> queue;
leo::link::Assembler assembler;
NimBLEServer* server = nullptr;
NimBLECharacteristic* toPhone = nullptr;
volatile uint16_t connection = BLE_HS_CONN_HANDLE_NONE;
volatile uint16_t pieceBytes = 20;
uint32_t shownPasskey = 0;

void push(Event event) {
  if (lock == nullptr) return;
  xSemaphoreTake(lock, portMAX_DELAY);
  if (queue.size() < MAX_QUEUED) queue.push_back(std::move(event));
  xSemaphoreGive(lock);
}

void pushSimple(Event::Kind kind, const char* why = "") {
  Event event;
  event.kind = kind;
  event.payload = why;
  push(std::move(event));
}

class ServerCallbacks : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer*, NimBLEConnInfo& info) override {
    LOG_INF("LEO", "BLE connect: bonded %d, encrypted %d", info.isBonded(), info.isEncrypted());
    connection = info.getConnHandle();
    pieceBytes = 20;
    assembler.reset();
    pushSimple(Event::Kind::Connected);
  }
  void onDisconnect(NimBLEServer*, NimBLEConnInfo&, int reason) override {
    LOG_INF("LEO", "BLE disconnect: reason %d (0x%x)", reason, reason);
    connection = BLE_HS_CONN_HANDLE_NONE;
    char why[24];
    snprintf(why, sizeof(why), "reason %d", reason);
    pushSimple(Event::Kind::Disconnected, why);
  }
  void onMTUChange(uint16_t mtu, NimBLEConnInfo&) override {
    LOG_INF("LEO", "BLE MTU %u", mtu);
    pieceBytes = mtu > 3 ? mtu - 3 : 20;
  }
  void onAuthenticationComplete(NimBLEConnInfo& info) override {
    LOG_INF("LEO", "BLE security: encrypted %d, authenticated %d, bonded %d", info.isEncrypted(), info.isAuthenticated(),
            info.isBonded());
  }
  uint32_t onPassKeyDisplay() override { return shownPasskey; }
};

// Pairing is done when the phone has read the token over the protected link,
// not merely when the link was encrypted.
class KeyCallbacks : public NimBLECharacteristicCallbacks {
  void onRead(NimBLECharacteristic*, NimBLEConnInfo& info) override {
    if (info.isEncrypted() && info.isAuthenticated()) pushSimple(Event::Kind::Secured);
  }
};

class ToReaderCallbacks : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* characteristic, NimBLEConnInfo& info) override {
    // The characteristic is encrypted-write only; this is a second guard.
    if (!info.isEncrypted()) return;
    const NimBLEAttValue& value = characteristic->getValue();
    if (!assembler.feed(value.data(), value.size())) {
      pushSimple(Event::Kind::Broken, "a message could not be read");
      return;
    }
    if (assembler.ready()) {
      LOG_INF("LEO", "BLE message '%c' from the phone", assembler.kind());
      Event event;
      event.kind = Event::Kind::Message;
      event.messageKind = assembler.kind();
      event.payload = assembler.take();
      push(std::move(event));
    }
  }
};

ServerCallbacks serverCallbacks;
ToReaderCallbacks toReaderCallbacks;
KeyCallbacks keyCallbacks;

}  // namespace

bool start(const Mode mode, const std::string& token, const uint32_t passkey) {
  if (lock == nullptr) lock = xSemaphoreCreateMutex();
  if (lock == nullptr) return false;
  shownPasskey = passkey;
  if (NimBLEDevice::isInitialized()) NimBLEDevice::deinit(true);
  if (!NimBLEDevice::init("Leo reader")) return false;
  NimBLEDevice::setMTU(WANTED_MTU);
  // Bonded, protected from a man in the middle by the code on screen, LE Secure Connections.
  NimBLEDevice::setSecurityAuth(true, true, true);
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_ONLY);
  NimBLEDevice::setSecurityPasskey(passkey);

  server = NimBLEDevice::createServer();
  server->setCallbacks(&serverCallbacks, false);
  server->advertiseOnDisconnect(true);
  NimBLEService* service = server->createService(leo::link::SERVICE_UUID);
  // The same characteristics in the same order on both screens (LeoLink.h says why).
  // The key is readable only over a link the phone authenticated with the code on screen,
  // and holds the token only while pairing.
  NimBLECharacteristic* key = service->createCharacteristic(
      leo::link::KEY_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::READ_ENC | NIMBLE_PROPERTY::READ_AUTHEN);
  key->setValue(mode == Mode::Pair ? token : std::string());
  if (mode == Mode::Pair) key->setCallbacks(&keyCallbacks);
  NimBLECharacteristic* modeValue = service->createCharacteristic(leo::link::MODE_UUID, NIMBLE_PROPERTY::READ);
  modeValue->setValue(mode == Mode::Pair ? "pair" : "sync");
  toPhone = service->createCharacteristic(leo::link::TO_PHONE_UUID, NIMBLE_PROPERTY::NOTIFY);
  NimBLECharacteristic* toReader = service->createCharacteristic(
      leo::link::TO_READER_UUID, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_ENC);
  toReader->setCallbacks(&toReaderCallbacks);
  server->start();

  NimBLEAdvertising* advertising = NimBLEDevice::getAdvertising();
  advertising->addServiceUUID(leo::link::SERVICE_UUID);
  advertising->setName("Leo reader");
  advertising->enableScanResponse(true);
  if (!advertising->start()) {
    stop();
    return false;
  }
  LOG_INF("LEO", "Bluetooth up (%s), free heap %u", mode == Mode::Pair ? "pair" : "sync",
          static_cast<unsigned>(ESP.getFreeHeap()));
  return true;
}

void stop() {
  if (NimBLEDevice::isInitialized()) {
    NimBLEDevice::getAdvertising()->stop();
    NimBLEDevice::deinit(true);
  }
  server = nullptr;
  toPhone = nullptr;
  connection = BLE_HS_CONN_HANDLE_NONE;
  assembler.reset();
  if (lock != nullptr) {
    xSemaphoreTake(lock, portMAX_DELAY);
    queue.clear();
    xSemaphoreGive(lock);
  }
}

bool poll(Event& out) {
  if (lock == nullptr) return false;
  xSemaphoreTake(lock, portMAX_DELAY);
  const bool any = !queue.empty();
  if (any) {
    out = std::move(queue.front());
    queue.pop_front();
  }
  xSemaphoreGive(lock);
  return any;
}

bool connected() { return connection != BLE_HS_CONN_HANDLE_NONE; }

bool send(const char kind, const std::string& payload) {
  if (toPhone == nullptr || connection == BLE_HS_CONN_HANDLE_NONE) return false;
  LOG_INF("LEO", "BLE message '%c' to the phone, %u bytes", kind, static_cast<unsigned>(payload.size()));
  const std::string framed = leo::link::frame(kind, payload);
  size_t pos = 0;
  while (pos < framed.size()) {
    if (connection == BLE_HS_CONN_HANDLE_NONE) return false;
    const size_t n = std::min<size_t>(pieceBytes, framed.size() - pos);
    // A notification is refused while the stack's buffers are full: wait and try the same piece again.
    int tries = 0;
    while (!toPhone->notify(reinterpret_cast<const uint8_t*>(framed.data() + pos), n, connection)) {
      if (++tries > 200) return false;
      delay(10);
    }
    pos += n;
  }
  return true;
}

}  // namespace leoble
