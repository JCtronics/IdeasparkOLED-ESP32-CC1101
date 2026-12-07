#ifndef STORAGE_H
#define STORAGE_H

#include <Arduino.h>
#include <Preferences.h>
#include <SD.h>
#include "config.h"
#include "radio.h"

class Storage {
public:
  Storage();
  bool begin();
  bool sdBegin();
  bool isSDReady() const { return sd_ready; }

  // Last-used UI / mode state (root menu position, scan band, brute settings)
  struct ModeState {
    uint8_t last_root;
    uint8_t scan_band;
    uint16_t brute_symbol_us;
    uint8_t brute_bits;
  };
  
  // Recording buffer (NVS, wear-leveled via batching)
  bool saveRecording(const byte* data, uint16_t len);
  bool loadRecording(byte* out_data, uint16_t& out_len);
  bool clearRecording();
  void markRecordingDirty();          // defer NVS write until flush
  bool flushRecording();              // force write pending recording to NVS
  uint8_t getWriteCycleCount() const { return write_cycle_count; }
  
  // SD card logging
  bool saveRecordingToSD(const byte* data, uint16_t len);
  bool loadRecordingFromSD(byte* out_data, uint16_t& out_len);
  
  // Device settings
  bool saveSetting(const char* key, const void* value, size_t len);
  bool loadSetting(const char* key, void* out_value, size_t len);

  // Radio config persistence (versioned blob so struct changes fall back to defaults)
  bool saveRadioConfig(const RadioConfig& cfg);
  bool loadRadioConfig(RadioConfig& cfg);

  // Last-used menu / mode state persistence
  bool saveModeState(const ModeState& st);
  bool loadModeState(ModeState& st);
  
  // Factory defaults
  void resetToDefaults();

private:
  mutable Preferences prefs;
  bool initialized;
  bool sd_ready;
  
  // Wear-leveling batch state
  byte batch_buffer[RECORD_BUFFER_SIZE];
  uint16_t batch_len;
  bool batch_dirty;
  uint32_t last_batch_ms;
  uint8_t write_cycle_count;
  
  bool incWriteCycle();
};

extern Storage storage;

#endif