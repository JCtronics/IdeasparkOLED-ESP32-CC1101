#include "menu.h"
#include <stdlib.h>
#include <SD.h>

const char* ROOT_ITEMS[] = {
  "RX / Sniffer",
  "TX / Send",
  "Jam",
  "Scan",
  "Record",
  "Replay",
  "Raw Capture",
  "Brute Force",
  "Settings",
  "SD Card",
  "About",
  "Help"
};
const uint8_t ROOT_COUNT = 12;

const char* SETTINGS_ITEMS[] = {
  "Frequency (MHz)",
  "Modulation",
  "Deviation (kHz)",
  "Channel",
  "Ch Spacing (kHz)",
  "RX BW (kHz)",
  "Data Rate (kbps)",
  "TX Power (dBm)",
  "Sync Mode",
  "Sync Word H",
  "Sync Word L",
  "Addr Check",
  "Address",
  "Whitening",
  "Pkt Format",
  "Len Config",
  "Pkt Length",
  "CRC",
  "CRC Autoflush",
  "DC Filter",
  "Manchester",
  "FEC",
  "Preamble",
  "PQT",
  "Append Status",
  "Reset to defaults"
};
const uint8_t SETTINGS_MENU_COUNT = sizeof(SETTINGS_ITEMS) / sizeof(SETTINGS_ITEMS[0]);

// Scan presets. Each sweep samples SPECTRUM_BINS points across [start, stop].
struct ScanBand {
  const char* label;
  float start_mhz;
  float stop_mhz;
};

const ScanBand SCAN_BANDS[] = {
  {"315", 314.0, 316.0},
  {"433", 432.0, 435.0},
  {"868", 866.0, 870.0},
  {"915", 913.0, 917.0}
};
const uint8_t SCAN_BAND_COUNT = sizeof(SCAN_BANDS) / sizeof(SCAN_BANDS[0]);

const SettingDef SETTINGS[SETTING_COUNT] = {
  {"Frequency", "MHz", 300.0, 928.0, 0.01, true, 2},
  {"Modulation", "", 0, 4, 1, false, 0},
  {"Deviation", "kHz", 1.58, 380.85, 0.01, true, 2},
  {"Channel", "", 0, 255, 1, false, 0},
  {"Ch Spacing", "kHz", 25.39, 405.45, 0.01, true, 2},
  {"RX BW", "kHz", 58.03, 812.50, 0.01, true, 2},
  {"Data Rate", "kbps", 0.02, 1621.83, 0.01, true, 2},
  {"TX Power", "dBm", -30, 12, 1, false, 0},
  {"Sync Mode", "", 0, 7, 1, false, 0},
  {"Sync Word H", "", 0, 255, 1, false, 0},
  {"Sync Word L", "", 0, 255, 1, false, 0},
  {"Addr Check", "", 0, 3, 1, false, 0},
  {"Address", "", 0, 255, 1, false, 0},
  {"Whitening", "", 0, 1, 1, false, 0},
  {"Pkt Format", "", 0, 3, 1, false, 0},
  {"Len Config", "", 0, 3, 1, false, 0},
  {"Pkt Length", "", 0, 255, 1, false, 0},
  {"CRC", "", 0, 1, 1, false, 0},
  {"CRC Autoflush", "", 0, 1, 1, false, 0},
  {"DC Filter", "", 0, 1, 1, false, 0},
  {"Manchester", "", 0, 1, 1, false, 0},
  {"FEC", "", 0, 1, 1, false, 0},
  {"Preamble", "", 0, 7, 1, false, 0},
  {"PQT", "", 0, 7, 1, false, 0},
  {"Append Status", "", 0, 1, 1, false, 0}
};

Menu menu;

Menu::Menu() : state(MENU_ROOT), prev_state(MENU_ROOT),
  root_selected(0), settings_selected(0), menu_scroll(0),
  editing_value(false), edit_cursor_pos(0), editing_setting(SETTING_FREQ),
  rx_mode(0), rx_raw_sample_us(100),
  scan_start(314.0), scan_stop(316.0), scan_step((316.0 - 314.0) / (SPECTRUM_BINS - 1)),
  scan_best_freq(0), scan_best_rssi(-100), scan_active(false), scan_current_freq(0),
  scan_band_index(0),
  brute_symbol_us(500), brute_bits(12), brute_active(false),
  recording(false), record_raw_sample_us(100),
  tx_buffer_len(0), tx_edit_pos(0), tx_editing(false),
  replay_index(0), replay_next_ms(0), replay_active(false), replay_loop(false), replay_len(0),
  raw_capturing(false), raw_capture_start_ms(0), raw_display_count(0),
  waterfall_col(0), waterfall_last_ms(0),
  decode_type(0), decode_len(0),
  sd_available(false), sd_opening(false),
  last_root(0), mode_dirty(false), mode_last_save_ms(0),
  confirm_pending(false), confirm_msg(nullptr), confirm_action(0)
{
  memset(edit_buffer, 0, sizeof(edit_buffer));
  memset(tx_buffer, 0, sizeof(tx_buffer));
  memset(replay_buffer, 0, sizeof(replay_buffer));
  memset(decode_buffer, 0, sizeof(decode_buffer));
  memset(decode_text, 0, sizeof(decode_text));
  memset(waterfall, 0, sizeof(waterfall));
  for (uint8_t i = 0; i < SPECTRUM_BINS; i++) {
    spectrum_now[i] = -110;
    spectrum_peak[i] = -110;
  }
}

