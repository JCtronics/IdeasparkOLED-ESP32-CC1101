#include "ui.h"

UI ui;

UI::UI() : display_(OLED_WIDTH, OLED_HEIGHT, &Wire, OLED_RESET), last_status_update_(0) {}

bool UI::begin() {
  Wire.begin(OLED_SDA, OLED_SCL);
  Wire.setClock(400000);   // the on-board SSD1306 handles fast mode

  if (!display_.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    return false;
  }
  
  display_.clearDisplay();
  display_.setTextColor(WHITE);
  display_.setTextWrap(false);
  display_.display();
  
  drawSplashScreen();
  delay(1000);
  
  return true;
}

void UI::clear() {
  display_.clearDisplay();
}

void UI::display() {
  display_.display();
}

void UI::drawHeader(const char* title, const RadioStatus& status, const RadioConfig& config) {
  display_.fillRect(0, 0, OLED_WIDTH, 10, WHITE);
  display_.setTextColor(BLACK);
  display_.setCursor(2, 1);
  display_.print(title);
  
  // Right side: freq
  char freq_str[16];
  dtostrf(config.freq_mhz, 6, 2, freq_str);
  strcat(freq_str, "M");
  int16_t x1, y1;
  uint16_t w, h;
  display_.getTextBounds(freq_str, 0, 0, &x1, &y1, &w, &h);
  display_.setCursor(OLED_WIDTH - w - 2, 1);
  display_.print(freq_str);
  
  display_.setTextColor(WHITE);
}

void UI::drawStatusBar(const RadioStatus& status, const RadioConfig& config) {
  uint8_t y = OLED_HEIGHT - 8;
  display_.drawFastHLine(0, y - 1, OLED_WIDTH, WHITE);
  
  // RSSI
  char rssi_str[16];
  snprintf(rssi_str, sizeof(rssi_str), "RSSI:%ddBm", status.rssi);
  display_.setCursor(2, y);
  display_.print(rssi_str);
  
  // Modulation
  const char* mod_names[] = {"2FSK", "GFSK", "ASK", "4FSK", "MSK"};
  const char* mod = (config.modulation <= 4) ? mod_names[config.modulation] : "UNK";
  display_.setCursor(55, y);
  display_.print(mod);
  
  // PA
  char pa_str[16];
  snprintf(pa_str, sizeof(pa_str), "P:%ddBm", config.pa);
  display_.setCursor(90, y);
  display_.print(pa_str);
}

void UI::drawHelpScreen(const char* title, const char* line1, const char* line2, const char* line3) {
  clear();
  drawHeader(title, radio.getStatus(), radio.getConfig());
  display_.setCursor(2, 16);
  display_.print(line1);
  display_.setCursor(2, 28);
  display_.print(line2);
  display_.setCursor(2, 40);
  display_.print(line3);
  display_.setCursor(2, 50);
  display_.print("TRIPLE:back");
  display();
}

void UI::drawMenu(uint8_t selected, const char* items[], uint8_t count, uint8_t scroll_offset, uint8_t start_y) {
  const uint8_t ITEM_HEIGHT = 10;
  const uint8_t VISIBLE_ITEMS = 5;
  
  for (uint8_t i = 0; i < VISIBLE_ITEMS && (scroll_offset + i) < count; i++) {
    uint8_t idx = scroll_offset + i;
    uint8_t y = start_y + i * ITEM_HEIGHT;
    
    if (idx == selected) {
      display_.fillRect(0, y - 1, OLED_WIDTH, ITEM_HEIGHT, WHITE);
      display_.setTextColor(BLACK);
    } else {
      display_.setTextColor(WHITE);
    }
    
    display_.setCursor(2, y);
    display_.print(items[idx]);
  }
  
  display_.setTextColor(WHITE);
  
  // Scroll indicator
  if (count > VISIBLE_ITEMS) {
    uint8_t bar_height = (VISIBLE_ITEMS * 52) / count;
    uint8_t bar_pos = 52 * scroll_offset / (count - VISIBLE_ITEMS);
    display_.fillRect(OLED_WIDTH - 3, 10 + bar_pos, 2, bar_height, WHITE);
  }
}

void UI::drawTopMenu(uint8_t selected, const char* items[], uint8_t count) {
  if (count == 0 || selected >= count) return;

  // The top 16 physical rows of this panel emit yellow, the remaining 48 rows
  // emit blue. Pinning the highlighted entry inside the yellow band makes the
  // inverted highlight actually look yellow instead of a blue/white bar.
  const uint8_t BAND_HEIGHT   = 16;
  const uint8_t TEXT_X        = 3;
  const uint8_t SELECTED_Y    = 4;   // 8px font centred in the 16px band
  const uint8_t FIRST_ITEM_Y  = 18;
  const uint8_t ITEM_PITCH    = 15;
  const uint8_t BELOW_ITEMS   = 3;

  display_.setTextSize(1);

  // Highlighted row: full yellow band lit, text punched out black.
  display_.fillRect(0, 0, OLED_WIDTH, BAND_HEIGHT, WHITE);
  display_.setTextColor(BLACK);
  display_.setCursor(TEXT_X, SELECTED_Y);
  display_.print(items[selected]);

  // Following entries: lit pixels appear blue on the black lower half.
  display_.setTextColor(WHITE);
  for (uint8_t i = 1; i <= BELOW_ITEMS && i < count; i++) {
    uint8_t idx = (selected + i) % count;   // wrap so the list cycles
    display_.setCursor(TEXT_X, FIRST_ITEM_Y + (i - 1) * ITEM_PITCH);
    display_.print(items[idx]);
  }
}

