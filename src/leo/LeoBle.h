#pragma once
// The reader's side of Leo's Bluetooth link (lib/Leo/LeoLink.h): a GATT
// server that is up only while the pairing or sync screen is open. NimBLE's
// callbacks run on its own task; they only queue events here, and the screen
// takes them in its loop.
#include <cstdint>
#include <string>

namespace leoble {

enum class Mode : uint8_t {
  Pair,  // shows a passkey; a phone that enters it may read the token
  Sync,  // a paired phone trades the list
};

struct Event {
  enum class Kind : uint8_t { Connected, Disconnected, Secured, Message, Broken };
  Kind kind = Kind::Broken;
  char messageKind = 0;
  std::string payload;  // Message: the payload; Broken: why
};

// Starts Bluetooth and advertises Leo's service. `token` is what a paired
// phone may read (Pair); `passkey` is the six-digit code shown on screen.
// False if the stack could not start.
bool start(Mode mode, const std::string& token, uint32_t passkey);
// Stops advertising and the stack. The screen restarts the reader afterwards.
void stop();
bool poll(Event& out);
// Sends a whole message to the connected phone, cut to the link's size.
bool send(char kind, const std::string& payload);
// The phone that is connected, for the screen: true once a phone has connected.
bool connected();

}  // namespace leoble
