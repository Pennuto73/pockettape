# ESP32-C3 SuperMini: what we learned

A collection of the knowledge gained in the **RunCPM-ESP32C3** project (CP/M on the ESP32-C3
SuperMini, on the same base board as PocketTape), for reuse in other projects built on the same
hardware: **microSD, Wi-Fi, display and a shared SPI bus**. At the end, chapter 10 applies all this to
**PocketTape**, which had the same stability and speed problems that RunCPM had at the beginning,
and reports the results.

Terms used throughout the document:

- **verified on the board**: tested on the hardware, with logs or measurements;
- **verified on a PC**: automated tests or compilation, not on the board;
- **hypothesis**: still to be verified, with the test shown.

Full documentation in the RunCPM-ESP32C3 repository: `esp32c3/README.md` (usage and configuration)
and `esp32c3/OPEN_POINTS.md` (history of the tests, with measurements).

---

## Contents

1. [ESP32-C3 SuperMini board](#1-esp32-c3-supermini-board)
2. [Wi-Fi: connection and stability](#2-wi-fi-connection-and-stability)
3. [Wi-Fi: speed and memory](#3-wi-fi-speed-and-memory)
4. [microSD](#4-microsd)
5. [Shared SPI bus: SD + display](#5-shared-spi-bus-sd--display)
6. [Display](#6-display)
7. [Power and loads](#7-power-and-loads)
8. [Building: IDE, core, libraries](#8-building-ide-core-libraries)
9. [Method: how we found the problems](#9-method-how-we-found-the-problems)
10. [Applied to PocketTape](#10-applied-to-pockettape)

---

## 1. ESP32-C3 SuperMini board

### Pins with special functions

| GPIO | Peculiarity | In practice |
|---|---|---|
| 2 | strapping | nothing may hold it low at power-on (e.g. a pressed joystick button) |
| 8 | strapping + blue LED, active low | do not hold it low when entering download mode; a load also sees the LED and its resistor to 3V3 |
| 9 | strapping = BOOT button | as a display reset: **low pulse only, open-drain**, never drive it high |
| 20, 21 | UART0 RX/TX | usable only with **"USB CDC On Boot: Enabled"** (log on the native USB) |
| 0, 1, 2, 3, 4 | ADC1 | joystick and analog inputs go here; there is no ADC2 |
| 12-17 | internal flash | not usable |

- The inputs are **not 5 V tolerant**.
- In RunCPM two tasks read ADC1 with `analogRead()` (joystick in the display task, analog GPIO3 from
  the emulator) with no problems seen on the board; core 3.x uses the `adc_oneshot` driver.

### SuperMini modules differ from each other

- **Antenna**: many SuperMinis cannot **authenticate** at full power (see §2). *Verified on the board.*
- **Module "silent" on the network**: one module, with a static IP address, associated with the AP
  but did not answer ARP; with another module, same firmware and same SD card, it worked. The same
  module works with the SimpleWiFiServer example using **DHCP**. Never explained. If you need a fixed
  IP, prefer a DHCP reservation on the router to a static IP in the firmware.

### Boot strapping, reset log

Always log **the reason for the last reset** at boot (`esp_reset_reason()`): power on, brownout,
watchdog, panic. In RunCPM this immediately told "my" resets (button) apart from crashes and power
problems.

---

## 2. Wi-Fi: connection and stability

### 2.1 Transmit power: two values

| Phase | Power | Why |
|---|---|---|
| Connecting | **8.5 dBm** | at 19.5 dBm the SuperMini does not authenticate (`reason 2`, `AUTH_EXPIRE`) |
| Connected | **19.5 dBm** | at 8.5 dBm the AP loses packets: `MISSING_ACKS`, TCP pauses of seconds |

*Verified on the board* (OPEN_POINTS 12d, 12f, 12g). Test with increasing power after connecting, one
BENCH session per value: 11 dBm pauses of 0.6–1.4 s, 13 dBm up to 10 s, 15 dBm 1.9 s, **17 and 19.5 dBm
none**.

Details that matter:

- Set the low power **before and after** `WiFi.begin()`: the driver is already started (mode, scan)
  and `begin()` transmits right away.
- Raise it **on the connection event** (`ARDUINO_EVENT_WIFI_STA_GOT_IP` or `CONNECTED`).
- **On every reconnection** (including the driver's automatic one): low again before, high after.

```cpp
static void txLow()  { WiFi.setTxPower(WIFI_POWER_8_5dBm); }
static void txHigh() { WiFi.setTxPower(WIFI_POWER_19_5dBm); }

txLow();
WiFi.begin(ssid, pass, channel, bssid);   // bssid chosen from the scan, see 2.2
txLow();
// on the GOT_IP event:       WiFi.setSleep(false); txHigh();
// on the DISCONNECTED event: txLow();   (the driver may reconnect by itself)
```

### 2.2 Several access points with the same name: pick the strongest

The home network has **two APs with the same SSID**:

- `0C:72:74:D2:FE:91`, channel 6, about −60/−71 dBm (the good one);
- `7C:FF:4D:AD:D6:91`, channel 1 or 11, about −80/−88 dBm (far away).

By default `WiFi.begin(ssid, pass)` uses the **fast scan**: it stops at the **first AP found** with
that name, which can be the far one. It really happened: first attempt on the weak AP (`reason 2`,
RSSI −84), very slow telnet session. *Verified on the board* (12d, 12e).

Minimal fix, two lines **before** `WiFi.begin()`:

```cpp
WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);      // all channels
WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);  // the strongest
```

Full solution (RunCPM, `console_telnet.h`):

- scan before every attempt, filtered on the SSID;
- join the strongest BSSID (`WiFi.begin(ssid, pass, ch, bssid)`);
- an AP that fails is skipped for one minute, but the strong one is used again if the alternative is
  more than 10 dB weaker;
- roaming: if the average signal stays below −70 dBm, look in the background for an AP at least 8 dB
  stronger;
- in the log: BSSID, channel and RSSI of every AP at boot, and those of the chosen AP.

### 2.3 Other useful settings

- `WiFi.setSleep(false)` **after every connection**: modem sleep adds over 100 ms per packet.
- `WiFi.persistent(false)`: does not write the credentials to NVS at every `begin()`.
- TCP keepalive on long-lived connections (telnet), to detect dead connections: `SO_KEEPALIVE`,
  `TCP_KEEPIDLE 30`, `TCP_KEEPINTVL 10`, `TCP_KEEPCNT 3`.
- Log **the reason for every disconnection** (`WiFi.disconnectReasonName()`): `AUTH_EXPIRE` /
  reason 2 points to the power or the wrong AP, `MISSING_ACKS` to a power that is too low once
  connected.

### 2.4 Who calls what: one task for the network and the SD card

In RunCPM the HTTP server runs **in the same task** as the emulator, called from the console wait
points (`_kbhit`, `_getch`). This way SdFat is **never** called from two tasks at once: SdFat is
**not thread-safe**, and two simultaneous accesses are the classic cause of a corrupted FAT. The
telnet task (priority 2) does not touch the SD card.

---

## 3. Wi-Fi: speed and memory

### 3.1 Wi-Fi receive buffers: the core allows 32 (about 74 KB)

lwIP keeps every received packet in a buffer of about 2.3 KB **until the program reads it**: in the
Arduino core `CONFIG_LWIP_L2_TO_L3_COPY` is off. With 32 dynamic buffers, an incoming burst while the
program is slow to read (slow SD card, upload) takes about **74 KB of heap**.

- In RunCPM, during BBS calls, the free heap dropped to **132 bytes**, with 43 failed allocations of
  2312 bytes. *Verified on the board.*
- **Fix**: initialize Wi-Fi before the core does, with 16 buffers. With ESP-IDF 5.x a second
  `esp_wifi_init()` returns ESP_OK and keeps the first configuration. With 16 buffers the minimum went
  back up to **21,296 bytes** in the same call, at the same speed. *Verified on the board.*

```cpp
#include <esp_wifi.h>
#include <Network.h>
static void wifiRxBuffers(int n) {   // before any WiFi.mode/begin
#if ESP_IDF_VERSION < ESP_IDF_VERSION_VAL(6, 0, 0)
  if (WiFiGenericClass::useStaticBuffers() || !Network.begin()) return;
  wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
  cfg.static_tx_buf_num = 0;  cfg.dynamic_tx_buf_num = 32;
  cfg.tx_buf_type = 1;        cfg.cache_tx_buf_num = 4;
  cfg.static_rx_buf_num = 4;  cfg.dynamic_rx_buf_num = n;   // 16
  esp_wifi_init(&cfg);
#endif
}
```

- With ESP-IDF 6 (core 4.x) the second init is refused and the core's 32 buffers remain.
- It is also useful to log free heap, minimum and largest block (`ESP.getFreeHeap()`,
  `getMinFreeHeap()`, `getMaxAllocHeap()`) and failed allocations
  (`heap_caps_register_failed_alloc_callback`).

### 3.2 Full packets

- Telnet: output buffer as large as one TCP segment (**1436 bytes**), flushed at the latest after
  20 ms. A few large packets instead of one packet per line: less memory held in the stack when the
  network stalls.
- HTTP download in RunCPM: 512-byte blocks with `client.write()` and `setNoDelay(true)`; upload
  measured at about 50 KB/s. PocketTape measured its downloads **faster with Nagle on**
  (`setNoDelay(false)`): consistent, because that also produces full packets.

---

## 4. microSD

### 4.1 Library

**SdFat** (Bill Greiman 2.3.0, or "SdFat - Adafruit Fork" 2.3.103: both tested), **not** the core's
`SD` library.

- The Adafruit fork calls `sdError()` what the original SdFat calls `error()`. Code that works with
  both:

```cpp
template <class C> static auto sdErrorClear(C *c, int) -> decltype(c->sdError(0), void()) { c->sdError(0); }
template <class C> static auto sdErrorClear(C *c, long) -> decltype(c->error(0), void()) { c->error(0); }
// usage: sdErrorClear(SD.card(), 0);
```

- Configuration with a shared bus:
  `SdSpiConfig(CS, SHARED_SPI | USER_SPI_BEGIN, SD_SCK_MHZ(20))`, with `SPI.begin(sck, miso, mosi, cs)`
  called by us.
  - `SHARED_SPI`: SdFat releases the bus (CS high and `endTransaction`) after every operation, so the
    display can use it.
- 20 MHz: stable on the PCB. If errors appear, go down to 10 or 4 MHz.
- FAT16/FAT32. exFAT works only with `SdFs`/`SdExFat`; RunCPM uses FAT.

### 4.2 CRC: without it, errors on the wires become wrong data

In SPI mode SdFat has **CRC off** by default (`USE_SD_CRC 0`). A disturbed bit on the wires (20 MHz,
breadboard, shared bus) goes through without an error. If the wrong bit is in the **address** of a
write command, the card writes a sector **in the wrong place**: broken cluster chains, or a file that
was only ever read gets corrupted. In RunCPM this happened to `D.COM`.

- **Enabling it**: a `build_opt.h` file in the sketch folder, next to the `.ino`, with one line:
  `-DUSE_SD_CRC=2`.
  - The ESP32 core passes it to **all** the compiled files, libraries included (a `#define` in the
    sketch would not be enough: the library is compiled separately).
  - It works with Arduino IDE 1.8.13 and with arduino-cli; the IDE shows it as an extra tab.
  - **After changing it, force a full rebuild**: the IDE does not track `build_opt.h` as a
    dependency and keeps the SdFat objects compiled with the old value (found in PocketTape, §10.3).
- **Check that it is really on**: the ELF must contain the library table:
  `riscv32-esp-elf-nm -C sketch.ino.elf | grep crctab`
- **Cost**: one CRC per sector, a fraction of the transfer time (estimated, not measured).
- **Error log**: SdFat keeps the last error code until it is cleared. Read it often, log it with its
  text (`printSdErrorText`) and clear it.

| Code | Meaning | Typical cause |
|---|---|---|
| `0x01` (CMD0), data `0xFF` | the card does not answer at all, MISO always high | **contacts, faulty microSD→SD adapter** (real case), card without SPI |
| `0x1A` | Read CRC error | wires, speed, bus noise |
| `0x21` | Write data not accepted (also a write CRC error) | same |
| `0x13` (CMD59), data `0x05` | the card refuses CRC | old cards: the 2 GB SD1 card used in PocketTape (§10.3) |

An `0x01` error depends neither on the format nor on the files: CMD0 is sent at 400 kHz, before any
read.

### 4.3 Speed: do not open and close a file for every small write

Every `close()` writes the data sector, the directory entry and the FAT.

- The original RunCPM opened and closed the file for every 128-byte CP/M record: **0.75 KB/s
  writing**, slower than a floppy.
- With a cache of the last two open files, closed after 1 s without access or before any other file
  operation (directory, delete, rename, HTTP): **100 KB/s writing** (130 times faster), **234 KB/s
  reading**. *Verified on the board* (OPEN_POINTS 12j, BENCH).
- The price: cutting power within that second can lose the last data. That is why a "safe close"
  command or moment is needed (in RunCPM: `EXIT` closes everything and says so).

### 4.4 Power loss and integrity

- **Configuration files and uploads**: write to a temporary file, then delete the original and
  rename. If power fails halfway, the pending rename is completed at boot. The original is never left
  half-written.
- **Broken chains found by fsck**: with CRC on, if no error appears the cause is a power cut or a
  reset during a write (crash, brownout). If CRC errors do appear, the problem is electrical.
- `fsck.vfat -n -v` to check without changing anything; `f3write`/`f3read` for the health and the
  real capacity of the card.
- When removing the card from the PC: unmount it (`umount`, "Eject").
- The socket's card-detect is not connected on the PCB: hot removal cannot be detected, remove the
  card only with the firmware stopped.
- **Counting free space** (`freeClusterCount()`) reads the whole FAT: about 180 ms on a 2 GB FAT16
  card. Do it only after writes and deletes, not in the user interface (found in PocketTape, §10.3).

---

## 5. Shared SPI bus: SD + display

- **Mutex**: Arduino-ESP32's `SPI.beginTransaction()` takes a mutex, released by `endTransaction()`.
  If the SD card (SdFat `SHARED_SPI`) and the display (U8g2 HW SPI or a custom driver) drive CS low
  **inside** the transaction, the transfers never mix, even from different tasks.
  - Rule: `beginTransaction` → CS low → data → CS high → `endTransaction`.
- **At boot**, before initializing the SD card, the display CS must be set **high**, presetting the
  level before making it an output (`gpio_set_level(pin, 1)` and then `pinMode(OUTPUT)`), so there is
  no low pulse. Otherwise the display interprets the SD traffic as commands.
- **Display without CS** (ST7789 GMT130, 7 pins):
  - its clock must **not** be the SD clock;
  - the firmware routes the SPI clock to a dedicated pin (GPIO20) **only during the display
    transactions**, with `pinMatrixOutDetach(SCK)` / `pinMatrixOutAttach(GPIO20, FSPICLK_OUT_IDX)`,
    and puts it back on GPIO4 at the end;
  - idle level high (mode 3).
  - *Verified on the board*, also on the PCB with an adapter from the Nokia socket.
- **Without a display** no display pin is touched: they stay as after reset.
- **Display task** at priority 1, like the emulator. The emulator writes the virtual screen and the
  display task copies it, under a short spinlock.

---

## 6. Display

One type per build, chosen in a user file (`my_display.h`) that no update overwrites; the board file
includes it with `__has_include`. The saved settings (rotation, contrast, colors) are **per display
type** in `config.ini` (`st7789.rotation = 90`, `nokia.contrast = 60`): the same SD card works in
boards with different displays.

| Type | Controller | Connection | Notes |
|---|---|---|---|
| Nokia 5110 84×48 | PCD8544 | 8-pin socket: VCC GND SCE RST D/C DN SCLK LED | 4 MHz |
| 128×64 | ST7565 | like the Nokia | |
| OLED 128×64 I2C | SSD1306 / SH1106 | SDA 20, SCL 21 | address 0x78/0x7A (8-bit) |
| 240×240 1.3" | ST7789 (GMT130) | GND VCC SCL SDA RES DC BLK, **no CS** | SCL on GPIO20, GPIO4 not connected; 27 MHz (default), 40 to be tried with short wires |
| 128×128 1.44" | ST7735S | the same 8 pins as the Nokia, same order | 15 MHz (rated; 20-27 often works) |
| 128×128 1.44" | ILI9163C | identical to the ST7735 | if you see **only vertical bands** it is the other one of the two; Y offset 0/32 depending on the module |

- **Nokia socket → GMT130 ST7789 adapter**: socket 1→GMT 2 (VCC), 2→1 (GND), 3→3 (SCL), 4→5 (RES),
  5→6 (DC), 6→4 (SDA), **7 free**, 8→7 (BLK).
- **Joystick** (KY-023 at 3V3, ADC1): calibrate the center at boot, without touching it. With screen
  rotation the joystick fixed on the PCB does **not** rotate: only the on-screen controls must be
  rotated, not the axes.
- **Without any display** the firmware compiles "headless": no joystick and the display pins are free.

---

## 7. Power and loads

- The SuperMini 3V3 comes from a **small regulator** that also feeds the ESP32 (Wi-Fi peaks of about
  300 mA) and the SD card (write peaks).
  - Pulsed loads (a speaker) are better on **5V**.
  - On 3V3: **220–470 µF electrolytic + 100 nF** close to the load, then check the log for brownout
    resets and SD errors.
- **Recommended capacitors**: 10 µF + 100 nF on 3V3 close to the SD socket.
- **8 Ω speaker with a BC337**:
  - base 470 Ω–1 kΩ, plus **10 kΩ base→GND**, which keeps it off at boot and while flashing;
  - 1N4148 across the speaker;
  - **no series capacitor** in this circuit: without a discharge path it would stay charged;
  - series resistor, at 3V3: 68 Ω ≈ 41 mA, 33 Ω ≈ 76 mA, 15 Ω ≈ 135 mA (+10 dB). Calculated values.
- **Constant output = DC** through the speaker: a software protection fades to zero a strong level
  that has been steady for 50 ms.
- A wiring mistake that really happened: SD VCC connected to GND. After a mistake like that, test the
  card and the module separately.

---

## 8. Building: IDE, core, libraries

- **Arduino IDE 1.8.13 or 2.x** (or arduino-cli), board "Nologo ESP32C3 Super Mini":
  - **USB CDC On Boot: Enabled**: GPIO20/21 free, log on USB;
  - **Partition Scheme: Huge APP** (3 MB): a firmware with Wi-Fi + web + display goes past 1.2 MB.
    (PocketTape uses its own `partitions.csv` in the sketch folder.)
- **Cores** tested: 3.3.12 (ESP-IDF 5.5) and 4.0.0 (ESP-IDF 6.1). Differences found:
  - double `esp_wifi_init`: only with IDF 5.x (§3.1);
  - `LEDC_LL_GET_HW()` takes 0 arguments in 3.3.12 and 1 in 4.0.0: use `&LEDC` directly;
  - `gptimer` callback: `bool cb(gptimer_handle_t, const gptimer_alarm_event_data_t*, void*)`.
- **`build_opt.h`** in the sketch folder: flags for all the units, libraries included (§4.2).
- **All the `.cpp` files in the sketch folder** are compiled by the IDE: PC-only files must be wrapped
  in `#ifndef ARDUINO`.
- **Check the binary**: the strings (`strings sketch.bin | grep ...`) tell which configuration really
  went in. That is how we found a `#define` included too late (after the block that used it).

---

## 9. Method: how we found the problems

- **No guessing**: every hypothesis comes with the test that confirms or rules it out.
- **Bisection** on the "board unreachable" problem:
  1. same binary, only the difference to rule out;
  2. SD cards swapped;
  3. flash fully erased;
  4. module replaced → it works;
  5. old module with the basic example → it works.
  Conclusion: the module with that network, not the firmware.
- **Always-on logs** (they cost little):
  - reset reason and summary of the last crash (coredump partition);
  - free / minimum heap, largest block, failed allocations;
  - for Wi-Fi: AP, channel, RSSI, power, reason of every disconnection;
  - for TCP: pauses over 200 ms, the longest one, bytes waiting;
  - for the SD card: card errors with their text and a counter, and "CRC on" at boot.
- **Tests on a PC** for the pure logic (parsers, protocols, audio emulators), with `_core.h` files
  free of Arduino code and a `_port.h` for the hardware. They found many bugs before flashing.

---

## 10. Applied to PocketTape

Chapter 10 started as an analysis of the PocketTape code (commit `5c4035a`) in the light of the
previous chapters, with proposals in order of likely effect. All of them were then applied together
and tested on the board (PC-1261, PC-E500, TI-74). For each point: the starting situation, what was
changed, and what was measured.

### 10.1 Speed changing "from one day to the next": the wrong AP

**Before**: `config.h` noted downloads from **6 to 346 KB/s on different days**, same file and same
position. `wifiSetup()` called `WiFi.begin(WIFI_STA_SSID, WIFI_STA_PASS)` without a BSSID or scan
method, so with the fast scan, which stops at the first AP found. The home network has two APs, one
at about −65 dBm and one at about −85 dBm (§2.2).

**Changed**: before every attempt the firmware scans, logs every AP with the configured name and
joins the strongest one with `WiFi.begin(ssid, pass, ch, bssid)`; all-channel scan and sorting by
signal are also set for the driver's automatic reconnection. `WiFi.persistent(false)`.

**Measured**: at every boot the scan finds both APs (channel 6 at −59/−71 dBm, channel 11 at
−80/−88 dBm) and the firmware joins the channel 6 one. Download 7.5 MB at **249 KB/s**, compared with
107–169 KB/s at the same power before. Some pauses remain (5 over 300 ms in a 31 s download, not
caused by the SD card: reading took 5.5 s in total).

### 10.2 Power while connecting

**Before**: `wifiApplyTxPower()` (19.5 dBm) right after `WiFi.begin()`, so authentication at full
power.

**Changed**: 8.5 dBm before and after `begin()`, 19.5 dBm on GOT_IP, 8.5 dBm again on every
disconnection (§2.1). The log shows the actual power of every attempt.

**Measured**: the power during the connection is really 8.5 dBm, and 19.5 dBm once connected. In five
logged boots, three connected at the first attempt; in the other two the first attempt failed
(once `4WAY_HANDSHAKE_TIMEOUT`, once `AUTH_EXPIRE` followed by `AUTH_FAIL`), connecting at the second
and third attempt. The low power
reduced the problem but did not remove it; more boots are needed to say more.

### 10.3 SD writes "unreliable with Wi-Fi on"

**Before**: the code worked around the problem in two ways: writing one sector at a time (a
multi-sector bug in the core's `sd_diskio`) and uploads through LittleFS, copied to the SD card with
Wi-Fi off (maximum about 2.4 MB).

**Changed**: SdFat (`SdFat32`, `SHARED_SPI | USER_SPI_BEGIN`, 20 MHz), card errors logged with their
text and a counter (also in the web page status), uploads written straight to the SD card with Wi-Fi
on; the single-sector workaround and the LittleFS staging were removed.

**Measured**:
- the card in use (SD1, 2 GB, FAT16) **refuses CRC**: with `-DUSE_SD_CRC=2` initialization fails with
  error `0x13` (CMD59), data `0x05`. CRC is now selectable in `build_opt.h` and off (`=0`);
- after changing `build_opt.h` from 2 to 0 the error remained: the IDE had reused the SdFat library
  compiled with CRC on. A full rebuild (changing *Core Debug Level*) fixed it, and the firmware now
  recognizes and reports this case;
- upload of 7.5 MB in 45 s (**165 KB/s**) with Wi-Fi on, **0 SD errors**, size checked; REC and PLAY
  work with SdFat; files uploaded this way play back correctly on the pocket;
- side effect found and fixed: SdFat computes free space by reading the whole FAT (about 180 ms on
  this card), and it was done at every page change with the joystick. It is now computed only after
  writes and deletes.

`SD_SOFT_EDGES` was left at 1: with no errors, there was nothing to compare.

### 10.4 Nokia display: CS outside the transaction

**Before**: in `lcd.cpp` both `command()` and `flush()` drove SCE low **before**
`SPI.beginTransaction()` and high **after** `endTransaction()` (the original analysis said `flush`
was already correct: it was not).

**Changed**: SCE and D/C change only inside the transaction, in both functions; at boot SCE is
preset high before becoming an output (§5). No visible change, as expected: everything runs in
`loop()`, so this is protection for the future.

### 10.5 Memory during uploads

**Changed**: `wifiRxBuffers(16)` before any `WiFi.mode()` (core 3.x); the log reports the minimum
heap at the end of every upload and download.

**Measured**: minimum free heap 75 KB during a 7.5 MB upload and download: plenty of margin.

### 10.6 Diagnostics added

- at boot: reason for the last reset;
- at every connection attempt: chosen AP, channel, signal, actual power;
- when connected: IP, AP, channel, signal, power, free heap;
- at the end of downloads/uploads: AP, channel, signal, minimum heap, SD error count;
- with SdFat: CRC on/off and SD card type at boot, card errors with their text and a counter.

### 10.7 Things PocketTape already did well

- `setSleep(false)` after the connection and when starting the access point.
- Non-blocking download (`MSG_DONTWAIT`) with Nagle on: full packets, measured faster.
- Disconnection reasons in the log.
- Retrying the home network every 2 minutes from the fallback access point, without disturbing
  whoever is connected.
- A 64 KB ring buffer between the tape timing and the SD card.
