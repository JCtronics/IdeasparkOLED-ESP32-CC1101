#include "radio.h"

Radio radio;

Radio::Radio() : mode(RADIO_MODE_IDLE), record_pos(0), frame_count(0),
  scan_active(false), scan_freq(0), scan_start(0), scan_stop(0), scan_step(0),
  scan_samples(0), last_scan_freq(0), last_scan_rssi(-100),
  brute_active(false), brute_abort(false), brute_code(0), brute_bit(0),
  brute_repeat(0), brute_next_symbol_us(0), brute_symbol_us(0), brute_bits(0),
  raw_count(0), raw_start_us(0), raw_last_edge_us(0), raw_capturing(false),
  raw_sample_rate_hz(1000000), decode_type(DECODE_NONE),
  pt2262{0, 0, false, false},
  last_payload(0), repeat_count(0), rolling_detected(false)
{
  memset(record_buffer, 0, RECORD_BUFFER_SIZE);
  memset(frame_index, 0, sizeof(frame_index));
  memset(frame_lengths, 0, sizeof(frame_lengths));
  memset(&status, 0, sizeof(status));
  memset(&config, 0, sizeof(config));
  memset(raw_timings, 0, sizeof(raw_timings));
  memset(decode_text, 0, sizeof(decode_text));
  memset(&timing_stats, 0, sizeof(timing_stats));
}

bool Radio::begin() {
  ELECHOUSE_cc1101.setSpiPin(CC1101_SCK, CC1101_MISO, CC1101_MOSI, CC1101_SS);
  ELECHOUSE_cc1101.setGDO(CC1101_GDO0, CC1101_GDO2);
  
  ELECHOUSE_cc1101.Init();
  
  initDefaults();
  return true;
}

void Radio::initDefaults() {
  config.freq_mhz = DEFAULT_FREQ_MHZ;
  config.modulation = DEFAULT_MODULATION;
  config.deviation = DEFAULT_DEVIATION;
  config.channel = DEFAULT_CHANNEL;
  config.chsp = DEFAULT_CHSP;
  config.rxbw = DEFAULT_RXBW;
  config.drate = DEFAULT_DRATE;
  config.pa = DEFAULT_PA;
  config.sync_mode = DEFAULT_SYNC_MODE;
  config.sync_word_h = DEFAULT_SYNC_WORD_H;
  config.sync_word_l = DEFAULT_SYNC_WORD_L;
  config.addr_chk = DEFAULT_ADDR_CHK;
  config.addr = DEFAULT_ADDR;
  config.white_data = DEFAULT_WHITE_DATA;
  config.pkt_format = DEFAULT_PKT_FORMAT;
  config.length_config = DEFAULT_LENGTH_CONFIG;
  config.packet_length = DEFAULT_PACKET_LENGTH;
  config.crc = DEFAULT_CRC;
  config.crc_af = DEFAULT_CRC_AF;
  config.dc_filter = DEFAULT_DC_FILTER;
  config.manchester = DEFAULT_MANCHESTER;
  config.fec = DEFAULT_FEC;
  config.pre = DEFAULT_PRE;
  config.pqt = DEFAULT_PQT;
  config.append_status = DEFAULT_APPEND_STATUS;
  
  applyConfig(config);
}