void UI::drawValueEditor(const char* label, const char* value, bool editing, uint8_t cursor_pos) {
  display_.setCursor(2, 14);
  display_.print(label);
  
  display_.setCursor(2, 26);
  if (editing) {
    display_.print("> ");
    display_.print(value);
    display_.print(" <");
    // Cursor indicator
    uint8_t char_w = 6;
    uint8_t cursor_x = 2 + 2 + cursor_pos * char_w;
    display_.drawFastVLine(cursor_x, 26, 8, WHITE);
  } else {
    display_.print(value);
  }
  
  // Hint
  display_.setCursor(2, 50);
  display_.setTextSize(1);
  if (editing) {
    display_.print("UP/DN:change HOLD:ok");
  } else {
    display_.print("HOLD:edit  TRIPLE:back");
  }
}

void UI::drawMessage(const char* line1, const char* line2, const char* line3) {
  display_.setCursor(2, 16);
  display_.print(line1);
  if (line2) {
    display_.setCursor(2, 28);
    display_.print(line2);
  }
  if (line3) {
    display_.setCursor(2, 40);
    display_.print(line3);
  }
}

void UI::drawProgressBar(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t percent) {
  display_.drawRect(x, y, w, h, WHITE);
  uint8_t fill = (w - 2) * percent / 100;
  display_.fillRect(x + 1, y + 1, fill, h - 2, WHITE);
}

void UI::drawFrequencyDisplay(float freq_mhz, int8_t rssi) {
  char freq_str[16];
  dtostrf(freq_mhz, 7, 3, freq_str);
  
  display_.setTextSize(2);
  display_.setCursor(8, 16);
  display_.print(freq_str);
  display_.print(" MHz");
  
  display_.setTextSize(1);
  display_.setCursor(2, 40);
  display_.print("RSSI: ");
  display_.print(rssi);
  display_.print(" dBm");
  
  drawSignalBars(2, 48, rssi);
}

void UI::drawScanResult(float freq, int8_t rssi, bool scanning) {
  drawFrequencyDisplay(freq, rssi);
  
  display_.setCursor(2, 56);
  if (scanning) {
    display_.print("Scanning...");
  } else {
    display_.print("Done. TRIPLE:back");
  }
}

void UI::drawSpectrum(const int8_t* bins, const int8_t* peaks, uint8_t count,
                      float start_mhz, float stop_mhz,
                      float best_freq, int8_t best_rssi) {
  if (count == 0) return;

  const uint8_t top = 11;
  const uint8_t base = 48;
  const int16_t range = base - top;          // 37 px
  const uint8_t bar_w = (OLED_WIDTH / count) ? (OLED_WIDTH / count) : 1;

  // Map -110..-30 dBm onto the chart height.
  for (uint8_t i = 0; i < count; i++) {
    uint8_t x = i * bar_w;

    int16_t r = bins[i];
    int16_t h = ((r + 110) * range) / 80;
    if (h < 0) h = 0;
    if (h > range) h = range;
    if (h > 0) display_.fillRect(x, base - h, bar_w, h, WHITE);

    int16_t p = peaks[i];
    int16_t ph = ((p + 110) * range) / 80;
    if (ph < 0) ph = 0;
    if (ph > range) ph = range;
    if (peaks[i] > -110) display_.fillRect(x, base - ph, bar_w, 1, WHITE);
  }

  // Small tick marking the strongest bin of the current sweep.
  if (stop_mhz > start_mhz && best_freq >= start_mhz && best_freq <= stop_mhz) {
    int16_t b = (int16_t)(((best_freq - start_mhz) / (stop_mhz - start_mhz)) * (count - 1));
    if (b >= 0 && b < count) display_.fillRect(b * bar_w, top, bar_w, 2, WHITE);
  }

  // Bottom readout: strongest frequency + level.
  char fbuf[12];
  dtostrf(best_freq, 6, 2, fbuf);
  char line[28];
  snprintf(line, sizeof(line), "%s MHz  %ddBm", fbuf, best_rssi);
  display_.setCursor(2, 54);
  display_.print(line);
}

