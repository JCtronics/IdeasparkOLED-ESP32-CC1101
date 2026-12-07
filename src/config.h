#ifndef CONFIG_H
#define CONFIG_H

// ============================================================================
// Target board: IdeaSpark ESP32 OLED
//   MCU      : ESP32-WROOM-32D (4 MB flash, 3.3 V logic)
//   Display  : integrated 0.96" SSD1306 128x64 OLED, I2C address 0x3C
//              (SDA = GPIO21, SCL = GPIO22, no dedicated reset line)
//   Buttons  : on-board BOOT (GPIO0) and RST (EN)
//   USB      : CH340 USB-UART
//   Power    : 3.3 V regulator, JST LiPo connector with on-board charger
// ============================================================================

// CC1101 SPI pins (VSPI). The user moved the CS line to GPIO5 and the
// optional SD card CS to GPIO4 for this build; both are ESP32 strapping
// pins, so keep an eye on boot reliability (see README).
#define CC1101_SCK  18
#define CC1101_MISO 19
#define CC1101_MOSI 23
#define CC1101_SS   5
#define CC1101_GDO0 32   // bit-banged data line for raw TX/RX
#define CC1101_GDO2 33

// SSD1306 I2C pins (wired on the IdeaSpark board itself)
#define OLED_SDA 21
#define OLED_SCL 22
#define OLED_ADDR 0x3C
#define OLED_WIDTH 128
#define OLED_HEIGHT 64
#define OLED_RESET -1   // no dedicated reset pin on this module

// On-board buttons (active-low, external 10k pull-ups fitted on the board)
#define BOOT_BTN_PIN 0
#define BTN_DEBOUNCE_MS 30
#define BTN_CLICK_WINDOW_MS 350   // idle time after release before clicks resolve
#define BTN_LONG_PRESS_MS 800     // hold BOOT = SELECT / confirm

// Optional hardware mod: tap the RST button to a GPIO so a short press can be
// read as SELECT while a long hold still resets the chip (see README).
// 0 = stock board (RST is EN only; SELECT = hold BOOT)
#define RST_SENSE_MODE 0
#define RST_SENSE_PIN 25
#define RST_SHORT_MAX_MS 400

// Optional add-on: three external navigation buttons, disabled by default
#define EXTRA_BUTTONS 0
#define EXT_BTN_UP 13
#define EXT_BTN_DOWN 14
#define EXT_BTN_SELECT 16

// Radio defaults
#define DEFAULT_FREQ_MHZ 315.00
#define DEFAULT_MODULATION 2      // 0=2-FSK, 1=GFSK, 2=ASK/OOK, 3=4-FSK, 4=MSK
#define DEFAULT_DEVIATION 47.60
#define DEFAULT_CHANNEL 0
#define DEFAULT_CHSP 199.95
#define DEFAULT_RXBW 812.50
#define DEFAULT_DRATE 9.6
#define DEFAULT_PA 10
#define DEFAULT_SYNC_MODE 2
#define DEFAULT_SYNC_WORD_H 211
#define DEFAULT_SYNC_WORD_L 145
#define DEFAULT_ADDR_CHK 0
#define DEFAULT_ADDR 0
#define DEFAULT_WHITE_DATA 0
#define DEFAULT_PKT_FORMAT 0
#define DEFAULT_LENGTH_CONFIG 1
#define DEFAULT_PACKET_LENGTH 0
#define DEFAULT_CRC 0
#define DEFAULT_CRC_AF 0
#define DEFAULT_DC_FILTER 0
#define DEFAULT_MANCHESTER 0
#define DEFAULT_FEC 0
#define DEFAULT_PRE 0
#define DEFAULT_PQT 0
#define DEFAULT_APPEND_STATUS 0

// Recording buffer size (SRAM)
#define RECORD_BUFFER_SIZE 2048

// Display refresh
#define STATUS_BAR_REFRESH_MS 500
#define MENU_REDRAW_ON_CHANGE true

// NVS namespace
#define NVS_NAMESPACE "cc1101"
#define NVS_KEY_RECORDING "recbuf"
#define NVS_KEY_RECORDING_LEN "reclen"

// SD card (SPI, shared VSPI pins possible)
#define SD_CS_PIN 4
#define SD_MOSI_PIN 23
#define SD_MISO_PIN 19
#define SD_SCK_PIN 18

// Wear-leveling / batch write
#define NVS_WRITE_COUNTER_KEY "wrcount"
#define NVS_BATCH_THRESHOLD 8   // frames before forced NVS flush
#define SD_WRITE_INTERVAL_MS 500 // throttle SD writes

// Raw timing capture (for real protocol decoding)
#define RAW_TIMING_BUFFER_SIZE 512
#define RAW_CAPTURE_TIMEOUT_MS 200

// Waterfall / spectrum history (RSSI samples per frequency column)
#define WATERFALL_COLS 64
#define WATERFALL_HISTORY 32

// Live spectrum analyser used by Scan mode. One RSSI sample per bin, so a sweep
// is SPECTRUM_BINS radio steps wide.
#define SPECTRUM_BINS 64

// Symbol-timing analyser: pulse-width histogram buckets.
#define TIMING_HIST_BUCKETS 12

// Protocol decoder
#define DECODER_BUFFER_SIZE 256
#define PT2262_SYMBOL_US 500

#endif