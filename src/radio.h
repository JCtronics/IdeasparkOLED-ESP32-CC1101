#ifndef RADIO_H
#define RADIO_H

#include <Arduino.h>
#include <ELECHOUSE_CC1101_SRC_DRV.h>
#include "config.h"

struct RadioConfig {
  float freq_mhz;
  uint8_t modulation;
  float deviation;
  uint8_t channel;
  float chsp;
  float rxbw;
  float drate;
  int8_t pa;
  uint8_t sync_mode;
  uint8_t sync_word_h;
  uint8_t sync_word_l;
  uint8_t addr_chk;
  uint8_t addr;
  uint8_t white_data;
  uint8_t pkt_format;
  uint8_t length_config;
  uint8_t packet_length;
  uint8_t crc;
  uint8_t crc_af;
  uint8_t dc_filter;
  uint8_t manchester;
  uint8_t fec;
  uint8_t pre;
  uint8_t pqt;
  uint8_t append_status;
};

struct RadioStatus {
  int8_t rssi;
  uint8_t lqi;
  bool crc_ok;
  uint32_t last_rx_ms;
};

enum RadioMode {
  RADIO_MODE_IDLE,
  RADIO_MODE_RX,
  RADIO_MODE_TX,
  RADIO_MODE_JAM,
  RADIO_MODE_SCAN,
  RADIO_MODE_BRUTE,
  RADIO_MODE_RAW_RX,
  RADIO_MODE_RAW_TX
};

class Radio {
public:
  Radio();
  bool begin();
  void applyConfig(const RadioConfig& cfg);
  RadioConfig getConfig() const { return config; }
  RadioStatus getStatus() const { return status; }
  RadioMode getMode() const { return mode; }
  void setMode(RadioMode m);
  
  // High-level operations
  bool receivePacket(byte* buffer, uint8_t& len, uint16_t timeout_ms = 1000);
  bool checkPacket(byte* buffer, uint8_t& len);   // non-blocking
  bool sendPacket(const byte* buffer, uint8_t len);
  void startRx();
  void startTx();
  void startJam();
  void stop();
  void scan(float start_mhz, float stop_mhz, float step_mhz, float& best_freq, int8_t& best_rssi);
  void startScan(float start_mhz, float stop_mhz, float step_mhz);   // non-blocking
  bool scanStep(float& best_freq, int8_t& best_rssi);               // returns true when complete
  bool isScanning() const;
  void stopScan();
  // Per-step results for the live spectrum view (valid after scanStep()).
  int8_t getLastScanRssi() const { return last_scan_rssi; }
  float getLastScanFreq() const { return last_scan_freq; }
  uint16_t getScanSamples() const { return scan_samples; }
  void bruteForce(uint16_t symbol_us, uint8_t bits);                // blocking (legacy)
  void startBrute(uint16_t symbol_us, uint8_t bits);                // non-blocking
  bool bruteStep();                                                 // returns true when complete
  bool isBruteRunning() const;
  void stopBrute();
  void rawReceive(uint16_t sample_us, byte* buffer, uint16_t max_bytes);
  void rawSend(uint16_t sample_us, const byte* buffer, uint16_t len);
  void initDefaults();
  uint8_t getChipId();
  void setFrequency(float freq_mhz);
  
  // Recording buffer
  void recordFrame(const byte* data, uint8_t len);
  void recordRaw(const byte* data, uint16_t len);
  uint16_t getRecordedSize() const;
  const byte* getRecordedData() const;
  void clearRecording();
  uint8_t getFrameCount() const;
  uint8_t getFrame(uint8_t index, byte* out_buffer, uint8_t& out_len) const;

  // Raw timing capture (for real protocol decoding)
  struct TimingSample {
    uint32_t time_us;
    bool level;
  };
  bool startRawCapture();
  bool captureRawStep();
  bool isCapturingRaw() const;
  void stopRawCapture();
  const TimingSample* getRawTimings() const { return raw_timings; }
  uint16_t getRawCount() const { return raw_count; }
  uint32_t getRawSampleRateHz() const { return raw_sample_rate_hz; }

  // Pulse-width histogram / symbol-timing analysis of the last raw capture.
  struct TimingStats {
    uint16_t pulses;                          // valid pulse widths collected
    uint16_t min_us;
    uint16_t median_us;
    uint16_t max_us;
    uint16_t symbol_us;                       // estimated 1T (symbol) period
    uint8_t dominant_bucket;                  // index into hist[]
    uint16_t hist[TIMING_HIST_BUCKETS];
  };
  void analyzeRawTimings();
  const TimingStats& getTimingStats() const { return timing_stats; }

  // Protocol decode results
  enum DecodeType {
    DECODE_NONE = 0,
    DECODE_PT2262,
    DECODE_MANCHESTER,
    DECODE_NRZ,
    DECODE_OREGON,
    DECODE_NEXUS,
    DECODE_LACROSSE,
    DECODE_ROLLING,
    DECODE_UNKNOWN
  };
  DecodeType getDecodeType() const { return decode_type; }
  const char* getDecodeText() const { return decode_text; }
  void decodeRawTimings();

  // Decoded PT2262 fields
  struct Pt2262Result {
    uint32_t address;
    uint8_t data;
    bool toggle;
    bool valid;
  };
  const Pt2262Result& getPt2262() const { return pt2262; }

  bool isRollingDetected() const { return rolling_detected; }

private:
  RadioConfig config;
  RadioStatus status;
  RadioMode mode;
  
  // Non-blocking scan state
  float scan_start, scan_stop, scan_step;
  float scan_freq;
  bool scan_active;
  uint16_t scan_samples;
  float last_scan_freq;
  int8_t last_scan_rssi;
  
  // Non-blocking brute force state
  uint16_t brute_symbol_us;
  uint8_t brute_bits;
  uint16_t brute_code;
  uint8_t brute_bit;
  uint8_t brute_repeat;
  uint32_t brute_next_symbol_us;
  bool brute_active;
  bool brute_abort;

  // Raw capture state
  TimingSample raw_timings[RAW_TIMING_BUFFER_SIZE];
  uint16_t raw_count;
  uint32_t raw_start_us;
  uint32_t raw_last_edge_us;
  bool raw_capturing;
  uint32_t raw_sample_rate_hz;
  TimingStats timing_stats;

  // Decode
  DecodeType decode_type;
  char decode_text[64];
  Pt2262Result pt2262;

  // Rolling code detection
  uint32_t last_payload;
  uint8_t repeat_count;
  bool rolling_detected;

  // Recording
  byte record_buffer[RECORD_BUFFER_SIZE];
  uint16_t record_pos;
  uint8_t frame_count;
  uint16_t frame_index[32];  // start positions of frames
  uint8_t frame_lengths[32];
  
  void updateStatus();
};

extern Radio radio;

#endif