void UI::drawTimingAnalyzer(const Radio::TimingStats& stats, const char* decode_text) {
  char line[28];
  snprintf(line, sizeof(line), "1T~%uus  N=%u", stats.symbol_us, stats.pulses);
  display_.setCursor(2, 11);
  display_.print(line);

  const uint8_t top = 20;
  const uint8_t base = 44;
  const int16_t range = base - top;          // 24 px
  const uint8_t bar_w = OLED_WIDTH / TIMING_HIST_BUCKETS;

  uint16_t maxc = 1;
  for (uint8_t i = 0; i < TIMING_HIST_BUCKETS; i++) {
    if (stats.hist[i] > maxc) maxc = stats.hist[i];
  }

  for (uint8_t i = 0; i < TIMING_HIST_BUCKETS; i++) {
    uint8_t x = i * bar_w;
    int16_t h = ((int32_t)stats.hist[i] * range) / maxc;
    if (h < 0) h = 0;
    if (h > range) h = range;

    if (i == stats.dominant_bucket) {
      // Outline the estimated 1T bucket so it is easy to spot at a glance.
      display_.drawRect(x, top, bar_w - 1, range + 1, WHITE);
    }
    if (h > 0) display_.fillRect(x + 1, base - h, bar_w - 2, h, WHITE);
  }

  snprintf(line, sizeof(line), "min%u max%uus", stats.min_us, stats.max_us);
  display_.setCursor(2, 46);
  display_.print(line);

  display_.setCursor(2, 56);
  display_.print((decode_text && decode_text[0]) ? decode_text : "TRIPLE:back");
}

void UI::drawRecordingStatus(uint16_t bytes_used, uint8_t frame_count, bool recording) {
  display_.setCursor(2, 16);
  display_.print(recording ? "RECORDING..." : "RECORD BUFFER");
  
  char buf_str[32];
  snprintf(buf_str, sizeof(buf_str), "Used: %d/%d bytes", bytes_used, RECORD_BUFFER_SIZE);
  display_.setCursor(2, 28);
  display_.print(buf_str);
  
  snprintf(buf_str, sizeof(buf_str), "Frames: %d", frame_count);
  display_.setCursor(2, 40);
  display_.print(buf_str);
  
  uint8_t percent = (bytes_used * 100) / RECORD_BUFFER_SIZE;
  drawProgressBar(2, 50, OLED_WIDTH - 4, 8, percent);
}

void UI::drawSplashScreen() {
  clear();
  display_.setTextSize(2);
  drawCenteredText(14, "CC1101");
  drawCenteredText(32, "RF Tool");
  display_.setTextSize(1);
  drawCenteredText(52, "Initializing...");
  display();
}

void UI::drawAboutScreen(uint32_t uptime_ms, size_t free_heap) {
  clear();
  display_.setTextSize(1);
  display_.setCursor(2, 2);
  display_.print("PINOUT REFERENCE");
  
  display_.setCursor(2, 12);
  display_.print("CC1101 (VSPI):");
  display_.setCursor(2, 20);
  display_.print("SCK  = GPIO18");
  display_.setCursor(2, 28);
  display_.print("MISO = GPIO19");
  display_.setCursor(2, 36);
  display_.print("MOSI = GPIO23");
  display_.setCursor(2, 44);
  display_.print("CS   = GPIO5");
  display_.setCursor(2, 52);
  display_.print("GDO0 = GPIO32");
  display_.setCursor(2, 60);
  display_.print("GDO2 = GPIO33");
  display();
  delay(2000);
  
  clear();
  display_.setCursor(2, 2);
  display_.print("PINOUT REFERENCE (cont)");
  
  display_.setCursor(2, 12);
  display_.print("microSD Card:");
  display_.setCursor(2, 20);
  display_.print("CS   = GPIO4");
  display_.setCursor(2, 28);
  display_.print("MOSI = GPIO23 (shared)");
  display_.setCursor(2, 36);
  display_.print("MISO = GPIO19 (shared)");
  display_.setCursor(2, 44);
  display_.print("SCK  = GPIO18 (shared)");
  
  display_.setCursor(2, 52);
  display_.print("OLED I2C:");
  display_.setCursor(2, 60);
  display_.print("SDA=21 SCL=22");
  display_.setCursor(2, 68);
  display_.print("TRIPLE:back");
  display();
}

void UI::drawCenteredText(uint8_t y, const char* text, uint8_t text_size) {
  display_.setTextSize(text_size);
  int16_t x1, y1;
  uint16_t w, h;
  display_.getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
  display_.setCursor((OLED_WIDTH - w) / 2, y);
  display_.print(text);
}

void UI::drawRightAlignedText(uint8_t y, const char* text, uint8_t text_size) {
  display_.setTextSize(text_size);
  int16_t x1, y1;
  uint16_t w, h;
  display_.getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
  display_.setCursor(OLED_WIDTH - w - 2, y);
  display_.print(text);
}

void UI::drawSignalBars(uint8_t x, uint8_t y, int8_t rssi) {
  // Convert RSSI to 0-4 bars
  // RSSI typically -100 to -30 dBm
  int8_t bars = 0;
  if (rssi > -50) bars = 4;
  else if (rssi > -65) bars = 3;
  else if (rssi > -80) bars = 2;
  else if (rssi > -95) bars = 1;
  
  for (int i = 0; i < 4; i++) {
    uint8_t bar_h = 2 + i * 2;
    if (i < bars) {
      display_.fillRect(x + i * 4, y + 6 - bar_h, 3, bar_h, WHITE);
    } else {
      display_.drawRect(x + i * 4, y + 6 - bar_h, 3, bar_h, WHITE);
    }
  }
}