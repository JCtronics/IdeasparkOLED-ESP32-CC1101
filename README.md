# ESP32 CC1101 Sub-GHz RF Hacking Tool

A portable, standalone RF analysis and hacking tool built on the **IdeaSpark ESP32 OLED** board (ESP32-WROOM-32D with an integrated 128x64 SSD1306 display) and an **E07-M1101D** CC1101 transceiver. No computer or serial terminal required - everything works from the device itself, using the two buttons already on the board.

## Features

- **Frequency range**: 300-348 MHz, 387-464 MHz, 779-928 MHz
- **Modulations**: 2-FSK, GFSK, ASK/OOK, 4-FSK, MSK
- **Packet RX/TX** with full parameter control
- **Frequency scanner** with peak detection + live RSSI waterfall
- **Continuous jammer** on selected band
- **Brute force** for fixed-code garage/door remotes (non-blocking, abortable)
- **Record & replay** (packet and raw modes), NVS + SD card persistence with wear-leveling
- **Raw timing capture** + real protocol decoders: PT2262/EV1527, Manchester, NRZ
- **SD card logging**: save/load recordings to `/recording.bin`
- **Battery**: on-board LiPo connector with USB charging handled by the board's charge controller (no software monitor fitted)
- **On-device menu** with single-button gesture navigation (debounced, tap/double/triple/hold)
- **On-screen help** overlay with current-state gesture hints and quick reference (Help menu entry)
- **Confirm dialogs** before destructive actions (jam start, brute force start)
- **USB serial binary frame log**: typed frames (`[type][len][payload]`) for PC-side analysis
- **Non-blocking active modes**: input remains responsive during scan/brute/record/raw

## Hardware Requirements

| Component | Spec |
|-----------|------|
| Board | IdeaSpark ESP32 OLED (ESP32-WROOM-32D, 4 MB flash, CH340 USB-UART) |
| RF | E07-M1101D CC1101 module (433 MHz SMA or spring-antenna version) |
| Display | Integrated 0.96" SSD1306 128x64 OLED, I2C address `0x3C` |
| Controls | On-board BOOT (GPIO0) and RST (EN) buttons |
| Power | 3.3 V regulated; on-board JST LiPo connector with charge controller (USB charging) |
| Optional | microSD module |

The display and both buttons are part of the board, so the only module you wire up is the CC1101.

## Pinout

| ESP32 pin | Signal | Connects to |
|-----------|--------|-------------|
| GPIO 18 | SCK | CC1101 SCK |
| GPIO 19 | MISO | CC1101 MISO / GDO1 |
| GPIO 23 | MOSI | CC1101 MOSI |
| GPIO 5 | CSN | CC1101 CSN |
| GPIO 32 | GDO0 | CC1101 GDO0 (bit-banged data) |
| GPIO 33 | GDO2 | CC1101 GDO2 |
| 3.3 V | VCC | CC1101 VCC (1.8-3.6 V only) |
| GND | GND | CC1101 GND |
| GPIO 21 / 22 | I2C | on-board OLED (already wired) |
| GPIO 0 | BOOT | on-board button |
| EN | RST | on-board button |
| GPIO 4 | SD_CS | optional microSD module (shares SPI) |

`CSN` is now on **GPIO 5** and the optional SD card `CS` on **GPIO 4**. Both are ESP32 strapping pins; the firmware keeps CS lines released (high) except during an actual SPI transaction, and the CC1101 GDO lines stay off strapping pins (GDO0=32, GDO2=33). If you hit boot or UART download issues after this change, move the CS lines to a pair of free GPIOs.

## Wiring Diagram

```
              E07-M1101D (8-pin footprint)
        ┌────────────────────────────┐
   GND ─┤ 1                       8 ├─ GDO2 ──► GPIO 33
 3.3 V ┤ 2                       7 ├─ MISO ──► GPIO 19
  GDO0 ┤ 3                       6 ├─ MOSI ◄── GPIO 23
   CSN ┤ 4                       5 ├─ SCK  ◄── GPIO 18
        └────────────────────────────┘
        ESP32 → module: CSN=5, SCK=18, MOSI=23
        module → ESP32: MISO=19, GDO0=32, GDO2=33

        SSD1306 OLED, BOOT and RST are on the board.
```

