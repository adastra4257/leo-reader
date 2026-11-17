#pragma once

#include "activities/Activity.h"

// "Sync with Leo": joins WiFi, uploads the reader's list to Leo's server, and
// replaces it with the list the server sends back. The reader's list is only
// replaced by a reply that arrived whole; any failure leaves it as it was.
class LeoSyncActivity final : public Activity {
 public:
  explicit LeoSyncActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("LeoSync", renderer, mappedInput) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  bool skipLoopDelay() override { return true; }
  bool preventAutoSleep() override { return true; }
  void render(RenderLock&&) override;

 private:
  enum class State { Syncing, Done, Failed };
  State state = State::Syncing;
  bool wifiStartedHere = false;
  // Second line of the result screen.
  char detail[64] = {0};

  void runSync();
  void fail(const char* reason);
};