void Menu::begin() {
  // Restore last-used root menu position and scan band from NVS.
  Storage::ModeState ms;
  if (storage.loadModeState(ms)) {
    last_root = (ms.last_root < ROOT_COUNT) ? ms.last_root : 0;
    scan_band_index = (ms.scan_band < SCAN_BAND_COUNT) ? ms.scan_band : 0;
    if (ms.brute_symbol_us > 0) brute_symbol_us = ms.brute_symbol_us;
    brute_bits = (ms.brute_bits >= 1 && ms.brute_bits <= 16) ? ms.brute_bits : 12;
  }
  root_selected = last_root;
  applyScanBand(scan_band_index);

  // Initial state
  state = MENU_ROOT;
  drawRootMenu();
  ui.display();
}

void Menu::loop() {
  // Periodic status bar update
  static uint32_t last_status_update = 0;
  if (millis() - last_status_update > STATUS_BAR_REFRESH_MS) {
    last_status_update = millis();
    if (state == MENU_SETTINGS || state == MENU_ABOUT || state == MENU_SD || state == MENU_HELP || state == MENU_TIMING) {
      if (state == MENU_SETTINGS) {
        drawSettingsMenu();
      } else if (state == MENU_ABOUT) {
        drawAboutScreen();
      } else if (state == MENU_SD) {
        handleSDMode();
      } else if (state == MENU_HELP) {
        drawHelpScreen();
      } else if (state == MENU_TIMING) {
        drawTimingScreen();
      }
      ui.display();
    }
  }

  // Active mode handling
  switch (state) {
    case MENU_RX:
      handleRxMode();
      break;
    case MENU_JAM:
      handleJamMode();
      break;
    case MENU_SCAN:
      handleScanMode();
      break;
    case MENU_BRUTE:
      handleBruteMode();
      break;
    case MENU_RECORD:
      handleRecordMode();
      break;
    case MENU_REPLAY:
      handleReplayMode();
      break;
    case MENU_RAW:
      handleRawCaptureMode();
      break;
    case MENU_TX:
      handleTxMode();
      break;
    default:
      break;
  }

  // Periodic wear-leveled flush of recording to NVS
  static uint32_t last_flush = 0;
  if (millis() - last_flush > 1000) {
    last_flush = millis();
    storage.flushRecording();
  }

  // Persist the remembered menu / mode state at most once per second.
  if (mode_dirty && (millis() - mode_last_save_ms > 1000)) {
    saveModeState();
  }
}

void Menu::drawHelpScreen() {
  // Quick reference / gesture help
  if (state == MENU_ABOUT || state == MENU_HELP) {
    ui.drawHelpScreen("HELP", "BOOT:tap=DOWN dbl=UP tr=BACK", "BOOT:hold=SELECT  RST=reset", "BOOT+RST@boot=FLASH");
    return;
  }
  
  switch (state) {
    case MENU_ROOT:
      ui.drawHelpScreen("HELP", "BOOT:tap=DOWN dbl=UP tr=BACK", "BOOT:hold=SELECT  RST=reset", "BOOT+RST@boot=FLASH");
      break;
    case MENU_SETTINGS:
      ui.drawHelpScreen("HELP", "UP/DN:change value", "HOLD:edit/ok", "TRIPLE:back");
      break;
    case MENU_SD:
      ui.drawHelpScreen("HELP", "UP/DN:scroll menu", "HOLD:action TRIPLE:back", "HOLD RST+BOOT = flash");
      break;
    default:
      ui.drawHelpScreen("HELP", "BOOT:tap=DOWN dbl=UP tr=BACK", "BOOT:hold=SELECT  RST=reset", "BOOT+RST@boot=FLASH");
      break;
  }
}

void Menu::onUp() {
  if (editing_value) {
    // Increment value at cursor
    char c = edit_buffer[edit_cursor_pos];
    if (c >= '0' && c < '9') edit_buffer[edit_cursor_pos] = c + 1;
    else if (c == '9') edit_buffer[edit_cursor_pos] = '0';
    drawValueEditor();
    ui.display();
    return;
  }
  
  if (tx_editing) {
    char c = tx_buffer[tx_edit_pos];
    if (c < '9') tx_buffer[tx_edit_pos] = c + 1;
    else if (c == '9') tx_buffer[tx_edit_pos] = 'A';
    else if (c < 'F') tx_buffer[tx_edit_pos] = c + 1;
    else tx_buffer[tx_edit_pos] = '0';
    drawTxEditor();
    ui.display();
    return;
  }
  
  // Confirm dialog (destructive actions): hold = yes, triple tap = no
  if (confirm_pending) {
    bool yes = confirmYes();
    uint8_t act = confirm_action;
    confirm_pending = false;
    if (yes) {
      if (act == 1) startJam();
      else if (act == 2) startBrute();
      else if (act == 3) performFactoryReset();
    } else {
      state = MENU_ROOT;
      drawRootMenu();
      ui.display();
    }
    return;
  }
  
  switch (state) {
    case MENU_HELP:
      state = MENU_ROOT;
      drawRootMenu();
      ui.display();
      break;
    case MENU_ROOT:
      // UP moves the highlight up one spot; wraps from top item back to bottom.
      root_selected = (root_selected == 0) ? (ROOT_COUNT - 1) : (root_selected - 1);
      drawRootMenu();
      ui.display();
      break;
    case MENU_SETTINGS:
      if (settings_selected > 0) {
        settings_selected--;
        if (settings_selected < menu_scroll) menu_scroll = settings_selected;
        else if (settings_selected >= menu_scroll + 5) menu_scroll = settings_selected - 4;
        drawSettingsMenu();
        ui.display();
      }
      break;
    case MENU_SETTING_EDIT:
      // Increment the value
      applySettingChange(editing_setting);
      formatSettingValue(editing_setting, edit_buffer, sizeof(edit_buffer));
      drawValueEditor();
      ui.display();
      break;
    case MENU_SCAN:
      // UP = next higher band
      changeScanBand(+1);
      break;
  }
}