Pin numbering varies between E07-M1101D revisions (8-pin and 10-pin footprints exist). Match by signal name and check the silkscreen on your module, not the numbers above.

**⚠️ CRITICAL**: the CC1101 is a 3.3 V device. Do NOT connect VCC to 5 V. Fit a 100 nF ceramic capacitor close to the module's VCC/GND pins, plus a 10 µF bulk capacitor nearby, to absorb transmit current spikes.

## Flashing the Board

1. Connect the board over USB (CH340 driver required on Windows).
2. Hold **BOOT**, tap **RST**, then release **BOOT**. The board enters the UART download mode.
3. Upload the sketch.
4. Press **RST** once to run the firmware.

The firmware never drives GPIO0 low, so this sequence keeps working after flashing. If the board boots straight into the menu, the upload tool simply resets it again - no harm done.

## Software Setup

### Arduino IDE

1. Install the ESP32 board package:
   - File → Preferences → Additional Board URLs: `https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json`
   - Tools → Board → Boards Manager → Search "esp32" → Install

2. Install required libraries:
   - **Adafruit SSD1306** (by Adafruit)
   - **Adafruit GFX Library** (by Adafruit)
   - **SmartRC-CC1101-Driver-Lib**: Download ZIP from https://github.com/LSatan/SmartRC-CC1101-Driver-Lib → Sketch → Include Library → Add .ZIP Library

3. Open `new_cc1101.ino`, select **ESP32 Dev Module**, upload.

### PlatformIO

`platformio.ini` already targets `esp32dev`, which matches the WROOM-32D on this board:

```ini
[env:esp32dev]
platform = espressif32
board = esp32dev
framework = arduino
lib_deps =
    adafruit/Adafruit SSD1306@^2.5.7
    adafruit/Adafruit GFX Library@^1.11.5
    https://github.com/LSatan/SmartRC-CC1101-Driver-Lib.git
    bblanchon/ArduinoJson@^6.21.3
```

```bash
pio run              # build
pio run -t upload    # flash (hold BOOT + tap RST if auto-reset fails)
pio device monitor   # serial console
```

## Usage

### Navigation

The board has one usable GPIO button, so all four menu actions are gestures on **BOOT**:

| Gesture | Action |
|---------|--------|
| Tap | DOWN |
| Double tap | UP |
| Triple tap | BACK |
| Hold ≥ 800 ms | SELECT |
| RST | Hardware reset (unchanged) |

