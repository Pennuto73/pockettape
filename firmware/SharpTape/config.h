// ============================================================================
//  PocketTape - configuration
//  Digital cassette recorder for Sharp (11-pin connector) and TI-74 pocket computers
//  Board: ESP32-C3 (Super Mini / C3 Mini)
// ============================================================================
#pragma once

// ---------------------------------------------------------------------------
// Pins (ESP32-C3 GPIO numbers)
// ---------------------------------------------------------------------------
// Tape signals (NEVER direct: use the tape interface board, see hardware/WIRING.md)
#define PIN_TAPE_IN     3    // <- tape board IN  (Sharp pin 7 MT OUT / TI-74 pin 6 D3)
#define PIN_TAPE_OUT    10   // -> tape board OUT (Sharp pin 6 XIN    / TI-74 pin 3 D0)
#define TAPE_OUT_INVERTED 1  // 1 = NPN open-collector output (shared board); 0 = direct connection

// microSD card (SPI), SdFat library (Library Manager: "SdFat" by Bill Greiman).
// Optional transfer CRC, in build_opt.h: -DUSE_SD_CRC=0 off, -DUSE_SD_CRC=2 on
// (the boot log then says "CRC on"). The 2 GB SDSC card in use refuses it (error 0x13, CMD59).
// build_opt.h accepts no comments: it only contains the option. After changing it, rebuild
// everything (e.g. change "Core Debug Level"): the IDE does not rebuild SdFat by itself.
#define PIN_SD_SCK      4
#define PIN_SD_MISO     5
#define PIN_SD_MOSI     6
#define PIN_SD_CS       7
#define SD_SPI_HZ       20000000
//#define SD_SPI_HZ       10000000   
//#define SD_SPI_HZ       4000000
#define SD_BOOT_LONG_TEST 0
#define SD_SOFT_EDGES   1        // 1 = slow edges on SCK/MOSI/CS; with CRC errors try 0 (or 10 MHz)

// Optional buttons (to GND, internal pull-up). -1 to disable.
// Disabled: the commands come from the joystick (see below).
#define PIN_BTN_PLAY    -1   // PLAY / STOP   (was GPIO0)
#define PIN_BTN_REC     -1   // REC  / STOP   (was GPIO1)

// Status LED (on the Super Mini: the blue LED on GPIO8, active low). -1 = none
#define PIN_LED         8
#define LED_ACTIVE_LOW  true

// UP/DOWN buttons to scroll the files (to GND). Do not hold them at power-on.
#define PIN_BTN_UP      -1   // (was GPIO9)
#define PIN_BTN_DOWN    -1   // (was GPIO2)

// PS2-style analog joystick: power it from 3V (NOT 5V). Do not touch it at power-on:
// at boot the firmware measures its rest position.
#define JOY_ENABLED     1
#define PIN_JOY_X       1    // VRx: left/right = REC / HOME / PLAY screens
#define PIN_JOY_Y       0    // VRy: up / down in the list
#define PIN_JOY_SW      2    // press = OK / PLAY / STOP
#define JOY_INVERT_X    1    // 1 if left and right are swapped
#define JOY_INVERT_Y    0    // 1 if up and down are swapped

// Nokia 5110 display (PCD8544): shares SCK (GPIO4) and MOSI (GPIO6) with the SD card.
// PIN_LCD_SCE -1 = no display. GPIO20/21 need "USB CDC On Boot: Enabled".
#define PIN_LCD_SCE     20
#define PIN_LCD_DC      21
#define PIN_LCD_RST     9        // reset at every boot; pin shared with the BOOT button (open-drain)
#define LCD_SPI_HZ      4000000
#define DEFAULT_LCD_CONTRAST 55  // 0..127, adjustable from the web page
#define LCD_ROTATE_180  0        // 1 = display mounted upside down (image rotated 180 degrees)

// ---------------------------------------------------------------------------
// Wi-Fi
// ---------------------------------------------------------------------------
// Name, password and address of the home network are in wifi_network.h (template:
// wifi_network.example.h; an older wifi_rete.h is also accepted). Without it the ESP32 creates
// its own access point: connect to AP_SSID and open http://192.168.4.1
#define AP_SSID         "PocketTape"
#define AP_PASS         "sharp1261"      // at least 8 characters
#define MDNS_NAME       "pockettape"     // http://pockettape.local
// Wi-Fi transmit power in two steps (see docs/ESP32C3_LESSONS.md):
// - low while connecting: at full power the SuperMini often fails to authenticate
//   (reason 2, AUTH_EXPIRE);
// - high once connected: lower, the AP loses packets (MISSING_ACKS, TCP pauses).
// Values: WIFI_POWER_19_5dBm, 17dBm, 15dBm, 13dBm, 11dBm, 8_5dBm
#define WIFI_TX_POWER          WIFI_POWER_19_5dBm   // once connected (and fallback access point)
#define WIFI_TX_POWER_CONNECT  WIFI_POWER_8_5dBm    // while connecting
#define WIFI_RX_BUFFERS 16      // Wi-Fi receive buffers (core: 32); 0 = core default
#define WIFI_NO_11N     0       // 1 = 802.11b/g only (test against data stream stalls)

// ---------------------------------------------------------------------------
// Tape
// ---------------------------------------------------------------------------
#define REC_SAMPLE_RATE     44100   // Hz, 8-bit mono WAV files
#define REC_SILENCE_STOP_S  5       // stop after N s with the line steady at its idle level
#define REC_HOLD_STOP_S     60      // safety stop after N s with the line steady away from idle (TI-74)
#define REC_MIN_EDGES       100     // the silence stop applies only after N edges (PC-E500: isolated first pulse)
#define REC_PREROLL_MS      300     // silence put at the start of the file
#define REC_ARM_TIMEOUT_S   180     // cancel if no signal arrives within N s
#define PLAY_MAX_RATE       50000   // maximum sample rate of playable WAVs
#define WAV_LEVEL_LOW       0x40    // PCM values written to the WAV
#define WAV_LEVEL_HIGH      0xC0
#define SLICER_HYSTERESIS   3000    // hysteresis (16-bit scale) for "analog" WAVs

// Defaults of the settings that can be changed from the web page
#define DEFAULT_WIFI_OFF_DURING_TAPE  false   // true = Wi-Fi off during PLAY/REC (less jitter)
#define DEFAULT_INVERT_IN             false
#define DEFAULT_INVERT_OUT            false