void Menu::onDown() {
  if (editing_value) {
    char c = edit_buffer[edit_cursor_pos];
    if (c > '0' && c <= '9') edit_buffer[edit_cursor_pos] = c - 1;
    else if (c == '0') edit_buffer[edit_cursor_pos] = '9';
    drawValueEditor();
    ui.display();
    return;
  }
  
  if (tx_editing) {
    char c = tx_buffer[tx_edit_pos];
    if (c > '0' && c <= '9') tx_buffer[tx_edit_pos] = c - 1;
    else if (c == 'A') tx_buffer[tx_edit_pos] = '9';
    else if (c > 'A' && c <= 'F') tx_buffer[tx_edit_pos] = c - 1;
    else tx_buffer[tx_edit_pos] = 'F';
    drawTxEditor();
    ui.display();
    return;
  }
  
  switch (state) {
    case MENU_ROOT:
      // DOWN moves the highlight down one spot; wraps from bottom item back to top.
      root_selected = (root_selected >= ROOT_COUNT - 1) ? 0 : (root_selected + 1);
      drawRootMenu();
      ui.display();
      break;
    case MENU_SETTINGS:
      if (settings_selected < SETTINGS_MENU_COUNT - 1) {
        settings_selected++;
        if (settings_selected >= menu_scroll + 5) menu_scroll = settings_selected - 4;
        drawSettingsMenu();
        ui.display();
      }
      break;
    case MENU_SETTING_EDIT:
      applySettingChange(editing_setting);
      formatSettingValue(editing_setting, edit_buffer, sizeof(edit_buffer));
      drawValueEditor();
      ui.display();
      break;
    case MENU_SCAN:
      // DOWN = next lower band
      changeScanBand(-1);
      break;
  }
}

void Menu::onSelect() {
  if (editing_value) {
    // Move cursor or confirm
    if (edit_cursor_pos < strlen(edit_buffer) - 1) {
      edit_cursor_pos++;
    } else {
      exitSettingEdit(true);
    }
    drawValueEditor();
    ui.display();
    return;
  }
  
  if (tx_editing) {
    if (tx_edit_pos < 31) {
      tx_edit_pos++;
      tx_buffer[tx_edit_pos] = '0';
    } else {
      tx_editing = false;
      // Send the packet
      uint8_t len = tx_edit_pos / 2;
      byte packet[64];
      for (uint8_t i = 0; i < len; i++) {
        char hex[3] = {tx_buffer[i*2], tx_buffer[i*2+1], 0};
        packet[i] = strtol(hex, NULL, 16);
      }
      radio.sendPacket(packet, len);
      logFrameToSerial(1, packet, len);                          // binary TX frame log
      state = MENU_ROOT;
      drawRootMenu();
      ui.display();
    }
    drawTxEditor();
    ui.display();
    return;
  }
  
  switch (state) {
    case MENU_ROOT:
      switch (root_selected) {
        case 0: startRx(); break;
        case 1: startTx(); break;
        case 2: if (confirm_pending) { requestJamConfirm(); } else { startJam(); } break;
        case 3: startScan(); break;
        case 4: startRecord(); break;
        case 5: startReplay(); break;
        case 6: startRawCapture(); break;
        case 7: if (confirm_pending) { requestBruteConfirm(); } else { startBrute(); } break;
        case 8: state = MENU_SETTINGS; settings_selected = 0; menu_scroll = 0; drawSettingsMenu(); ui.display(); break;
        case 9: state = MENU_SD; sd_available = SD.begin(SD_CS_PIN); handleSDMode(); ui.display(); break;
        case 10: state = MENU_ABOUT; drawAboutScreen(); ui.display(); break;
        case 11: state = MENU_HELP; drawHelpScreen(); ui.display(); break;
      }
      break;
    case MENU_SETTINGS:
      if (settings_selected == SETTINGS_MENU_COUNT - 1) {
        // "Reset to defaults" - show confirmation
        requestResetConfirm();
      } else {
        enterSettingEdit((SettingIndex)settings_selected);
      }
      break;
    case MENU_ABOUT:
      state = MENU_ROOT;
      drawRootMenu();
      ui.display();
      break;
    case MENU_SETTING_EDIT:
      exitSettingEdit(true);
      break;
    case MENU_RX:
      stopRx();
      break;
    case MENU_JAM:
      stopJam();
      break;
    case MENU_SCAN:
      stopScan();
      break;
    case MENU_BRUTE:
      stopBrute();
      break;
    case MENU_RECORD:
      stopRecord();
      break;
    case MENU_REPLAY:
      stopReplay();
      break;
    case MENU_RAW:
      stopRawCapture();
      break;
    case MENU_TX:
      stopTx();
      break;
    case MENU_SD:
      state = MENU_ROOT;
      drawRootMenu();
      ui.display();
      break;
  }
}