void Radio::applyConfig(const RadioConfig& cfg) {
  config = cfg;
  
  ELECHOUSE_cc1101.Init();
  ELECHOUSE_cc1101.setMHZ(config.freq_mhz);
  ELECHOUSE_cc1101.setModulation(config.modulation);
  ELECHOUSE_cc1101.setDeviation(config.deviation);
  ELECHOUSE_cc1101.setChannel(config.channel);
  ELECHOUSE_cc1101.setChsp(config.chsp);
  ELECHOUSE_cc1101.setRxBW(config.rxbw);
  ELECHOUSE_cc1101.setDRate(config.drate);
  ELECHOUSE_cc1101.setPA(config.pa);
  ELECHOUSE_cc1101.setSyncMode(config.sync_mode);
  ELECHOUSE_cc1101.setSyncWord(config.sync_word_h, config.sync_word_l);
  ELECHOUSE_cc1101.setAdrChk(config.addr_chk);
  ELECHOUSE_cc1101.setAddr(config.addr);
  ELECHOUSE_cc1101.setWhiteData(config.white_data);
  ELECHOUSE_cc1101.setPktFormat(config.pkt_format);
  ELECHOUSE_cc1101.setLengthConfig(config.length_config);
  ELECHOUSE_cc1101.setPacketLength(config.packet_length);
  ELECHOUSE_cc1101.setCrc(config.crc);
  ELECHOUSE_cc1101.setCRC_AF(config.crc_af);
  ELECHOUSE_cc1101.setDcFilterOff(config.dc_filter);
  ELECHOUSE_cc1101.setManchester(config.manchester);
  ELECHOUSE_cc1101.setFEC(config.fec);
  ELECHOUSE_cc1101.setPRE(config.pre);
  ELECHOUSE_cc1101.setPQT(config.pqt);
  ELECHOUSE_cc1101.setAppendStatus(config.append_status);
  
  ELECHOUSE_cc1101.SetRx();
  mode = RADIO_MODE_RX;
}

void Radio::setMode(RadioMode m) {
  mode = m;
}

bool Radio::receivePacket(byte* buffer, uint8_t& len, uint16_t timeout_ms) {
  uint32_t start = millis();
  while (millis() - start < timeout_ms) {
    if (ELECHOUSE_cc1101.CheckReceiveFlag()) {
      len = ELECHOUSE_cc1101.ReceiveData(buffer);
      if (len > 0) {
        updateStatus();
        return true;
      }
    }
    delay(1);
  }
  return false;
}

bool Radio::checkPacket(byte* buffer, uint8_t& len) {
  if (ELECHOUSE_cc1101.CheckReceiveFlag()) {
    len = ELECHOUSE_cc1101.ReceiveData(buffer);
    if (len > 0) {
      updateStatus();
      return true;
    }
  }
  return false;
}

bool Radio::sendPacket(const byte* buffer, uint8_t len) {
  ELECHOUSE_cc1101.SendData((byte*)buffer, len);
  delay(10);
  return true;
}

void Radio::startRx() {
  ELECHOUSE_cc1101.SetRx();
  mode = RADIO_MODE_RX;
}

void Radio::startTx() {
  ELECHOUSE_cc1101.SetTx();
  mode = RADIO_MODE_TX;
}

void Radio::startJam() {
  ELECHOUSE_cc1101.setPktFormat(2);  // Random TX mode
  ELECHOUSE_cc1101.SetTx();
  mode = RADIO_MODE_JAM;
}

void Radio::stop() {
  ELECHOUSE_cc1101.setPktFormat(config.pkt_format);
  ELECHOUSE_cc1101.SetRx();
  mode = RADIO_MODE_RX;
}

void Radio::startScan(float start_mhz, float stop_mhz, float step_mhz) {
  scan_start = start_mhz;
  scan_stop = stop_mhz;
  scan_step = step_mhz;
  scan_freq = start_mhz;
  scan_samples = 0;
  last_scan_freq = start_mhz;
  last_scan_rssi = -100;
  scan_active = true;
  mode = RADIO_MODE_SCAN;
  ELECHOUSE_cc1101.setRxBW(58);
  ELECHOUSE_cc1101.SetRx();
}

bool Radio::scanStep(float& best_freq, int8_t& best_rssi) {
  if (!scan_active) return true;
  
  static int8_t local_best_rssi = -100;
  static float local_best_freq = 0;
  
  // Initialize statics on first call of a new scan
  if (scan_freq == scan_start) {
    local_best_rssi = -100;
    local_best_freq = scan_start;
  }
  
  if (scan_freq > scan_stop) {
    scan_active = false;
    best_freq = local_best_freq;
    best_rssi = local_best_rssi;
    ELECHOUSE_cc1101.setRxBW(config.rxbw);
    ELECHOUSE_cc1101.setMHZ(config.freq_mhz);
    ELECHOUSE_cc1101.SetRx();
    mode = RADIO_MODE_RX;
    return true;
  }
  
  ELECHOUSE_cc1101.setMHZ(scan_freq);
  delay(3);
  int8_t rssi = ELECHOUSE_cc1101.getRssi();

  // Publish the single-step result so the menu can build a live spectrum.
  last_scan_freq = scan_freq;
  last_scan_rssi = rssi;
  scan_samples++;

  if (rssi > local_best_rssi) {
    local_best_rssi = rssi;
    local_best_freq = scan_freq;
  }
  
  scan_freq += scan_step;
  best_freq = local_best_freq;
  best_rssi = local_best_rssi;
  return false;
}

