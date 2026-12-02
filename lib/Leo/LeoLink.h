#pragma once
// Leo's Bluetooth link between the reader and the phone. Must match
// Sources/LeoCore/Link.swift in the app.
//
// The reader is the peripheral: it advertises Leo's service only while its
// pairing or sync screen is open, and the phone connects. The exchange is the
// same signed one as the WiFi sync (LeoSign.h), carried as messages:
//
//   phone  -> reader  'S' start      (empty)   the link is encrypted; begin
//   reader -> phone   'C' challenge  32 hex
//   phone  -> reader  'H' hello      "leo1 <nonce> <proof>\n", as Leo answers over WiFi
//   reader -> phone   'U' upload     "<nonce>\n<signature>\n" then the upload
//   phone  -> reader  'R' reply      "sig <hex>\n" then the reply, as over WiFi
//   either way        'E' failure    a line saying what went wrong
//
// A message is its kind (one byte), its length (four bytes, little-endian)
// and its payload, cut into pieces that fit one Bluetooth write or
// notification. Pairing is separate: the reader shows a six-digit code, the
// phone's pairing prompt asks for it, and over that link the phone reads the
// reader's token from the key characteristic.
#include <cstddef>
#include <cstdint>
#include <string>

namespace leo::link {

constexpr const char* SERVICE_UUID = "6c656f00-4c65-6f20-8e8c-2a7b1d0c4257";
constexpr const char* TO_PHONE_UUID = "6c656f01-4c65-6f20-8e8c-2a7b1d0c4257";   // notify
constexpr const char* TO_READER_UUID = "6c656f02-4c65-6f20-8e8c-2a7b1d0c4257";  // write, encrypted
constexpr const char* KEY_UUID = "6c656f03-4c65-6f20-8e8c-2a7b1d0c4257";        // read, encrypted and authenticated
constexpr const char* MODE_UUID = "6c656f04-4c65-6f20-8e8c-2a7b1d0c4257";       // read: "pair" or "sync"
// iOS keeps a paired device's layout per service and offers apps no way to
// clear it: never change the characteristics below without changing all the
// identifiers too (and Link.swift with them).
// The service offers the same characteristics, in the same order, on both
// screens: iOS keeps a paired device's layout and may not look again, so a
// layout that changed between pairing and syncing would mislead it. The key
// is empty except while pairing; the mode says which screen is open.

constexpr size_t HEADER_BYTES = 5;
// Larger than any reply a full list, program and routine can make.
constexpr size_t MAX_MESSAGE_BYTES = 112 * 1024;

// Kind byte, length, payload.
std::string frame(char kind, const std::string& payload);

// Puts pieces back together into messages. Pieces arrive in order (one
// connection, acknowledged writes or ordered notifications).
class Assembler {
 public:
  // False when the bytes cannot be a message (too long, or memory ran out);
  // the assembler is then reset.
  bool feed(const uint8_t* data, size_t size);
  bool ready() const { return state == State::Ready; }
  char kind() const { return messageKind; }
  // The payload of the message that is ready; the assembler starts again.
  std::string take();
  void reset();

 private:
  enum class State : uint8_t { Header, Payload, Ready };
  State state = State::Header;
  uint8_t header[HEADER_BYTES] = {0};
  size_t headerFill = 0;
  char messageKind = 0;
  size_t expected = 0;
  std::string payload;
};

// The upload message's payload, and back.
std::string uploadPayload(const std::string& nonce, const std::string& signature, const std::string& body);
bool parseUpload(const std::string& payload, std::string& nonce, std::string& signature, std::string& body);

}  // namespace leo::link