void Menu::onLongSelect() {
  if (editing_value) {
    exitSettingEdit(false);
    return;
  }
  if (tx_editing) {
    tx_editing = false;
    state = MENU_ROOT;
    drawRootMenu();
    ui.display();
    return;
  }
  
  // Long press = back / abort, and cancels any pending confirm dialog
  if (confirm_pending) {
    confirm_pending = false;
    state = MENU_ROOT;
    drawRootMenu();
    ui.display();
    return;
  }
  
  switch (state) {
    case MENU_ROOT:
    case MENU_SETTINGS:
    case MENU_ABOUT:
    case MENU_SETTING_EDIT:
    case MENU_HELP:
    case MENU_TIMING:
      state = MENU_ROOT;
      drawRootMenu();
      ui.display();
      break;
    case MENU_RX:
    case MENU_JAM:
    case MENU_SCAN:
    case MENU_BRUTE:
    case MENU_RECORD:
    case MENU_REPLAY:
    case MENU_RAW:
    case MENU_TX:
      // Long press stops active mode / backs out
      onSelect();
      break;
  }
}

void Menu::handleRxMode() {
  static uint32_t last_draw = 0;
  uint32_t now = millis();
  if (now - last_draw > 200) {
    last_draw = now;
    ui.clear();
    
    if (rx_mode == 0) {
      // Packet mode - non-blocking check
      ui.drawHeader("RX PACKET", radio.getStatus(), radio.getConfig());
      
      if (radio.checkPacket(rx_packet_buffer, rx_packet_len)) {
        radio.recordFrame(rx_packet_buffer, rx_packet_len);
        logFrameToSerial(0, rx_packet_buffer, rx_packet_len);   // binary RX frame log
        decodePacket(rx_packet_buffer, rx_packet_len);
        char hex[128];
        for (uint8_t i = 0; i < rx_packet_len && i < 20; i++) {
          sprintf(&hex[i*2], "%02X", rx_packet_buffer[i]);
        }
        hex[rx_packet_len*2] = 0;
        ui.drawMessage("Frame received:", hex, decode_text);
        drawDecode();
        updateWaterfall(radio.getStatus().rssi);
      } else {
        ui.drawMessage("Listening...", decode_text);
        drawDecode();
      }
      
      ui.drawStatusBar(radio.getStatus(), radio.getConfig());
    } else {
      // Raw mode
      ui.drawHeader("RX RAW", radio.getStatus(), radio.getConfig());
      ui.drawMessage("Raw sampling...", decode_text);
      ui.drawStatusBar(radio.getStatus(), radio.getConfig());
    }
    
    ui.display();
  }
}

void Menu::handleJamMode() {
  static uint32_t last_update = 0;
  if (millis() - last_update > 500) {
    last_update = millis();
    ui.clear();
    ui.drawHeader("JAMMING", radio.getStatus(), radio.getConfig());
    ui.drawMessage("Continuous TX", "on current freq", "HOLD:stop");
    ui.drawStatusBar(radio.getStatus(), radio.getConfig());
    ui.display();
  }
}

void Menu::handleScanMode() {
  if (scan_active) {
    bool done = radio.scanStep(scan_best_freq, scan_best_rssi);
    // Capture the per-step RSSI into our spectrum bins
    float f = radio.getLastScanFreq();
    int8_t r = radio.getLastScanRssi();
    if (f >= scan_start && f <= scan_stop && radio.getScanSamples() > 0) {
      uint8_t bin = (uint8_t)(((f - scan_start) / (scan_stop - scan_start)) * (SPECTRUM_BINS - 1));
      if (bin < SPECTRUM_BINS) {
        spectrum_now[bin] = r;
        if (r > spectrum_peak[bin]) spectrum_peak[bin] = r;
      }
    }
    scan_active = !done;
    updateWaterfall(scan_best_rssi);
    if (done) {
      state = MENU_ROOT;
      drawRootMenu();
      ui.display();
    }
  }
  
  static uint32_t last_draw = 0;
  if (millis() - last_draw > 200) {
    last_draw = millis();
    ui.clear();
    ui.drawHeader("FREQ SCAN", radio.getStatus(), radio.getConfig());
    // Draw live spectrum with peak hold
    ui.drawSpectrum(spectrum_now, spectrum_peak, SPECTRUM_BINS,
                    scan_start, scan_stop, scan_best_freq, scan_best_rssi);
    drawWaterfall();
    ui.drawStatusBar(radio.getStatus(), radio.getConfig());
    ui.display();
  }
}

void Menu::handleBruteMode() {
  bool done = radio.bruteStep();
  if (done) {
    state = MENU_ROOT;
    drawRootMenu();
    ui.display();
    return;
  }
  
  static uint32_t last_draw = 0;
  if (millis() - last_draw > 500) {
    last_draw = millis();
    ui.clear();
    ui.drawHeader("BRUTE FORCE", radio.getStatus(), radio.getConfig());
    ui.drawMessage("Running...", "HOLD:stop");
    ui.display();
  }
}

void Menu::handleRecordMode() {
  static uint32_t last_draw = 0;
  uint32_t now = millis();
  
  if (recording) {
    // Non-blocking capture
    if (radio.checkPacket(rx_packet_buffer, rx_packet_len)) {
      radio.recordFrame(rx_packet_buffer, rx_packet_len);
      decodePacket(rx_packet_buffer, rx_packet_len);
      updateWaterfall(radio.getStatus().rssi);
      // Wear-leveled batch write to NVS
      const byte* rec_data = radio.getRecordedData();
      storage.saveRecording(rec_data, radio.getRecordedSize());
    }
  }
  
  if (now - last_draw > 500) {
    last_draw = now;
    ui.clear();
    ui.drawHeader(recording ? "RECORDING" : "RECORDED", radio.getStatus(), radio.getConfig());
    ui.drawRecordingStatus(radio.getRecordedSize(), radio.getFrameCount(), recording);
    if (decode_len > 0) {
      ui.drawMessage("Last:", decode_text, "HOLD:stop");
      drawDecode();
    } else {
      ui.drawMessage(recording ? "Capturing..." : "Ready", "HOLD:stop");
      drawDecode();
    }
    ui.display();
  }
}