bool Radio::isScanning() const {
  return scan_active;
}

void Radio::stopScan() {
  scan_active = false;
  ELECHOUSE_cc1101.setRxBW(config.rxbw);
  ELECHOUSE_cc1101.setMHZ(config.freq_mhz);
  ELECHOUSE_cc1101.SetRx();
  mode = RADIO_MODE_RX;
}

// Legacy blocking scan (kept for compatibility)
void Radio::scan(float start_mhz, float stop_mhz, float step_mhz, float& best_freq, int8_t& best_rssi) {
  startScan(start_mhz, stop_mhz, step_mhz);
  while (isScanning()) {
    scanStep(best_freq, best_rssi);
  }
}

void Radio::startBrute(uint16_t symbol_us, uint8_t bits) {
  brute_symbol_us = symbol_us;
  brute_bits = bits;
  brute_code = 0;
  brute_bit = 0;
  brute_repeat = 0;
  brute_active = true;
  brute_abort = false;
  mode = RADIO_MODE_BRUTE;
  ELECHOUSE_cc1101.setCCMode(0);
  ELECHOUSE_cc1101.setPktFormat(3);
  ELECHOUSE_cc1101.SetTx();
  pinMode(CC1101_GDO0, OUTPUT);
  brute_next_symbol_us = micros();
}

bool Radio::bruteStep() {
  if (!brute_active || brute_abort) {
    stopBrute();
    return true;
  }
  
  uint16_t total = 1 << brute_bits;
  
  // Send one symbol per call, gated by micros() for precise timing
  uint32_t now = micros();
  if ((int32_t)(now - brute_next_symbol_us) < 0) return false;
  
  // Set GDO0 to current bit value
  if (brute_bit < brute_bits) {
    bool bit_val = (brute_code >> (brute_bits - 1 - brute_bit)) & 1;
    digitalWrite(CC1101_GDO0, bit_val ? HIGH : LOW);
    brute_next_symbol_us += brute_symbol_us;
    brute_bit++;
  } else {
    // End of one code transmission: move to next repeat or next code
    brute_bit = 0;
    brute_repeat++;
    if (brute_repeat >= 5) {
      brute_repeat = 0;
      brute_code++;
      if (brute_code >= total) {
        // Done
        stopBrute();
        return true;
      }
    }
    brute_next_symbol_us += brute_symbol_us; // inter-code gap
  }
  
  return false;
}

bool Radio::isBruteRunning() const {
  return brute_active;
}

void Radio::stopBrute() {
  brute_active = false;
  ELECHOUSE_cc1101.setCCMode(1);
  ELECHOUSE_cc1101.setPktFormat(config.pkt_format);
  ELECHOUSE_cc1101.SetRx();
  pinMode(CC1101_GDO0, INPUT);
  mode = RADIO_MODE_RX;
}

// ---------- Raw timing capture ----------
bool Radio::startRawCapture() {
  raw_count = 0;
  raw_capturing = true;
  raw_sample_rate_hz = 1000000;
  mode = RADIO_MODE_RAW_RX;
  ELECHOUSE_cc1101.setCCMode(0);
  ELECHOUSE_cc1101.setPktFormat(3);
  ELECHOUSE_cc1101.SetRx();
  pinMode(CC1101_GDO0, INPUT);
  raw_start_us = micros();
  raw_last_edge_us = raw_start_us;
  bool level = digitalRead(CC1101_GDO0);
  if (raw_count < RAW_TIMING_BUFFER_SIZE) {
    raw_timings[raw_count].time_us = 0;
    raw_timings[raw_count].level = level;
    raw_count++;
  }
  return true;
}

