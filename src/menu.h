#ifndef MENU_H
#define MENU_H

#include <Arduino.h>
#include "config.h"
#include "radio.h"
#include "ui.h"
#include "storage.h"

enum MenuState {
  MENU_ROOT,
  MENU_RX,
  MENU_TX,
  MENU_JAM,
  MENU_SCAN,
  MENU_RECORD,
  MENU_REPLAY,
  MENU_RAW,
  MENU_TIMING,
  MENU_BRUTE,
  MENU_SETTINGS,
  MENU_SD,
  MENU_ABOUT,
  MENU_SETTING_EDIT,
  MENU_CONFIRM,
  MENU_HELP
};

enum SettingIndex {
  SETTING_FREQ,
  SETTING_MODULATION,
  SETTING_DEVIATION,
  SETTING_CHANNEL,
  SETTING_CHSP,
  SETTING_RXBW,
  SETTING_DRATE,
  SETTING_PA,
  SETTING_SYNC_MODE,
  SETTING_SYNC_WORD_H,
  SETTING_SYNC_WORD_L,
  SETTING_ADDR_CHK,
  SETTING_ADDR,
  SETTING_WHITE_DATA,
  SETTING_PKT_FORMAT,
  SETTING_LENGTH_CONFIG,
  SETTING_PACKET_LENGTH,
  SETTING_CRC,
  SETTING_CRC_AF,
  SETTING_DC_FILTER,
  SETTING_MANCHESTER,
  SETTING_FEC,
  SETTING_PRE,
  SETTING_PQT,
  SETTING_APPEND_STATUS,
  SETTING_COUNT
};

struct SettingDef {
  const char* name;
  const char* unit;
  float min_val;
  float max_val;
  float step;
  bool is_float;
  uint8_t decimals;
};

extern const SettingDef SETTINGS[SETTING_COUNT];

class Menu {
public:
  Menu();
  void begin();
  void loop();
  MenuState getState() const { return state; }
  
  // Button handlers
  void onUp();
  void onDown();
  void onSelect();
  void onLongSelect();
  
  // Help overlay / confirm dialog
  void drawHelpScreen();
  void requestJamConfirm();
  void requestBruteConfirm();
  
  // Active mode handlers (called from main loop when not in menu)
  void handleRxMode();
  void handleJamMode();
  void handleScanMode();
  void handleBruteMode();
  void handleRecordMode();
  void handleTxMode();

private:
  MenuState state;
  MenuState prev_state;
  
  // Navigation
  uint8_t root_selected;
  uint8_t settings_selected;
  uint8_t menu_scroll;
  
  // Editing
  bool editing_value;
  uint8_t edit_cursor_pos;
  char edit_buffer[32];
  SettingIndex editing_setting;
  
  // Mode-specific
  uint8_t rx_mode;  // 0=packet, 1=raw
  uint16_t rx_raw_sample_us;
  byte rx_packet_buffer[64];
  uint8_t rx_packet_len;
  uint32_t last_rx_display_ms;
  
  // Scan
  float scan_start, scan_stop, scan_step;
  float scan_best_freq;
  int8_t scan_best_rssi;
  bool scan_active;
  float scan_current_freq;
  uint8_t scan_band_index;
  int8_t spectrum_now[SPECTRUM_BINS];
  int8_t spectrum_peak[SPECTRUM_BINS];
  
  // Brute
  uint16_t brute_symbol_us;
  uint8_t brute_bits;
  bool brute_active;
  
  // Record
  bool recording;
  uint16_t record_raw_sample_us;
  
  // TX
  byte tx_buffer[64];
  uint8_t tx_buffer_len;
  uint8_t tx_edit_pos;
  bool tx_editing;

  // Replay
  byte replay_buffer[64];
  uint8_t replay_len;
  uint8_t replay_index;
  uint32_t replay_next_ms;
  bool replay_active;
  bool replay_loop;

  // Raw capture
  bool raw_capturing;
  uint32_t raw_capture_start_ms;
  uint16_t raw_display_count;

  // Waterfall / spectrum history (RSSI dBm per column)
  int8_t waterfall[WATERFALL_COLS][WATERFALL_HISTORY];
  uint8_t waterfall_col;
  uint32_t waterfall_last_ms;

  // SD card
  bool sd_available;
  bool sd_opening;

  // Remembered menu / per-mode state (persisted to NVS)
  uint8_t last_root;
  bool mode_dirty;
  uint32_t mode_last_save_ms;
  
  // Protocol decode
  byte decode_buffer[DECODER_BUFFER_SIZE];
  uint8_t decode_len;
  uint8_t decode_type;  // 0=none,1=PT2262,2=Manchester,3=NRZ
  char decode_text[64];
  
  // Confirm dialog
  bool confirm_pending;
  const char* confirm_msg;
  uint8_t confirm_action;
  bool confirmYes();
  
  // Serial binary frame log helper
  void logFrameToSerial(uint8_t type, const byte* data, uint8_t len);
  
  // Helpers
  void drawRootMenu();
  void drawSettingsMenu();
  void drawAboutScreen();
  void drawConfirmDialog(const char* msg);
  void drawValueEditor();
  void drawTxEditor();
  void drawSpectrumScreen();
  void drawTimingScreen();
  
  void enterSettingEdit(SettingIndex s);
  void exitSettingEdit(bool save);
  void applySettingChange(SettingIndex s);
  void formatSettingValue(SettingIndex s, char* buf, size_t len);
  void parseSettingValue(SettingIndex s, const char* buf);
  void startScan();
  void stopScan();
  void updateScan();
  void applyScanBand(uint8_t idx);
  void changeScanBand(int8_t dir);
  void resetSpectrum(bool clear_peaks);
  void saveModeState();
  void requestResetConfirm();
  void performFactoryReset();
  void startBrute();
  void stopBrute();
  void startRecord();
  void stopRecord();
  void startRx();
  void stopRx();
  void startJam();
  void stopJam();
  void startTx();
  void stopTx();

  // Raw capture
  void startRawCapture();
  void stopRawCapture();
  void handleRawCaptureMode();

  // Replay
  void startReplay();
  void stopReplay();
  void handleReplayMode();

  // SD card
  void handleSDMode();
  bool saveRecordingToSD();
  bool loadRecordingFromSD();

  // Waterfall
  void updateWaterfall(int8_t rssi);
  void drawWaterfall();

  // Protocol decode
  void decodePacket(const byte* data, uint8_t len);
  void drawDecode();

};

extern Menu menu;

#endif