void Menu::handleTxMode() {
  // TX mode is mostly handled in onSelect for editing
  // Just show status
  static uint32_t last_draw = 0;
  if (millis() - last_draw > 500) {
    last_draw = millis();
    ui.clear();
    ui.drawHeader("TX SEND", radio.getStatus(), radio.getConfig());
    if (tx_editing) {
      drawTxEditor();
    } else {
      ui.drawMessage("HOLD:edit hex", "TRIPLE:back");
    }
    ui.drawStatusBar(radio.getStatus(), radio.getConfig());
    ui.display();
  }
}

void Menu::drawRootMenu() {
  ui.clear();
  // Carousel layout: the selected option is pinned in the yellow top band and
  // the next three options are listed in blue underneath (see Menu.png).
  ui.drawTopMenu(root_selected, ROOT_ITEMS, ROOT_COUNT);
}

void Menu::drawSettingsMenu() {
  ui.clear();
  ui.drawHeader("SETTINGS", radio.getStatus(), radio.getConfig());
  ui.drawMenu(settings_selected, SETTINGS_ITEMS, SETTINGS_MENU_COUNT, menu_scroll);
}

void Menu::drawAboutScreen() {
  ui.drawAboutScreen(millis(), ESP.getFreeHeap());
}

void Menu::drawValueEditor() {
  ui.clear();
  ui.drawHeader("EDIT SETTING", radio.getStatus(), radio.getConfig());
  ui.drawValueEditor(SETTINGS[editing_setting].name, edit_buffer, editing_value, edit_cursor_pos);
}

void Menu::drawTxEditor() {
  ui.clear();
  ui.drawHeader("TX HEX PAYLOAD", radio.getStatus(), radio.getConfig());
  
  Adafruit_SSD1306& d = ui.getDisplay();
  d.setCursor(2, 16);
  d.print("Payload (hex):");
  
  d.setCursor(2, 28);
  for (uint8_t i = 0; i <= tx_edit_pos; i++) {
    if (i == tx_edit_pos && tx_editing) {
      d.setTextColor(BLACK, WHITE);
      d.print(tx_buffer[i]);
      d.setTextColor(WHITE);
    } else {
      d.print(tx_buffer[i]);
    }
  }
  
  ui.drawMessage("", "UP/DN:0-9,A-F HOLD:next", "TRIPLE:cancel  HOLD:send");
}

void Menu::drawTimingScreen() {
  ui.clear();
  ui.drawHeader("TIMING ANALYZER", radio.getStatus(), radio.getConfig());
  const Radio::TimingStats& ts = radio.getTimingStats();
  ui.drawTimingAnalyzer(ts, radio.getDecodeText());
  ui.display();
}

void Menu::drawSpectrumScreen() {
  // Placeholder for future dedicated spectrum screen
  ui.clear();
  ui.drawHeader("SPECTRUM", radio.getStatus(), radio.getConfig());
  ui.drawMessage("Use Scan mode", "for live spectrum", "TRIPLE:back");
  ui.display();
}

void Menu::enterSettingEdit(SettingIndex s) {
  editing_setting = s;
  editing_value = true;
  edit_cursor_pos = 0;
  formatSettingValue(s, edit_buffer, sizeof(edit_buffer));
  state = MENU_SETTING_EDIT;
  drawValueEditor();
  ui.display();
}

void Menu::exitSettingEdit(bool save) {
  if (save) {
    parseSettingValue(editing_setting, edit_buffer);
    radio.applyConfig(radio.getConfig());
    storage.saveRadioConfig(radio.getConfig());   // persist across reboots
  }
  editing_value = false;
  state = MENU_SETTINGS;
  drawSettingsMenu();
  ui.display();
}

void Menu::applySettingChange(SettingIndex s) {
  RadioConfig cfg = radio.getConfig();
  const SettingDef& def = SETTINGS[s];
  float val = atof(edit_buffer);

  // Clamp before assigning so the radio and the persisted config never receive
  // an out-of-range value.
  if (val < def.min_val) val = def.min_val;
  if (val > def.max_val) val = def.max_val;

  switch (s) {
    case SETTING_FREQ: cfg.freq_mhz = val; break;
    case SETTING_MODULATION: cfg.modulation = (uint8_t)val; break;
    case SETTING_DEVIATION: cfg.deviation = val; break;
    case SETTING_CHANNEL: cfg.channel = (uint8_t)val; break;
    case SETTING_CHSP: cfg.chsp = val; break;
    case SETTING_RXBW: cfg.rxbw = val; break;
    case SETTING_DRATE: cfg.drate = val; break;
    case SETTING_PA: cfg.pa = (int8_t)val; break;
    case SETTING_SYNC_MODE: cfg.sync_mode = (uint8_t)val; break;
    case SETTING_SYNC_WORD_H: cfg.sync_word_h = (uint8_t)val; break;
    case SETTING_SYNC_WORD_L: cfg.sync_word_l = (uint8_t)val; break;
    case SETTING_ADDR_CHK: cfg.addr_chk = (uint8_t)val; break;
    case SETTING_ADDR: cfg.addr = (uint8_t)val; break;
    case SETTING_WHITE_DATA: cfg.white_data = (uint8_t)val; break;
    case SETTING_PKT_FORMAT: cfg.pkt_format = (uint8_t)val; break;
    case SETTING_LENGTH_CONFIG: cfg.length_config = (uint8_t)val; break;
    case SETTING_PACKET_LENGTH: cfg.packet_length = (uint8_t)val; break;
    case SETTING_CRC: cfg.crc = (uint8_t)val; break;
    case SETTING_CRC_AF: cfg.crc_af = (uint8_t)val; break;
    case SETTING_DC_FILTER: cfg.dc_filter = (uint8_t)val; break;
    case SETTING_MANCHESTER: cfg.manchester = (uint8_t)val; break;
    case SETTING_FEC: cfg.fec = (uint8_t)val; break;
    case SETTING_PRE: cfg.pre = (uint8_t)val; break;
    case SETTING_PQT: cfg.pqt = (uint8_t)val; break;
    case SETTING_APPEND_STATUS: cfg.append_status = (uint8_t)val; break;
  }

  radio.applyConfig(cfg);
  formatSettingValue(s, edit_buffer, sizeof(edit_buffer));
}