bool Radio::captureRawStep() {
  if (!raw_capturing) return true;
  
  uint32_t now = micros();
  uint32_t elapsed = now - raw_start_us;
  
  // Timeout
  if (elapsed > RAW_CAPTURE_TIMEOUT_MS * 1000UL) {
    stopRawCapture();
    return true;
  }
  
  bool level = digitalRead(CC1101_GDO0);
  if (level != raw_timings[raw_count - 1].level) {
    if (raw_count < RAW_TIMING_BUFFER_SIZE) {
      raw_timings[raw_count].time_us = elapsed;
      raw_timings[raw_count].level = level;
      raw_count++;
      raw_last_edge_us = elapsed;
    } else {
      stopRawCapture();
      return true;
    }
  }
  
  return false;
}

bool Radio::isCapturingRaw() const {
  return raw_capturing;
}

void Radio::stopRawCapture() {
  raw_capturing = false;
  ELECHOUSE_cc1101.setCCMode(1);
  ELECHOUSE_cc1101.setPktFormat(config.pkt_format);
  ELECHOUSE_cc1101.SetRx();
  pinMode(CC1101_GDO0, INPUT);
  mode = RADIO_MODE_RX;
}

// ---------- Protocol decoding ----------
static uint16_t pulseWidthUs(const Radio::TimingSample* t, uint16_t i, uint16_t n) {
  if (i + 1 >= n) return 0;
  return (uint16_t)(t[i + 1].time_us - t[i].time_us);
}

// Count pulses in a width bucket
static bool matchWidth(uint16_t pw, uint16_t target, uint16_t tol) {
  return pw > 0 && pw >= (target - tol) && pw <= (target + tol);
}

