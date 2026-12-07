#ifndef BUTTONS_H
#define BUTTONS_H

#include <Arduino.h>
#include "config.h"

enum ButtonEvent : uint8_t {
  EV_NONE = 0,
  EV_UP,
  EV_DOWN,
  EV_SELECT,
  EV_BACK
};

// State for one active-low input with software debounce.
struct BtnState {
  uint8_t pin;
  bool raw;
  bool stable;
  uint32_t edge_ms;
  uint32_t press_ms;
  bool long_fired;
  bool held_at_start;
};

// Gesture input for the IdeaSpark board.
//
// BOOT (GPIO0) - current mapping:
//   tap        -> EV_DOWN
//   double tap -> EV_UP
//   triple tap -> EV_BACK
//   hold       -> EV_SELECT
//
// Optional RST_SENSE_MODE: short RST press -> EV_SELECT.
// Optional EXTRA_BUTTONS: three direct-mapped buttons.
class Buttons {
public:
  Buttons();
  void begin();

  // Call from loop() every few milliseconds. Returns at most one event.
  ButtonEvent poll();

private:
  ButtonEvent pollBoot(uint32_t now);
  ButtonEvent pollExtra(uint32_t now);

  BtnState boot_;
  uint8_t click_count_;
  bool click_pending_;
  uint32_t last_release_ms_;

#if RST_SENSE_MODE
  BtnState rst_;
#endif

#if EXTRA_BUTTONS
  BtnState extra_[3];
#endif
};

#endif
