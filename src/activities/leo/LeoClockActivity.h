#pragma once

#include "activities/Activity.h"

// Sets the reader's clock from the network so Leo knows what day it is. The
// X3/X4 keep time through sleep but lose it when fully powered off.
class LeoClockActivity final : public Activity {
 public:
  explicit LeoClockActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("LeoClock", renderer, mappedInput) {}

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
  char dateLine[24] = {0};

  void runSync();
};
