#pragma once
struct HalClock {
  bool available = false;
  bool isAvailable() const { return available; }
};
extern HalClock halClock;
