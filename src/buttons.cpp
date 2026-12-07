#include "buttons.h"

// Returns true when the debounced state changed. Check b.stable afterwards:
// LOW means pressed, HIGH means released.
static bool debounce(BtnState& b, uint32_t now) {
  bool raw = digitalRead(b.pin);
  if (raw != b.raw) {
    b.raw = raw;
    b.edge_ms = now;
  }

  if ((now - b.edge_ms) >= BTN_DEBOUNCE_MS && b.stable != b.raw) {
    b.stable = b.raw;
    return true;
  }
  return false;
}

static void initState(BtnState& b, uint8_t pin) {
  b.pin = pin;
  b.raw = digitalRead(pin);
  b.stable = b.raw;
  b.edge_ms = millis();
  b.press_ms = b.edge_ms;
  b.long_fired = false;
  b.held_at_start = (b.stable == LOW);
}

Buttons::Buttons()
  : click_count_(0), click_pending_(false), last_release_ms_(0) {
}

void Buttons::begin() {
  pinMode(BOOT_BTN_PIN, INPUT_PULLUP);
  initState(boot_, BOOT_BTN_PIN);

#if RST_SENSE_MODE
  pinMode(RST_SENSE_PIN, INPUT_PULLUP);
  initState(rst_, RST_SENSE_PIN);
#endif

#if EXTRA_BUTTONS
  const uint8_t pins[3] = {EXT_BTN_UP, EXT_BTN_DOWN, EXT_BTN_SELECT};
  for (uint8_t i = 0; i < 3; i++) {
    pinMode(pins[i], INPUT_PULLUP);
    initState(extra_[i], pins[i]);
  }
#endif
}

ButtonEvent Buttons::poll() {
  uint32_t now = millis();

  ButtonEvent ev = pollBoot(now);
  if (ev != EV_NONE) return ev;

#if RST_SENSE_MODE
  if (debounce(rst_, now)) {
    if (rst_.stable == LOW) {
      rst_.press_ms = now;
    } else if ((now - rst_.press_ms) < RST_SHORT_MAX_MS) {
      return EV_SELECT;
    }
  }
#endif

  return pollExtra(now);
}

ButtonEvent Buttons::pollBoot(uint32_t now) {
  if (debounce(boot_, now)) {
    if (boot_.stable == LOW) {
      boot_.press_ms = now;
      boot_.long_fired = false;
    } else {
      uint32_t held = now - boot_.press_ms;

      if (boot_.held_at_start) {
        // BOOT was already down when the firmware started (download mode
        // request). Swallow that hold so it cannot leak into the menu.
        boot_.held_at_start = false;
      } else if (!boot_.long_fired && held < BTN_LONG_PRESS_MS) {
        if (click_count_ < 3) click_count_++;
        last_release_ms_ = now;
        click_pending_ = true;
      }
    }
  }

  // Hold: fire once, but not for a press that started before setup().
  if (boot_.stable == LOW && !boot_.long_fired && !boot_.held_at_start &&
      (now - boot_.press_ms) >= BTN_LONG_PRESS_MS) {
    boot_.long_fired = true;
    click_pending_ = false;
    click_count_ = 0;
    return EV_SELECT;   // hold -> SELECT
  }

  // Resolve a burst of clicks once the button has been idle long enough.
  if (click_pending_ && boot_.stable == HIGH &&
      (now - last_release_ms_) >= BTN_CLICK_WINDOW_MS) {
    click_pending_ = false;
    uint8_t clicks = click_count_;
    click_count_ = 0;

    if (clicks == 1) return EV_DOWN;   // single tap -> DOWN
    if (clicks == 2) return EV_UP;     // double tap -> UP
    return EV_BACK;                    // triple tap -> BACK
  }

  return EV_NONE;
}

ButtonEvent Buttons::pollExtra(uint32_t now) {
#if EXTRA_BUTTONS
  static const ButtonEvent events[3] = {EV_UP, EV_DOWN, EV_SELECT};
  for (uint8_t i = 0; i < 3; i++) {
    if (debounce(extra_[i], now) && extra_[i].stable == LOW) {
      extra_[i].press_ms = now;
      return events[i];
    }
  }
#else
  (void)now;
#endif
  return EV_NONE;
}