void Menu::formatSettingValue(SettingIndex s, char* buf, size_t len) {
  RadioConfig cfg = radio.getConfig();
  
  switch (s) {
    case SETTING_FREQ:
      dtostrf(cfg.freq_mhz, 6, 2, buf);
      break;
    case SETTING_MODULATION: {
      const char* names[] = {"2FSK", "GFSK", "ASK/OOK", "4FSK", "MSK"};
      strlcpy(buf, names[cfg.modulation], len);
      break;
    }
    case SETTING_DEVIATION:
      dtostrf(cfg.deviation, 5, 2, buf);
      break;
    case SETTING_CHANNEL:
    case SETTING_SYNC_WORD_H:
    case SETTING_SYNC_WORD_L:
    case SETTING_ADDR:
    case SETTING_PACKET_LENGTH:
      snprintf(buf, len, "%d", (s == SETTING_CHANNEL) ? cfg.channel :
        (s == SETTING_SYNC_WORD_H) ? cfg.sync_word_h :
        (s == SETTING_SYNC_WORD_L) ? cfg.sync_word_l :
        (s == SETTING_ADDR) ? cfg.addr : cfg.packet_length);
      break;
    case SETTING_CHSP:
      dtostrf(cfg.chsp, 5, 2, buf);
      break;
    case SETTING_RXBW:
      dtostrf(cfg.rxbw, 5, 2, buf);
      break;
    case SETTING_DRATE:
      dtostrf(cfg.drate, 5, 2, buf);
      break;
    case SETTING_PA:
      snprintf(buf, len, "%d", cfg.pa);
      break;
    default:
      snprintf(buf, len, "%d", (s == SETTING_SYNC_MODE) ? cfg.sync_mode :
        (s == SETTING_ADDR_CHK) ? cfg.addr_chk :
        (s == SETTING_WHITE_DATA) ? cfg.white_data :
        (s == SETTING_PKT_FORMAT) ? cfg.pkt_format :
        (s == SETTING_LENGTH_CONFIG) ? cfg.length_config :
        (s == SETTING_CRC) ? cfg.crc :
        (s == SETTING_CRC_AF) ? cfg.crc_af :
        (s == SETTING_DC_FILTER) ? cfg.dc_filter :
        (s == SETTING_MANCHESTER) ? cfg.manchester :
        (s == SETTING_FEC) ? cfg.fec :
        (s == SETTING_PRE) ? cfg.pre :
        (s == SETTING_PQT) ? cfg.pqt : cfg.append_status);
      break;
  }
}

void Menu::parseSettingValue(SettingIndex s, const char* buf) {
  // Handled in applySettingChange
}

void Menu::logFrameToSerial(uint8_t type, const byte* data, uint8_t len) {
  // Binary frame log over USB serial:
  //   byte 0 : frame type (0 = RX, 1 = TX)
  //   byte 1 : payload length (1..64)
  //   bytes 2.. : payload
  uint8_t hdr[2];
  hdr[0] = type;
  hdr[1] = len;
  Serial.write(hdr, 2);
  Serial.write(data, len);
}

void Menu::drawConfirmDialog(const char* msg) {
  ui.clear();
  ui.drawHeader("CONFIRM", radio.getStatus(), radio.getConfig());
  ui.drawMessage(msg, "HOLD:yes", "TRIPLE:no");
  ui.display();
}

void Menu::requestJamConfirm() {
  confirm_pending = true;
  confirm_msg = "JAM START?";
  confirm_action = 1;
  drawConfirmDialog(confirm_msg);
}

void Menu::requestBruteConfirm() {
  confirm_pending = true;
  confirm_msg = "BRUTE FORCE START?";
  confirm_action = 2;
  drawConfirmDialog(confirm_msg);
}

bool Menu::confirmYes() {
  if (!confirm_pending) return false;
  confirm_pending = false;
  return true;
}

void Menu::startRx() {
  radio.startRx();
  rx_mode = 0;
  last_rx_display_ms = 0;
  state = MENU_RX;
  ui.clear();
  ui.drawHeader("RX PACKET", radio.getStatus(), radio.getConfig());
  ui.drawMessage("Listening...", "HOLD:stop");
  ui.display();
}

void Menu::stopRx() {
  radio.stop();
  state = MENU_ROOT;
  drawRootMenu();
  ui.display();
}

void Menu::startJam() {
  radio.startJam();
  state = MENU_JAM;
}

void Menu::stopJam() {
  radio.stop();
  state = MENU_ROOT;
  drawRootMenu();
  ui.display();
}

