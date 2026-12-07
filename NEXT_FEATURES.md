# Next Features & Enhancement Roadmap

Target platform: **IdeaSpark ESP32 OLED** (ESP32-WROOM-32D + integrated SSD1306 128x64 OLED) driving an **E07-M1101D CC1101** over SPI.

> **Board power note**: the on-board JST LiPo connector provides the battery and the board's USB charge controller handles charging. There is no software battery monitor in the firmware; any battery-level UI would be a future hardware addition (I2C fuel gauge).

## Already in the codebase (context for new work)

- Gesture navigation: BOOT tap = DOWN, double tap = UP, triple tap = BACK, hold = SELECT; BOOT+RST at power-on = download mode
- Packet RX/TX, jammer, scan, brute force, record/replay, raw capture
- Protocol decoders: PT2262/EV1527, Manchester, NRZ; waterfall display
- SD card persistence
- Settings persistence: every confirmed Settings change is stored in NVS and restored at boot (versioned blob, falls back to compiled defaults on mismatch)
- **Per-mode state persistence**: last root menu position, scan band preset, brute parameters
- **Reset to defaults**: NVS clear + compiled defaults restore via Settings menu
- **Live spectrum analyser**: peak-hold FFT-style bar graph during Scan, band preset cycling
- **Symbol-timing analyser**: pulse-width histogram + 1T estimate after Raw Capture

## Priority 1: Core Usability

### On-screen help overlay - **IMPLEMENTED**
- Root menu entry **Help** opens an overlay drawn from the current menu state
- Overlay shows BOOT gestures, UP/DN handling, HOLD-to-confirm / TRIPLE-to-abort hints
- Quick reference (BOOT tap/double/triple/hold, RST reset, BOOT+RST flash) shown for Help / About states
- Dismiss with HOLD (SELECT) or TRIPLE (BACK)

### Menu polish - **CAROUSEL IN YELLOW BAND**
- Root menu pins the selected entry in the physical yellow top band (rows 0-15), full-width lit bar with black text
- Next three entries are listed below in blue; DOWN scrolls the list one entry, UP reverses it
- Both directions wrap (RX / Sniffer <-> Help), so navigation cycles forever
- Settings keeps the scroll-to-selected list (5 visible rows, clamped scroll) because its header occupies the yellow band
- Help entry added at end of root menu (index 11, `ROOT_COUNT` 12)

### Confirm dialogs - **IMPLEMENTED**
- Jam start asks "JAM START?" (HOLD = yes, TRIPLE = no)
- Brute force start asks "BRUTE FORCE START?" (HOLD = yes, TRIPLE = no)
- Reset to defaults asks "RESET TO DEFAULTS?" (HOLD = yes, TRIPLE = no)

### Settings persistence - **IMPLEMENTED**
- Confirmed Settings edits are clamped to each setting's `min_val`/`max_val`, applied to the radio, then written to NVS
- `Storage::saveRadioConfig()` / `loadRadioConfig()` wrap the config in a magic+version header (`0xC110` / v1) so layout changes fall back to compiled defaults instead of mis-applying stale data
- `setup()` restores the saved config after `radio.begin()`, then logs `Radio config: restored from NVS | <freq> | ...`
- Boot default remains **315.00 MHz** (`DEFAULT_FREQ_MHZ`) on a blank NVS

### Per-mode state persistence - **IMPLEMENTED**
- `Storage::saveModeState()` / `loadModeState()` persist root menu index, scan band index, brute parameters
- Restored in `Menu::begin()`; updated on band change and at most once/second

### Status bar
- Battery icon code removed along with the retired battery monitor; status bar shows RSSI / modulation / PA
- Status bar no longer drawn in the main menu root screen (it overlapped the bottom menu rows while scrolling); still used on other screens

## Priority 2: Signal Analysis

### Live spectrum / FFT - **IMPLEMENTED (Scan mode)**
- Real-time bar graph during scans with peak hold and max-hold
- Band presets: 315, 433, 868, 915 MHz; UP/DOWN cycles presets while scanning

### Field measurements
- Pulse width histogram / symbol timing analyzer - **IMPLEMENTED (Raw Capture → Timing Analyzer)**
- Modulation classifier (ASK vs FSK vs OOK vs 4-FSK) - **PARTIAL (protocol decode)**
- SNR / sensitivity estimation tool

## Priority 3: Protocol & Attack Features

### Additional decoders
- Nexus, Oregon Scientific, Bresser, LaCrosse, HomeLink, generic FSK/FSK preamble parsers
- KeeLoq / rolling-code detection and replay (ARC)

### Brute force enhancements
- Code dictionary upload (CSV) instead of raw hex entry only
- Hopping/brute over multiple channels per band
- Best-signal candidate reporting