Notes:
- A tap is resolved after 350 ms of idle time, so BACK (triple tap) lands roughly 2.1 s after the third press. This is expected.
- Holding BOOT at power-on still requests the ROM download mode; the firmware ignores that initial hold so it does not leak into the menu.
- RST is wired to the ESP32 EN pin and cannot be read by firmware. An optional hardware tap to read short RST presses is described under [Optional RST-as-SELECT mod](#optional-rst-as-select-mod).

### Help Overlay

The root menu ends with a **Help** entry. Selecting it draws an on-screen overlay with hints for the current menu state (BOOT gestures, UP/DN/value editing, HOLD to confirm/abort, etc.). From the Help overlay you can also see the quick reference:

- BOOT tap = DOWN, double tap = UP, triple tap = BACK, hold = SELECT
- RST = hardware reset, hold BOOT + RST at power-on = flash/download mode

Press **hold BOOT** (SELECT) or **triple-tap BOOT** (BACK) to return to the menu.

### Confirm Dialogs

Destructive actions ask for confirmation before starting:

- **Jam** start → "JAM START?" - **HOLD** = start jamming, **TRIPLE** = abort
- **Brute Force** start → "BRUTE FORCE START?" - **HOLD** = start brute force, **TRIPLE** = abort

### Serial Binary Frame Log

Received and transmitted frames are appended to the USB serial port as binary frames:

```
[byte 0] = frame type      (0 = RX, 1 = TX)
[byte 1] = payload length (1..64)
[bytes 2..] = payload
```

Capture with `pio device monitor` (115200 baud) or the Arduino serial monitor and parse the stream on the host side.

### Main Menu
The root menu is a carousel tuned for the two-colour panel (`Menu.png`): the
selected entry is always pinned inside the physically yellow top 16-row band,
drawn as a lit yellow bar with knocked-out black text. The next three entries
appear below it in blue on the black lower half.

- **DOWN (single BOOT tap)** moves the selection one entry down; the list
  scrolls underneath so the new selection sits in the yellow band.
- **UP (BOOT double tap)** moves one entry up.
- Both directions wrap: DOWN from **Help** returns to **RX / Sniffer**, UP from
  **RX / Sniffer** jumps to **Help**, so the list cycles continuously.

1. **RX / Sniffer** - Packet receiver, shows last frame + RSSI
2. **TX / Send** - Hex payload editor, send once
3. **Jam** - Continuous carrier on current frequency
4. **Scan** - Frequency sweep, shows strongest signal
5. **Record / Replay** - Capture frames to buffer, replay all or single
6. **Brute Force** - DIP-switch garage remote brute (symbol time + bit count)
7. **Settings** - All CC1101 parameters (freq, modulation, PA, sync, CRC, etc.)
8. **SD Card** - Save/load recordings to the SD card
9. **About** - Device info, uptime, free heap
10. **Help** - On-screen gesture reference / quick help

The default carrier frequency at boot is **315.00 MHz** (ASK/OOK); change it in
**Settings → Frequency** or by editing `DEFAULT_FREQ_MHZ` in `src/config.h`.

### Settings persistence

Every change confirmed in **Settings** is written to NVS as a versioned blob and
restored automatically at boot, so frequency, modulation, data rate and all other
CC1101 parameters survive a reset/power cycle. The serial log reports the source:

```
Radio config: restored from NVS | 433.92 MHz | mod 2 | 9.6 kBaud | 10 dBm
```

On first boot (or after a firmware change that alters the config layout) the
compiled defaults in `src/config.h` win, so the device always comes up on a known
frequency. The blob carries a magic + version header, so an incompatible stored
value is discarded rather than mis-applied.

### Per-mode state persistence

The last-used root menu position, scan band preset (315/433/868/915 MHz), and
brute-force parameters (symbol time, bit count) are saved to NVS and restored
at boot. This lets you power-cycle the device and immediately resume where you
left off.

### Reset to defaults

**Settings → Reset to defaults** opens a confirmation dialog (`RESET TO DEFAULTS?`)
- **HOLD (SELECT)** = yes: clears NVS, restores all CC1101 parameters to the
  compiled defaults in `config.h`, resets the scan band to 315 MHz, and returns
  the root menu selection to RX / Sniffer.
- **TRIPLE (BACK)** = no: cancels and returns to Settings.

### Live spectrum analyser (Scan mode)

Enter **Scan** from the root menu. The radio sweeps the current band preset
(315 / 433 / 868 / 915 MHz) in `SPECTRUM_BINS` steps, displaying a live bar graph:
- Solid bars = current RSSI at each frequency
- Thin caps on top = peak-hold (max RSSI seen this sweep)
- Yellow tick = strongest bin of the sweep
- Bottom line shows the peak frequency + RSSI
- **UP (double BOOT)** = next higher band preset
- **DOWN (single BOOT)** = next lower band preset
- Band presets wrap: 915 → 315, 315 → 915
- **TRIPLE (BACK)** = stop scan and return to root menu

### Symbol-timing analyser (after Raw Capture)

After **Raw Capture** stops (HOLD to stop), the pulse-width histogram is shown:
- Bars = pulse-width buckets (≈ 100 µs → 3 ms range)
- Outlined bucket = dominant short-pulse cluster → estimated 1T symbol period
- Top line: `1T~<us>  N=<pulses>` — estimated symbol time and valid pulse count
- Middle line: `min<us> max<us>` — observed pulse width range
- Bottom line: protocol decode result (PT2262, Manchester, NRZ, etc.) or `TRIPLE:back`
- **TRIPLE (BACK)** = return to root menu

## Recording & Replay

- **Record**: Captures received frames into circular buffer (2KB SRAM)
- **Replay**: Transmits recorded frames in sequence
- **Raw mode**: Bit-level capture/replay for unknown protocols
- **Save to NVS**: Persist recordings across reboots

## Troubleshooting

| Issue | Solution |
|-------|----------|
| Upload fails / board not detected | Hold BOOT, tap RST, release BOOT to force download mode; install the CH340 driver |
| "CC1101 NOT FOUND" | Check SPI wiring, 3.3 V power, and the CSN/GDO0/GDO2 pins in `config.h` |
| OLED stays blank | The panel is on-board, so check that I2C sees `0x3C`; verify GPIO21/22 are not repurposed in `config.h` |
| BOOT does nothing | Confirm GPIO0 is not held low externally; check for a stuck download-mode strap |
| Menu acts on boot | A BOOT press held through reset is ignored; release and tap normally afterwards |
| BACK feels slow | Triple-tap is intentional; a single tap must wait 350 ms to rule out a double tap |
| No signals received | Verify frequency/modulation match the target, connect the antenna |
| Jam not working | Ensure PA power is set appropriately, check regulations! |
| Serial binary frames garbled | Frame format is `[type][len][payload]` (0=RX, 1=TX); capture at 115200 baud on a binary-safe host tool |

## Hardware Build Notes

### Board
- The IdeaSpark board already provides the ESP32-WROOM-32D, SSD1306 OLED, CH340 USB-UART, BOOT/RST buttons, 3.3 V regulator and LiPo charger.
- There is no user LED on GPIO2, and the OLED does not use a reset GPIO (`OLED_RESET -1`).
- Power architecture: the board's 3.3 V regulator feeds the ESP32, the OLED and the CC1101, and the on-board JST LiPo connector provides the battery for portable use. Charging is handled by the board's charge controller while powered over USB - no external power-management circuitry is required or used by this firmware.

### CC1101 hookup
- Keep the six SPI/GDO leads short and route them away from the antenna.
- Decouple VCC with 100 nF + 10 µF close to the module.
- Never transmit without an antenna connected.

### Optional RST-as-SELECT mod
The stock RST button is tied to EN and cannot be read by firmware. If you want a dedicated SELECT button, cut the RST button's trace to EN, wire the button to a free GPIO (default `RST_SENSE_PIN = 25`), and connect that node to EN through ~1 MΩ, with ~1 µF from EN to GND. A short tap then dips EN only slightly (firmware reads it as SELECT), while a ~1 s hold discharges EN and performs a real reset. Enable it with `#define RST_SENSE_MODE 1` in `config.h`. Verify with a meter that a short tap does not reset the board before relying on it.

### 3D-printed enclosure
- Window for the 0.96" OLED, cutouts for USB-C/micro-USB (match your board revision) and the two side buttons.
- SMA bulkhead for the E07-M1101D-SMA, or a small internal antenna pocket for the spring version.
- Space for the on-board LiPo JST connector and its charging indication.
- Keep the antenna away from the hand and from the OLED ribbon area.

### Antenna options
- 433 MHz quarter-wave whip on the SMA connector (best for the stock 433 MHz module)
- SMA pigtail to an external rubber ducky
- Directional Yagi or log-periodic for range/direction finding

## Legal & Safety

**⚠️ IMPORTANT**: This tool is for authorized testing, education, and research only.
- Jamming, interference, and unauthorized transmission are illegal in most jurisdictions
- Only use on devices/frequencies you own or have explicit permission to test
- Respect local radio regulations (FCC, ETSI, etc.)
- The authors accept no liability for misuse

## Credits

- CC1101 driver: SmartRC-CC1101-Driver-Lib by Little_S@tan (LSatan)
- OLED driver: Adafruit SSD1306 / GFX libraries
- Original CLI tool: cc1101-tool by Adam Loboda

## License

MIT License - see LICENSE file.

## Next Steps / Roadmap

See [NEXT_FEATURES.md](NEXT_FEATURES.md) for planned enhancements:
- Wi-Fi/BLE remote control
- SD card logging
- Protocol decoders
- Waterfall display
- Hardware fuel gauge / battery status monitoring
- 3D-printable enclosure