void Menu::startScan() {
  scan_best_rssi = -100;
  scan_best_freq = scan_start;
  scan_active = true;
  state = MENU_SCAN;
  radio.startScan(scan_start, scan_stop, scan_step);
  ui.clear();
  ui.drawHeader("FREQ SCAN", radio.getStatus(), radio.getConfig());
  ui.drawScanResult(scan_best_freq, scan_best_rssi, true);
  ui.display();
}

void Menu::stopScan() {
  scan_active = false;
  radio.stopScan();
  state = MENU_ROOT;
  drawRootMenu();
  ui.display();
}

void Menu::applyScanBand(uint8_t idx) {
  if (idx >= SCAN_BAND_COUNT) idx = 0;
  scan_band_index = idx;
  const ScanBand& b = SCAN_BANDS[idx];
  scan_start = b.start_mhz;
  scan_stop = b.stop_mhz;
  scan_step = (scan_stop - scan_start) / (SPECTRUM_BINS - 1);
  resetSpectrum(false);
}

void Menu::changeScanBand(int8_t dir) {
  int16_t next = (int16_t)scan_band_index + dir;
  if (next < 0) next = SCAN_BAND_COUNT - 1;
  if (next >= SCAN_BAND_COUNT) next = 0;
  applyScanBand((uint8_t)next);
  mode_dirty = true;
}

void Menu::resetSpectrum(bool clear_peaks) {
  scan_best_rssi = -100;
  scan_best_freq = scan_start;
  for (uint8_t i = 0; i < SPECTRUM_BINS; i++) {
    spectrum_now[i] = -110;
    if (clear_peaks) spectrum_peak[i] = -110;
  }
}

void Menu::saveModeState() {
  Storage::ModeState ms;
  ms.last_root = root_selected;
  ms.scan_band = scan_band_index;
  ms.brute_symbol_us = brute_symbol_us;
  ms.brute_bits = brute_bits;
  storage.saveModeState(ms);
  mode_dirty = false;
  mode_last_save_ms = millis();
}

void Menu::requestResetConfirm() {
  confirm_pending = true;
  confirm_msg = "RESET TO DEFAULTS?";
  confirm_action = 3;
  drawConfirmDialog(confirm_msg);
}

void Menu::performFactoryReset() {
  storage.resetToDefaults();
  radio.initDefaults();
  // Clear spectrum peaks
  resetSpectrum(true);
  // Restore scan band to first preset
  applyScanBand(0);
  // Reset root menu selection to first item
  root_selected = 0;
  last_root = 0;
  mode_dirty = true;
  state = MENU_ROOT;
  drawRootMenu();
  ui.display();
}

void Menu::updateScan() {
  if (scan_current_freq > scan_stop) {
    scan_active = false;
    return;
  }
  
  radio.setFrequency(scan_current_freq);
  delay(5);
  int8_t rssi = radio.getStatus().rssi;
  
  if (rssi > scan_best_rssi) {
    scan_best_rssi = rssi;
    scan_best_freq = scan_current_freq;
  }
  
  scan_current_freq += scan_step;
}

void Menu::startBrute() {
  state = MENU_BRUTE;
  radio.startBrute(brute_symbol_us, brute_bits);
}

void Menu::stopBrute() {
  radio.stopBrute();
  state = MENU_ROOT;
  drawRootMenu();
  ui.display();
}

void Menu::startRecord() {
  recording = true;
  radio.clearRecording();
  state = MENU_RECORD;
}

void Menu::stopRecord() {
  recording = false;
  state = MENU_ROOT;
  drawRootMenu();
  ui.display();
}

void Menu::startTx() {
  tx_editing = true;
  tx_edit_pos = 0;
  tx_buffer_len = 0;
  memset(tx_buffer, '0', 32);
  tx_buffer[32] = 0;
  state = MENU_TX;
  drawTxEditor();
  ui.display();
}

void Menu::stopTx() {
  tx_editing = false;
  state = MENU_ROOT;
  drawRootMenu();
  ui.display();
}

// ---------- Raw Capture ----------
void Menu::startRawCapture() {
  raw_capturing = true;
  raw_capture_start_ms = millis();
  raw_display_count = 0;
  state = MENU_RAW;
  radio.startRawCapture();
  ui.clear();
  ui.drawHeader("RAW CAPTURE", radio.getStatus(), radio.getConfig());
  ui.drawMessage("Capturing...", "HOLD:stop");
  ui.display();
}

void Menu::stopRawCapture() {
  raw_capturing = false;
  radio.stopRawCapture();
  radio.decodeRawTimings();
  radio.analyzeRawTimings();
  state = MENU_TIMING;
  drawTimingScreen();
  ui.display();
}

void Menu::handleRawCaptureMode() {
  if (!raw_capturing) return;
  bool done = radio.captureRawStep();
  uint16_t count = radio.getRawCount();
  if (count != raw_display_count) {
    raw_display_count = count;
    ui.clear();
    ui.drawHeader("RAW CAPTURE", radio.getStatus(), radio.getConfig());
    char cnt[16];
    snprintf(cnt, sizeof(cnt), "Samples: %u", count);
    ui.drawMessage(cnt, "HOLD:stop", "Decode on stop");
    ui.display();
  }
  if (done) {
    stopRawCapture();
  }
}

// ---------- Replay ----------
void Menu::startReplay() {
  if (radio.getFrameCount() == 0) return;
  replay_index = 0;
  replay_next_ms = millis() + 200;
  replay_active = true;
  replay_loop = false;
  state = MENU_REPLAY;
  radio.startRx(); // ensure back to RX after
  ui.clear();
  ui.drawHeader("REPLAY", radio.getStatus(), radio.getConfig());
  ui.drawMessage("Sending frames...", "HOLD:stop");
  ui.display();
}