void Radio::decodeRawTimings() {
  decode_type = DECODE_NONE;
  memset(decode_text, 0, sizeof(decode_text));
  pt2262 = {0, 0, false, false};
  rolling_detected = false;
  last_payload = 0;
  repeat_count = 0;

  if (raw_count < 16) {
    strlcpy(decode_text, "Too few samples", sizeof(decode_text));
    return;
  }

  // Collect pulse widths
  uint16_t widths[RAW_TIMING_BUFFER_SIZE];
  uint16_t wcount = 0;
  for (uint16_t i = 0; i + 1 < raw_count && wcount < RAW_TIMING_BUFFER_SIZE; i++) {
    uint16_t pw = pulseWidthUs(raw_timings, i, raw_count);
    if (pw > 0 && pw < 20000) widths[wcount++] = pw;
  }
  if (wcount < 8) {
    strlcpy(decode_text, "No valid pulses", sizeof(decode_text));
    return;
  }

  // Median-ish representative symbol width (use mean of smallest half)
  uint32_t total = 0; uint16_t cnt = 0;
  for (uint16_t i = 0; i < wcount; i++) {
    if (widths[i] < 4000) { total += widths[i]; cnt++; }
  }
  if (cnt == 0) {
    strlcpy(decode_text, "No sub-4ms pulses", sizeof(decode_text));
    return;
  }
  uint16_t sym = (uint16_t)(total / cnt);

  // ---------- PT2262 / EV1527 ----------
  // Structure: [sync high ~4x sym][sync low ~4x sym] then 24-26 symbol cells.
  // Each cell: 1 = high(1T)+low(3T); 0 = high(3T)+low(1T); F = high(1T)+gap(3T)
  bool is_pt = false;
  if (wcount >= 4 &&
      matchWidth(widths[0], sym * 4, sym) &&
      matchWidth(widths[1], sym * 4, sym)) {
    is_pt = true;
  }

  if (is_pt && sym > 150 && sym < 3000) {
    // Bit slice: read pairs of pulses after the 2-pulse sync
    uint32_t bit_buf = 0;
    uint8_t bit_count = 0;
    uint16_t idx = 2;
    while (idx + 1 < wcount && bit_count < 26) {
      uint16_t high = widths[idx++];
      uint16_t low = (idx < wcount) ? widths[idx++] : 0;
      bool bit_one = false;
      if (matchWidth(high, sym, sym/2) && matchWidth(low, sym*3, sym)) {
        bit_one = true;   // 1: short-high, long-low
      } else if (matchWidth(high, sym*3, sym) && matchWidth(low, sym, sym/2)) {
        bit_one = false;  // 0: long-high, short-low
      } else if (matchWidth(high, sym, sym/2) && low == 0) {
        bit_one = false;  // F (floating): treat as 0
      } else {
        break; // not a clean cell
      }
      bit_buf = (bit_buf << 1) | (bit_one ? 1 : 0);
      bit_count++;
    }

    // PT2262: 12 address bits + 4 data bits + 1 toggle bit = 17-18 bits typical
    // EV1527: 20 address + 4 data + toggle = 25 bits
    if (bit_count >= 17) {
      pt2262.valid = true;
      uint32_t val = bit_buf;
      // Assume LSB-first within groups; take low 17 bits as addr(12)+data(4)+toggle(1)
      pt2262.address = val & 0xFFF;
      pt2262.data = (uint8_t)((val >> 12) & 0xF);
      pt2262.toggle = (val >> 16) & 1;
      snprintf(decode_text, sizeof(decode_text),
               "PT2262 addr=0x%lX data=0x%X tog=%u bits=%u",
               (unsigned long)pt2262.address, pt2262.data, pt2262.toggle ? 1 : 0, bit_count);
    } else {
      snprintf(decode_text, sizeof(decode_text), "PT2262-ish bits=%u raw=0x%lX", bit_count, (unsigned long)bit_buf);
    }
    decode_type = DECODE_PT2262;

    // Rolling code detection: compare payload to last capture
    uint32_t payload = bit_buf & 0x1FFFFF;
    if (last_payload != 0 && payload != last_payload) {
      rolling_detected = true;
      repeat_count++;
      char tmp[64];
      snprintf(tmp, sizeof(tmp), " [ROLLING last=0x%lX]", (unsigned long)last_payload);
      strlcat(decode_text, tmp, sizeof(decode_text));
    }
    last_payload = payload;
    return;
  }

  // ---------- Oregon Scientific (weather sensors) ----------
  // Preamble ~1024ms of 1000Hz, then sync 1012, then 4/8/8 manchester-ish encoded bytes.
  // Pulse widths ~500us mark, ~1500us space (or inverse). Detect by long ~4x-preamble gap then regular ~500us cells.
  bool oregon = false;
  uint16_t long_count = 0;
  for (uint16_t i = 0; i < wcount; i++) {
    if (widths[i] > sym * 6 && widths[i] < sym * 12) long_count++;
  }
  if (long_count >= 2 && sym > 300 && sym < 1200) {
    // Attempt OOK/manchester decode into bytes
    uint8_t bytes[8];
    uint8_t bcount = 0;
    uint8_t cur = 0; uint8_t cbit = 0;
    bool ok = true;
    for (uint16_t i = 0; i < wcount && bcount < 8 && ok; i++) {
      uint16_t pw = widths[i];
      if (matchWidth(pw, sym, sym/2)) {
        cur = (cur << 1) | 1; cbit++;
      } else if (matchWidth(pw, sym*3, sym)) {
        cur = (cur << 1) | 0; cbit++;
      } else if (pw > sym*6) {
        // long gap - possible byte boundary
        if (cbit == 8) { bytes[bcount++] = cur; cur = 0; cbit = 0; }
      }
      if (cbit == 8) { bytes[bcount++] = cur; cur = 0; cbit = 0; }
    }
    if (bcount >= 4) {
      decode_type = DECODE_OREGON;
      snprintf(decode_text, sizeof(decode_text),
               "OREGON %02X%02X%02X%02X... (%u bytes)", bytes[0], bytes[1], bytes[2], bytes[3], bcount);
      return;
    }
    oregon = true;
  }

  // ---------- Nexus ----------
  // 50 bytes, 368us pulses, preamble + manchester.
  if (!oregon && sym > 200 && sym < 700 && wcount >= 60) {
    bool nexus = true;
    for (uint16_t i = 0; i < 40 && i < wcount; i++) {
      if (widths[i] < sym/2 || widths[i] > sym*4) { nexus = false; break; }
    }
    if (nexus) {
      decode_type = DECODE_NEXUS;
      snprintf(decode_text, sizeof(decode_text), "NEXUS %u pulses sym=%uus", wcount, sym);
      return;
    }
  }

  // ---------- La Crosse ----------
  // 8-10 bytes, ~490us pulse, OOK, manchester-ish, starts with 0x9C/0x9A sync.
  if (!oregon && sym > 300 && sym < 900 && wcount >= 20) {
    // check first byte sync-ish
    bool lacrosse = true;
    for (uint16_t i = 0; i < 16 && i < wcount; i++) {
      if (widths[i] < sym/3 || widths[i] > sym*3) { lacrosse = false; break; }
    }
    if (lacrosse) {
      decode_type = DECODE_LACROSSE;
      snprintf(decode_text, sizeof(decode_text), "LACROSSE %u pulses sym=%uus", wcount, sym);
      return;
    }
  }

  // ---------- Manchester fallback ----------
  bool manchester = true;
  for (uint16_t i = 0; i + 1 < raw_count && i < 40; i++) {
    uint16_t pw = pulseWidthUs(raw_timings, i, raw_count);
    if (pw > 0 && pw < 10000 && (pw < sym / 3 || pw > sym * 2)) { manchester = false; break; }
  }
  if (manchester) {
    snprintf(decode_text, sizeof(decode_text), "Manchester avg=%uus", sym);
    decode_type = DECODE_MANCHESTER;
    return;
  }

  // ---------- NRZ fallback ----------
  snprintf(decode_text, sizeof(decode_text), "NRZ avg=%uus", sym);
  decode_type = DECODE_NRZ;
}

