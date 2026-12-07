/*
 * ESP32 CC1101 sub-GHz RF Hacking Tool
 * with integrated 128x64 SSD1306 OLED and on-board BOOT/RST buttons
 *
 * Board:
 * - IdeaSpark ESP32 OLED (ESP32-WROOM-32D + SSD1306 128x64, CH340, JST LiPo)
 *
 * Wiring (CC1101 E07-M1101D):
 *   SPI   : SCK=18, MISO=19, MOSI=23, CSN=5
 *   GDO   : GDO0=32 (bit-banged data), GDO2=33
 *   OLED  : SDA=21, SCL=22, addr 0x3C (already wired on the board)
 *   Input : BOOT=GPIO0, RST=EN
 *
 * Navigation:
 *   BOOT tap        -> DOWN
 *   BOOT double tap -> UP
 *   BOOT triple tap -> BACK
 *   BOOT hold       -> SELECT
 *   RST             -> hardware reset (unchanged)
 *
 * Help / safety:
 *   Help menu entry -> on-screen overlay with gesture hints and quick ref
 *   Jam / Brute Force -> confirm dialog (HOLD=yes, TRIPLE=no)
 *   RX/TX frames -> binary serial log: [type][len][payload] (0=RX, 1=TX)
 *
 * Flashing: hold BOOT, tap RST, release BOOT. The firmware never drives
 * GPIO0 low at runtime, so the UART download mode always stays reachable.
 */

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Preferences.h>

#include "config.h"
#include "radio.h"
#include "ui.h"
#include "menu.h"
#include "storage.h"
#include "buttons.h"

Buttons buttons;

void setup() {
  Serial.begin(115200);
  delay(100);

  // Input first: this also records whether BOOT is held from reset, so a
  // download-mode hold is not mistaken for a menu press.
  buttons.begin();

  // Initialize UI (on-board OLED)
  if (!ui.begin()) {
    Serial.println("OLED init failed!");
    // Continue anyway - the radio and serial console still work headless.
  }

  // Initialize radio
  if (!radio.begin()) {
    ui.clear();
    ui.drawMessage("CC1101 NOT FOUND", "Check wiring", "BOOT:retry");
    ui.display();
    while (digitalRead(BOOT_BTN_PIN) == HIGH) delay(10);
    delay(50);
    while (digitalRead(BOOT_BTN_PIN) == LOW) delay(10);
    ESP.restart();
  }

  // Initialize storage (NVS)
  storage.begin();

  // Apply the radio config the user last confirmed (falls back to the compiled
  // defaults in config.h on first boot or after an incompatible firmware change).
  RadioConfig saved_cfg;
  bool restored = storage.loadRadioConfig(saved_cfg);
  if (restored) {
    radio.applyConfig(saved_cfg);
  }

  const RadioConfig& active = radio.getConfig();
  Serial.printf("Radio config: %s | %.2f MHz | mod %u | %.1f kBaud | %d dBm\n",
                restored ? "restored from NVS" : "compiled defaults",
                active.freq_mhz, active.modulation, active.drate, active.pa);

  // Initialize menu
  menu.begin();

  Serial.println("CC1101 RF Tool ready");
}

void loop() {
  // Update menu (handles active modes)
  menu.loop();

  switch (buttons.poll()) {
    case EV_UP:     menu.onUp();         break;
    case EV_DOWN:   menu.onDown();       break;
    case EV_SELECT: menu.onSelect();     break;
    case EV_BACK:   menu.onLongSelect(); break;
    default:                             break;
  }

  delay(10);
}
