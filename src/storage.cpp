#include "storage.h"

Storage storage;

Storage::Storage() : initialized(false), sd_ready(false),
  batch_len(0), batch_dirty(false), last_batch_ms(0), write_cycle_count(0) {
  memset(batch_buffer, 0, sizeof(batch_buffer));
}

bool Storage::begin() {
  if (initialized) return true;
  initialized = prefs.begin(NVS_NAMESPACE, false);
  if (initialized) {
    // Load write cycle counter for wear-leveling awareness
    size_t len = prefs.getBytesLength(NVS_WRITE_COUNTER_KEY);
    if (len == sizeof(write_cycle_count)) {
      prefs.getBytes(NVS_WRITE_COUNTER_KEY, &write_cycle_count, sizeof(write_cycle_count));
    }
  }
  return initialized;
}

bool Storage::sdBegin() {
  if (sd_ready) return true;
  if (!begin()) return false;
  sd_ready = SD.begin(SD_CS_PIN, SPI, 4000000);
  return sd_ready;
}

bool Storage::incWriteCycle() {
  write_cycle_count++;
  if (write_cycle_count % 10 == 0) {
    prefs.putBytes(NVS_WRITE_COUNTER_KEY, &write_cycle_count, sizeof(write_cycle_count));
  }
  return true;
}

// ---------- Recording NVS (wear-leveled batching) ----------
bool Storage::saveRecording(const byte* data, uint16_t len) {
  // Buffer locally; flush to NVS on demand or when threshold reached
  if (len > RECORD_BUFFER_SIZE) len = RECORD_BUFFER_SIZE;
  memcpy(batch_buffer, data, len);
  batch_len = len;
  batch_dirty = true;
  last_batch_ms = millis();
  incWriteCycle();
  return true;
}

void Storage::markRecordingDirty() {
  batch_dirty = true;
  last_batch_ms = millis();
}

bool Storage::flushRecording() {
  if (!batch_dirty) return true;
  if (!begin()) return false;
  if (!prefs.putBytes(NVS_KEY_RECORDING, batch_buffer, batch_len)) return false;
  if (!prefs.putUShort(NVS_KEY_RECORDING_LEN, batch_len)) return false;
  batch_dirty = false;
  incWriteCycle();
  return true;
}

bool Storage::loadRecording(byte* out_data, uint16_t& out_len) {
  if (!begin()) return false;
  // Prefer fresh batch if dirty and valid
  if (batch_dirty && batch_len > 0) {
    memcpy(out_data, batch_buffer, batch_len);
    out_len = batch_len;
    return true;
  }
  size_t len = prefs.getBytesLength(NVS_KEY_RECORDING);
  if (len == 0) return false;
  if (len > RECORD_BUFFER_SIZE) len = RECORD_BUFFER_SIZE;
  if (prefs.getBytes(NVS_KEY_RECORDING, out_data, len) != len) return false;
  out_len = (uint16_t)len;
  return true;
}

bool Storage::clearRecording() {
  if (!begin()) return false;
  prefs.remove(NVS_KEY_RECORDING);
  prefs.remove(NVS_KEY_RECORDING_LEN);
  batch_len = 0;
  batch_dirty = false;
  memset(batch_buffer, 0, sizeof(batch_buffer));
  incWriteCycle();
  return true;
}

// ---------- SD card raw binary ----------
bool Storage::saveRecordingToSD(const byte* data, uint16_t len) {
  if (!sdBegin()) return false;
  File f = SD.open("/recording.bin", FILE_WRITE);
  if (!f) return false;
  f.write(data, len);
  f.close();
  incWriteCycle();
  return true;
}

bool Storage::loadRecordingFromSD(byte* out_data, uint16_t& out_len) {
  if (!sdBegin()) return false;
  File f = SD.open("/recording.bin", FILE_READ);
  if (!f) return false;
  uint16_t len = f.size();
  if (len == 0 || len > RECORD_BUFFER_SIZE) { f.close(); return false; }
  f.read(out_data, len);
  f.close();
  out_len = len;
  return true;
}

// ---------- Device settings ----------
bool Storage::saveSetting(const char* key, const void* value, size_t len) {
  if (!begin()) return false;
  bool r = prefs.putBytes(key, value, len);
  if (r) incWriteCycle();
  return r;
}

bool Storage::loadSetting(const char* key, void* out_value, size_t len) {
  if (!begin()) return false;
  size_t stored_len = prefs.getBytesLength(key);
  if (stored_len != len) return false;
  return prefs.getBytes(key, out_value, len) == len;
}

// ---------- Radio config persistence ----------
// A versioned header wraps the raw RadioConfig so a future struct layout change
// (or a different firmware build) is rejected and the compiled defaults win.
namespace {
  const char RADIO_CFG_KEY[] = "radiocfg";
  const uint16_t RADIO_CFG_MAGIC = 0xC110;
  const uint8_t RADIO_CFG_VERSION = 1;

  struct StoredRadioConfig {
    uint16_t magic;
    uint8_t version;
    uint8_t reserved;
    RadioConfig config;
  };
}

bool Storage::saveRadioConfig(const RadioConfig& cfg) {
  StoredRadioConfig s;
  s.magic = RADIO_CFG_MAGIC;
  s.version = RADIO_CFG_VERSION;
  s.reserved = 0;
  s.config = cfg;
  return saveSetting(RADIO_CFG_KEY, &s, sizeof(s));
}

bool Storage::loadRadioConfig(RadioConfig& cfg) {
  StoredRadioConfig s;
  if (!loadSetting(RADIO_CFG_KEY, &s, sizeof(s))) return false;
  if (s.magic != RADIO_CFG_MAGIC || s.version != RADIO_CFG_VERSION) return false;
  cfg = s.config;
  return true;
}

// ---------- Last-used menu / mode state ----------
namespace {
  const char MODE_STATE_KEY[] = "modestate";
  const uint16_t MODE_STATE_MAGIC = 0xC111;
  const uint8_t MODE_STATE_VERSION = 1;

  struct StoredModeState {
    uint16_t magic;
    uint8_t version;
    uint8_t reserved;
    Storage::ModeState state;
  };
}

bool Storage::saveModeState(const ModeState& st) {
  StoredModeState s;
  s.magic = MODE_STATE_MAGIC;
  s.version = MODE_STATE_VERSION;
  s.reserved = 0;
  s.state = st;
  return saveSetting(MODE_STATE_KEY, &s, sizeof(s));
}

bool Storage::loadModeState(ModeState& st) {
  StoredModeState s;
  if (!loadSetting(MODE_STATE_KEY, &s, sizeof(s))) return false;
  if (s.magic != MODE_STATE_MAGIC || s.version != MODE_STATE_VERSION) return false;
  st = s.state;
  return true;
}

void Storage::resetToDefaults() {
  if (!begin()) return;
  prefs.clear();
  write_cycle_count = 0;
  batch_len = 0;
  batch_dirty = false;
  incWriteCycle();
}