void Menu::stopReplay() {
  replay_active = false;
  state = MENU_ROOT;
  drawRootMenu();
  ui.display();
}

void Menu::handleReplayMode() {
  if (!replay_active) return;
  uint32_t now = millis();
  if (now < replay_next_ms) return;
  
  uint8_t count = radio.getFrameCount();
  if (replay_index >= count) {
    replay_index = 0;
    if (!replay_loop) {
      stopReplay();
      return;
    }
  }
  
  byte buf[64];
  uint8_t len = 0;
  if (radio.getFrame(replay_index, buf, len)) {
    radio.sendPacket(buf, len);
    logFrameToSerial(1, buf, len);                               // binary TX frame log (replay)
    char hex[32];
    for (uint8_t i = 0; i < len && i < 8; i++) sprintf(&hex[i*2], "%02X", buf[i]);
    hex[len*2] = 0;
    ui.clear();
    ui.drawHeader("REPLAY", radio.getStatus(), radio.getConfig());
    ui.drawMessage("Frame:", hex, "HOLD:stop");
    ui.display();
  }
  
  replay_index++;
  replay_next_ms = now + 300;
}

// ---------- SD card ----------
void Menu::handleSDMode() {
  ui.clear();
  ui.drawHeader("SD CARD", radio.getStatus(), radio.getConfig());
  if (!sd_available) {
    ui.drawMessage("SD not found", "Check CS wiring", "HOLD:back");
  } else {
    ui.drawMessage("SD ready", "HOLD:save rec", "UP:load rec TRIPLE:back");
  }
  ui.drawStatusBar(radio.getStatus(), radio.getConfig());
  ui.display();
}

bool Menu::saveRecordingToSD() {
  if (!sd_available) return false;
  File f = SD.open("/recording.bin", FILE_WRITE);
  if (!f) return false;
  uint16_t len = radio.getRecordedSize();
  const byte* data = radio.getRecordedData();
  f.write(data, len);
  f.close();
  return true;
}

bool Menu::loadRecordingFromSD() {
  if (!sd_available) return false;
  File f = SD.open("/recording.bin", FILE_READ);
  if (!f) return false;
  uint16_t len = f.size();
  if (len == 0 || len > RECORD_BUFFER_SIZE) { f.close(); return false; }
  // Use a temp buffer
  static byte tmp[RECORD_BUFFER_SIZE];
  f.read(tmp, len);
  f.close();
  // Rebuild frames in radio buffer
  radio.clearRecording();
  uint16_t pos = 0;
  while (pos + 1 <= len && radio.getFrameCount() < 32) {
    uint8_t flen = tmp[pos++];
    if (pos + flen > len) break;
    radio.recordFrame(&tmp[pos], flen);
    pos += flen;
  }
  return true;
}

// ---------- Waterfall ----------
void Menu::updateWaterfall(int8_t rssi) {
  uint32_t now = millis();
  if (now - waterfall_last_ms < 100) return; // throttle columns
  waterfall_last_ms = now;
  
  // Shift history left (older columns move left)
  for (int c = 0; c < WATERFALL_COLS - 1; c++) {
    for (int h = 0; h < WATERFALL_HISTORY; h++) {
      waterfall[c][h] = waterfall[c + 1][h];
    }
  }
  // New column at right edge: fill with rssi repeated
  for (int h = 0; h < WATERFALL_HISTORY; h++) {
    waterfall[WATERFALL_COLS - 1][h] = rssi;
  }
}

void Menu::drawWaterfall() {
  // Draw compressed waterfall bars just above the status bar
  Adafruit_SSD1306& d = ui.getDisplay();
  uint8_t col_w = OLED_WIDTH / WATERFALL_COLS;
  uint8_t base_y = OLED_HEIGHT - 12;
  for (int c = 0; c < WATERFALL_COLS; c++) {
    int8_t rssi = waterfall[c][WATERFALL_HISTORY / 2];
    int8_t h = 0;
    if (rssi > -40) h = 8;
    else if (rssi > -60) h = 6;
    else if (rssi > -80) h = 4;
    else if (rssi > -95) h = 2;
    if (h > 0) {
      d.fillRect(c * col_w, base_y - h, col_w - 1, h, WHITE);
    }
  }
}

// ---------- Protocol decode ----------
void Menu::decodePacket(const byte* data, uint8_t len) {
  decode_len = 0;
  decode_type = 0;
  memset(decode_text, 0, sizeof(decode_text));
  if (len == 0) return;
  
  // Simple heuristics
  // PT2262/EV1527: long sync pulse followed by address+data bits, often starts with 0xAA/0x55 pattern
  bool looks_pt = false;
  if (len >= 4 && (data[0] == 0xAA || data[0] == 0x55 || data[0] == 0x00)) looks_pt = true;
  
  if (looks_pt) {
    decode_type = 1;
    snprintf(decode_text, sizeof(decode_text), "PT2262 addr=0x%02X", data[0] & 0xFF);
    decode_len = len;
  } else {
    decode_type = 3; // NRZ
    snprintf(decode_text, sizeof(decode_text), "NRZ %d bytes", len);
    decode_len = len;
  }
}

void Menu::drawDecode() {
  if (decode_len == 0) return;
  const char* type_names[] = {"NONE", "PT2262", "MANCHESTER", "NRZ"};
  ui.getDisplay().setCursor(2, 42);
  ui.getDisplay().print(type_names[decode_type]);
  ui.getDisplay().print(":");
  ui.getDisplay().print(decode_text);
}

// ---------- Drawing helpers ----------