// ---------- Symbol-timing analyser ----------
// Builds a pulse-width histogram from the last raw capture and estimates the
// shortest common pulse (1T symbol). Runs once when capture stops, so the
// insertion sort below is not on a hot path.
void Radio::analyzeRawTimings() {
  memset(&timing_stats, 0, sizeof(timing_stats));
  if (raw_count < 2) return;

  uint16_t widths[RAW_TIMING_BUFFER_SIZE];
  uint16_t wcount = 0;
  for (uint16_t i = 0; i + 1 < raw_count && wcount < RAW_TIMING_BUFFER_SIZE; i++) {
    uint32_t dt = raw_timings[i + 1].time_us - raw_timings[i].time_us;
    if (dt > 0 && dt < 20000) widths[wcount++] = (uint16_t)dt;
  }
  timing_stats.pulses = wcount;
  if (wcount == 0) return;

  // Upper bounds for buckets 0..10; bucket 11 collects everything above 3 ms.
  static const uint16_t edges[TIMING_HIST_BUCKETS - 1] = {
    100, 200, 300, 400, 500, 700, 900, 1200, 1600, 2200, 3000
  };

  uint16_t mn = 0xFFFF, mx = 0;
  for (uint16_t i = 0; i < wcount; i++) {
    uint16_t w = widths[i];
    if (w < mn) mn = w;
    if (w > mx) mx = w;
    uint8_t b = TIMING_HIST_BUCKETS - 1;
    for (uint8_t e = 0; e < TIMING_HIST_BUCKETS - 1; e++) {
      if (w <= edges[e]) { b = e; break; }
    }
    if (timing_stats.hist[b] < 0xFFFF) timing_stats.hist[b]++;
  }
  timing_stats.min_us = mn;
  timing_stats.max_us = mx;

  // In-place insertion sort for the median.
  for (uint16_t i = 1; i < wcount; i++) {
    uint16_t key = widths[i];
    int16_t j = (int16_t)i - 1;
    while (j >= 0 && widths[j] > key) {
      widths[j + 1] = widths[j];
      j--;
    }
    widths[j + 1] = key;
  }
  timing_stats.median_us = widths[wcount / 2];

  // Symbol (1T) estimate: most populated bucket among short pulses. PT2262 /
  // EV1527 style OOK remotes cluster their short High/Low pulses here; the 3T
  // pulses land in a much longer bucket.
  uint16_t best = 0;
  uint8_t bb = 0;
  for (uint8_t b = 0; b < 9; b++) {
    if (timing_stats.hist[b] > best) {
      best = timing_stats.hist[b];
      bb = b;
    }
  }
  timing_stats.dominant_bucket = bb;
  uint16_t lo = (bb == 0) ? 0 : edges[bb - 1];
  uint16_t hi = edges[bb];
  timing_stats.symbol_us = (uint16_t)((lo + hi) / 2);
}

// Legacy blocking brute force (kept for compatibility)
void Radio::bruteForce(uint16_t symbol_us, uint8_t bits) {
  startBrute(symbol_us, bits);
  while (isBruteRunning()) {
    bruteStep();
  }
}

