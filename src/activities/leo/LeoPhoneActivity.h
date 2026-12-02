#pragma once

#include "activities/Activity.h"
#include "leo/LeoBle.h"

// "Pair with phone" and "Sync with phone": the reader talks to the Leo app
// over Bluetooth. Pairing shows a six-digit code to type on the phone, after
// which the phone holds the reader's token. Syncing is the same signed trade
// as "Sync with Leo" over WiFi, with the phone in Leo's place. Either ends by
// restarting the reader, which gives back the memory the radio took.
class LeoPhoneActivity final : public Activity {
 public:
  LeoPhoneActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, leoble::Mode mode)
      : Activity("LeoPhone", renderer, mappedInput), mode(mode) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  bool skipLoopDelay() override { return true; }
  bool preventAutoSleep() override { return true; }
  void render(RenderLock&&) override;

 private:
  enum class State : uint8_t { Starting, Waiting, Connected, Working, Done, Failed };
  const leoble::Mode mode;
  State state = State::Starting;
  bool radioUp = false;
  uint32_t passkey = 0;
  unsigned long since = 0;
  std::string token;
  std::string challenge;
  std::string nonce;
  char detail[96] = {0};

  void begin();
  void handle(leoble::Event& event);
  void fail(const char* reason);
  void succeed(const char* message);
  void enter(State next);
};