## Priority 4: Connectivity & Field Portability

### Wireless control
- Wi-Fi / BLE remote control (webSocket/BLE bridge) - planned in v1.1 already
- ESP32 soft-AP web UI with live RSSI graph and frame capture download

### Firmware updates
- OTA (ESP32 OTA / HTTP download) so field units can update without USB access

### Logging - **IMPLEMENTED (USB serial binary frame log)**
- RX frames emitted as `[type][len][payload]` (type 0 = RX) via `Serial.write`
- TX frames (manual + replay) emitted as `[type][len][payload]` (type 1 = TX)
- Host-side capture via `pio device monitor` / serial monitor at 115200 baud

## Priority 5: Hardware / Mechanical

### Battery status (future)
- I2C fuel gauge (MAX17048 / LC709203F) behind an optional jumper
- Battery icon + percentage on status bar, low-battery warning, deep sleep (RTC) when idle

### Input
- Optional external three-button add-on behind `#define EXTRA_BUTTONS 1`
- Implement optional RST-as-SELECT tap-to-GPIO mod (`#define RST_SENSE_MODE 1`)

## Priority 6: Advanced (v2.0)

### Mesh / multi-protocol
- Zigbee/Thread sniffer (CC2531), LoRa PHY analysis (SX127x), BLE HCI sniffer

### AI-assisted analysis
- TinyML modulation / protocol classification

---

## Recommended features I suggest implementing next (ranked)

Done so far: on-screen help overlay, scroll-to-selected navigation, confirm
dialogs for destructive actions, USB serial binary frame log, carousel root menu,
settings persistence, **per-mode state persistence**, **reset to defaults**, **live
spectrum in Scan mode**, **symbol-timing analyzer after Raw Capture**.
Remaining backlog, in the order I'd tackle it:

1. **Wi-Fi soft-AP web UI** - live RSSI/frame view plus RX/TX from a laptop, no
   cable; also the foundation for OTA. Highest workflow payoff.
2. **OTA firmware updates** - removes the USB dependency once the web UI (or a
   minimal HTTP updater) exists; pair with the Wi-Fi stack already added.
3. **SD card save/load of radio configs + frame logs** - lets field users swap
   configs and export captures without a PC (complements NVS persistence).
4. **Extra protocol decoders** - Nexus, Oregon Scientific, Bresser, LaCrosse.
5. **Brute force from SD dictionary (CSV)** - upload code lists instead of typing
   hex; per-channel hopping and best-signal candidate reporting.
6. **I2C fuel gauge battery monitor** - only when battery status is actually
   needed; optional jumper so it stays off the base BOM.
7. **TinyML modulation/protocol classification** - experimental v2.0 item.

## Implementation notes

- Gesture handling stays in `src/buttons.*`; new actions flow through `menu.onUp/onDown/onSelect/onLongSelect`
- Help overlay: `Menu::drawHelpScreen()` -> `UI::drawHelpScreen(title, line1, line2, line3)`; redrawn with the status bar refresh
- Confirm dialog: `Menu::requestJamConfirm()` / `Menu::requestBruteConfirm()` / `Menu::requestResetConfirm()` set `confirm_pending`; `onSelect`/`onLongSelect` consume it (HOLD=yes, TRIPLE=no)
- Serial binary log: `Menu::logFrameToSerial(type, data, len)` writes `[type][len][payload]`
- Settings persistence: `Menu::exitSettingEdit(true)` clamps + applies + calls `storage.saveRadioConfig()`; `setup()` calls `storage.loadRadioConfig()` after `radio.begin()`
- Per-mode state persistence: `Storage::saveModeState()` / `loadModeState()` persist root index, scan band, brute params; restored in `Menu::begin()`, updated on band change (throttled 1/s)
- Live spectrum: `Radio::scanStep()` publishes `last_scan_freq` / `last_scan_rssi` / `scan_samples`; `Menu::handleScanMode()` fills `spectrum_now[]` / `spectrum_peak[]`; `UI::drawSpectrum()` renders bars + peak caps
- Symbol timing: `Radio::analyzeRawTimings()` builds `TimingStats` with pulse histogram and 1T estimate; `UI::drawTimingAnalyzer()` renders it after raw capture stops
- Status bar telemetry is drawn by `src/ui.cpp`; menu state by `src/menu.cpp`
- Current SPI pin map: CC1101 CSN = **GPIO5**, SD card CS = **GPIO4** (strapping pins; documented in README)

## Contributing

1. Fork the repo
2. Create feature branch
3. Implement with tests
4. Update README and NEXT_FEATURES.md
5. Submit PR

## License

MIT License - see LICENSE file.