void Radio::rawReceive(uint16_t sample_us, byte* buffer, uint16_t max_bytes) {
  mode = RADIO_MODE_RAW_RX;
  ELECHOUSE_cc1101.setCCMode(0);
  ELECHOUSE_cc1101.setPktFormat(3);
  ELECHOUSE_cc1101.SetRx();
  
  pinMode(CC1101_GDO0, INPUT);
  
  // Wait for signal
  while (digitalRead(CC1101_GDO0) == LOW) {
    delayMicroseconds(100);
  }
  
  for (uint16_t i = 0; i < max_bytes; i++) {
    byte b = 0;
    for (int bit = 7; bit >= 0; bit--) {
      bitWrite(b, bit, digitalRead(CC1101_GDO0));
      delayMicroseconds(sample_us);
    }
    buffer[i] = b;
  }
  
  ELECHOUSE_cc1101.setCCMode(1);
  ELECHOUSE_cc1101.setPktFormat(config.pkt_format);
  ELECHOUSE_cc1101.SetRx();
  mode = RADIO_MODE_RX;
}

void Radio::rawSend(uint16_t sample_us, const byte* buffer, uint16_t len) {
  mode = RADIO_MODE_RAW_TX;
  ELECHOUSE_cc1101.setCCMode(0);
  ELECHOUSE_cc1101.setPktFormat(3);
  ELECHOUSE_cc1101.SetTx();
  
  pinMode(CC1101_GDO0, OUTPUT);
  
  for (uint16_t i = 0; i < len; i++) {
    byte b = buffer[i];
    for (int bit = 7; bit >= 0; bit--) {
      digitalWrite(CC1101_GDO0, bitRead(b, bit));
      delayMicroseconds(sample_us);
    }
  }
  
  ELECHOUSE_cc1101.setCCMode(1);
  ELECHOUSE_cc1101.setPktFormat(config.pkt_format);
  ELECHOUSE_cc1101.SetRx();
  pinMode(CC1101_GDO0, INPUT);
  mode = RADIO_MODE_RX;
}

void Radio::updateStatus() {
  status.rssi = ELECHOUSE_cc1101.getRssi();
  status.lqi = ELECHOUSE_cc1101.getLqi();
  status.crc_ok = (config.crc && status.lqi > 0);
  status.last_rx_ms = millis();
}

uint8_t Radio::getChipId() {
  // CC1101 doesn't have a simple chip ID register accessible via this lib
  // Return PARTNUM from status register if available
  return 0x00;  // placeholder
}

void Radio::recordFrame(const byte* data, uint8_t len) {
  if (frame_count >= 32) return;
  if (record_pos + 1 + len >= RECORD_BUFFER_SIZE) return;
  
  frame_index[frame_count] = record_pos;
  record_buffer[record_pos++] = len;
  memcpy(&record_buffer[record_pos], data, len);
  record_pos += len;
  frame_lengths[frame_count] = len;
  frame_count++;
}

void Radio::recordRaw(const byte* data, uint16_t len) {
  if (record_pos + len >= RECORD_BUFFER_SIZE) return;
  memcpy(&record_buffer[record_pos], data, len);
  record_pos += len;
}

uint16_t Radio::getRecordedSize() const {
  return record_pos;
}

const byte* Radio::getRecordedData() const {
  return record_buffer;
}

void Radio::clearRecording() {
  record_pos = 0;
  frame_count = 0;
  memset(frame_index, 0, sizeof(frame_index));
  memset(frame_lengths, 0, sizeof(frame_lengths));
}

uint8_t Radio::getFrameCount() const {
  return frame_count;
}

uint8_t Radio::getFrame(uint8_t index, byte* out_buffer, uint8_t& out_len) const {
  if (index >= frame_count) return 0;
  
  uint16_t pos = frame_index[index];
  uint8_t len = frame_lengths[index];
  out_len = len;
  memcpy(out_buffer, &record_buffer[pos + 1], len);
  return 1;
}

void Radio::setFrequency(float freq_mhz) {
  config.freq_mhz = freq_mhz;
  ELECHOUSE_cc1101.setMHZ(freq_mhz);
}