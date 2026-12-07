#ifndef UI_H
#define UI_H

#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Wire.h>
#include "config.h"
#include "radio.h"

class UI {
public:
  UI();
  bool begin();
  void clear();
  void display();
  
  // Drawing primitives
  void drawHeader(const char* title, const RadioStatus& status, const RadioConfig& config);
  void drawStatusBar(const RadioStatus& status, const RadioConfig& config);
  void drawMenu(uint8_t selected, const char* items[], uint8_t count, uint8_t scroll_offset, uint8_t start_y = 12);
  // Carousel menu used by the main screen: the selected entry is pinned inside
  // the physically yellow top band (inverted) and the next entries follow in
  // the blue area below it.
  void drawTopMenu(uint8_t selected, const char* items[], uint8_t count);
  void drawValueEditor(const char* label, const char* value, bool editing, uint8_t cursor_pos);
  void drawMessage(const char* line1, const char* line2 = nullptr, const char* line3 = nullptr);
  void drawHelpScreen(const char* title, const char* line1, const char* line2, const char* line3);
  void drawProgressBar(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t percent);
  void drawFrequencyDisplay(float freq_mhz, int8_t rssi);
  void drawScanResult(float freq, int8_t rssi, bool scanning);
  // Live spectrum: bars are current RSSI, the thin caps are peak-hold.
  void drawSpectrum(const int8_t* bins, const int8_t* peaks, uint8_t count,
                    float start_mhz, float stop_mhz,
                    float best_freq, int8_t best_rssi);
  // Pulse-width histogram + estimated symbol period after a raw capture.
  void drawTimingAnalyzer(const Radio::TimingStats& stats, const char* decode_text);
  void drawRecordingStatus(uint16_t bytes_used, uint8_t frame_count, bool recording);
  void drawSplashScreen();
  void drawAboutScreen(uint32_t uptime_ms, size_t free_heap);
  
  // Helpers
  void drawCenteredText(uint8_t y, const char* text, uint8_t text_size = 1);
  void drawRightAlignedText(uint8_t y, const char* text, uint8_t text_size = 1);
  void drawSignalBars(uint8_t x, uint8_t y, int8_t rssi);

  Adafruit_SSD1306& getDisplay() { return display_; }

private:
  Adafruit_SSD1306 display_;
  uint32_t last_status_update_;
};

extern UI ui;

#endif