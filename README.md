# PocketTape

![PocketTape connected to a Sharp PC-E500](docs/images/pockettape-pc-e500.jpg)

A **digital cassette recorder** for pocket computers, based on the **ESP32-C3 Super Mini**:
- **Sharp** pockets with the 11-pin connector (PC-1260/1261, PC-E500 and family);
- **TI-74 BASICALC**, through its DOCK-BUS connector.

It runs on a generic **ESP32-C3 Super Mini board** with display, joystick, SD reader and a small
prototyping area (EasyEDA project on OSHWLab: https://oshwlab.com/paolo.iocco/project_hsazzzwu). The tape
interface (input clamp and output transistor) is built on the prototyping area, and two cables
connect it to the pockets, one per pocket type (see [`hardware/WIRING.md`](hardware/WIRING.md)).

- **REC**: give the save command on the pocket (`CSAVE`, `SAVE "CAS:..."`, `SAVE "1...."`) and the
  signal is stored as a WAV file on a microSD card.
- **PLAY**: pick a WAV, give the load command on the pocket and the file is "played" into it.
- **Web page** (from a phone or a PC): upload, download, rename and delete the files on the SD card,
  and control REC, PLAY and STOP.
- **Nokia 5110 display and joystick** for using it without a phone.

The files are standard WAVs, so they work with the Sharp program archives on the net, with
emulators and with **PocketTools** (`bin2wav` / `wav2bin`) to convert to and from BASIC on a PC.

Tested on real hardware (PCB) with the PC-1261, the PC-E500 and the TI-74: recording, playback,
upload and download.

## Photos

The three pockets it has been tested with:

| Sharp PC-1260 | TI-74 |
|---|---|
| ![PocketTape connected to a Sharp PC-1260](docs/images/pockettape-pc-1260.jpg) | ![PocketTape connected to a TI-74](docs/images/pockettape-ti-74.jpg) |
| 11-pin connector cable | DOCK-BUS cable (this TI-74 is a German-branded edition) |

The board, with the home screen: IP address, number of WAV files, free space, Wi-Fi signal and the
`<REC` / `PLAY>` hints for the joystick:

![The board: ESP32-C3 Super Mini, tape interface on the prototyping area, display, joystick and SD card](docs/images/pockettape-board-on.jpg)

*Top left the ESP32-C3 Super Mini, next to it the tape interface built on the prototyping area
(resistors, diode, NPN transistor) with the cable; below, the Nokia 5110 display with the SD card
reader underneath, and the joystick.*

The two connector boxes, one per cable:

| Sharp (11-pin), here on the PC-E500 | TI-74 (DOCK-BUS) |
|---|---|
| ![The Sharp connector box on the PC-E500](docs/images/connector-sharp.jpg) | ![The TI-74 connector box](docs/images/connector-ti-74.jpg) |

![Side view: a connector box and the board](docs/images/pockettape-side.jpg)

*Side view: on the right the board, with the display mounted above the SD card reader.*

## How it works

```
 Pocket ── data out ──► [tape board: diode + pull-up] ──► GPIO3 ──► sampled at 44.1 kHz ──► WAV on SD
 Pocket ◄── data in ─── [tape board: NPN transistor]  ◄── GPIO10 ◄── played at the WAV rate ◄── WAV on SD
```

On these connectors the tape signals are already **digital**: no audio, no volume to adjust.
A hardware timer reads or writes the pin at a fixed rate, and a 64 KB ring buffer decouples the
timing from the SD card writes.

The device **does not decode** the tape format: it records and plays back the waveform as it is.
That is why it works with any model and format (PC-1261, PC-E500, TI-74, ...) without changes.

## Repository layout

```
firmware/PocketTape/        Arduino sketch for the ESP32-C3
  config.h                 pins, Wi-Fi, parameters  <-- customize
  wifi_network.example.h   template for your home network (copy to wifi_network.h)
  app.cpp                  main logic, web server, SD card
  tape.cpp/.h              timer and ring buffer for sampling and playback
  wav.h                    WAV reading/writing (also tested on a PC)
  webpage.h                web page
  lcd.cpp/.h               Nokia 5110 (PCD8544) display driver
  font5x7.h                display font
  partitions.csv           flash partition table
  build_opt.h              SD CRC option: -DUSE_SD_CRC=0 off, =2 on (only if the card accepts it)
hardware/WIRING.md         wiring, pinouts, parts list, cables
hardware/easyeda/          complete PocketTape wiring in native EasyEDA Standard format
hardware/kicad/            the same schematic for KiCad, and as a PDF
hardware/tape-interface/   illustrated schematic of the tape interface board (PDF, PNG, SVG)
hardware/pinout/           ESP32-C3, SD, display and joystick pinout (PDF, PNG, text)
tools/analyze_wav.py       analysis of a recorded WAV (on a PC)
tools/gen_*.py             regenerate the schematics (EasyEDA, KiCad, tape board)
test/test_wav.cpp          test of the WAV code (on a PC)
docs/ESP32C3_LESSONS.md    what we learned about SD, Wi-Fi and display on this board,
                           and how it was applied here (chapter 10)
docs/images/               photos
```

## Schematics

- **Base board (PCB)**: the generic ESP32-C3 Super Mini board with display, joystick, SD reader and
  a prototyping area, designed in EasyEDA: https://oshwlab.com/paolo.iocco/project_hsazzzwu.
  The tape interface is not on that PCB: it is built on its prototyping area.
- **Complete PocketTape wiring**, tape interface and cables included, in EasyEDA format:
  [`hardware/easyeda/pockettape-easyeda.json`](hardware/easyeda/) (EasyEDA Standard,
  *File → Open → EasyEDA...*). The same circuit is available for KiCad and as a PDF in
  [`hardware/kicad/`](hardware/kicad/).
- **Tape interface** alone, as an illustrated diagram:
  [`hardware/tape-interface/`](hardware/tape-interface/tape-interface.png).

The PocketTape schematics are generated by the scripts in `tools/` from the same data, and their nets
were checked against the pins in `config.h`.

## Building and flashing

1. Arduino IDE 2.x → *Boards Manager* → install **esp32 by Espressif** (version 3.x; tested with
   3.3.12). *Library Manager* → install **SdFat** by Bill Greiman (2.3.0; "SdFat - Adafruit Fork"
   also works).
2. Board: **Nologo ESP32C3 Super Mini** (or *ESP32C3 Dev Module*), with
   *USB CDC On Boot: Enabled*: GPIO20 and GPIO21 drive the display, and the serial log goes to the
   native USB port.
3. Copy `wifi_network.example.h` to `wifi_network.h` and enter your network (see *Usage*).
   `wifi_network.h` is not part of the repository (it is in `.gitignore`), so your password stays on
   your PC. A file with the older name `wifi_rete.h` is still accepted.
4. Open `firmware/PocketTape/PocketTape.ino`, check `config.h` and upload.

Notes:
- `partitions.csv` in the sketch folder is used automatically: do not move or rename it.
- **SD card CRC** is chosen in `build_opt.h`: `-DUSE_SD_CRC=0` off, `-DUSE_SD_CRC=2` on (the boot log
  then says "CRC on"). Some cards refuse it (error 0x13, CMD59: the old 2 GB SD card in use is
  one of them). The file has no comments: it only contains the option.
- **After changing `build_opt.h`, force a full rebuild** (for example change *Core Debug Level* in
  the *Tools* menu, compile, and change it back): the IDE does not rebuild the SdFat library on its
  own, and keeps using the copy compiled with the old option. If that happens, the boot log says so.

With arduino-cli:

```bash
arduino-cli compile --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc firmware/PocketTape
```

## Usage

1. Format the microSD card as **FAT16 or FAT32** (exFAT is not supported) and insert it.
2. Power up from USB.
   - With `WIFI_STA_SSID` set in `wifi_network.h`, the ESP32 joins your home network. The address
     assigned by the router appears on the display and on the serial monitor (115200 baud); you can
     also open http://pockettape.local. For a fixed address set `WIFI_STATIC_IP` (e.g.
     `"192.168.2.50"`) and check `WIFI_GATEWAY` / `WIFI_DNS` (usually the router address).
   - If the home network does not answer within 30 s (3 attempts of 10 s), or no network is set,
     the ESP32 creates its own network **PocketTape** (password `sharp1261`): connect to it and open
     **http://192.168.4.1**. From there it retries the home network every 2 minutes.
3. **Saving a program from the pocket**: press **REC** (web page or joystick), then give the save
   command on the pocket (table below).

   Recording starts at the first edge of the signal and stops by itself when, after at least 100
   edges (`REC_MIN_EDGES`), the line goes back to its idle level and stays there for 5 s
   (`REC_SILENCE_STOP_S`).
   - The PC-E500 sends an isolated pulse, and the data follow after a pause of a few seconds: thanks
     to the 100-edge threshold the recording does not stop during the pause.
   - The TI-74 holds the line low for about 10 s before and after the data: during that time the
     recording goes on (up to `REC_HOLD_STOP_S`, 60 s, of steady line).

   The files are named `REC_0001.WAV`, `REC_0002.WAV`, ...
4. **Loading or verifying a program**: give the load or verify command on the pocket, then press ▶
   next to the file on the web page (or PLAY with the joystick).

| Pocket | Save | Load | Verify |
|---|---|---|---|
| PC-1260/1261 | `CSAVE "NAME"` or `CSAVE` | `CLOAD "NAME"` or `CLOAD` | `CLOAD? "NAME"` or `CLOAD?` |
| PC-E500 | `SAVE "CAS:NAME"` | `LOAD "CAS:NAME"` | not checked |
| TI-74 | `SAVE "1.NAME"` (name required) | `OLD "1.NAME"` or `OLD "1."` (next file) | `VERIFY "1.NAME"` |

Sources: PC-1260/1261 manual (CSAVE, CLOAD, CLOAD?); *TI-74 Programming Reference Guide*
(SAVE, OLD, VERIFY). For the PC-E500 the two commands shown were tested.

### Joystick and display

- **left / right**: REC screen ⟷ home screen ⟷ PLAY screen;
- **up / down**: file list on the PLAY screen;
- **press**: start or stop REC and PLAY.

Do not touch the joystick at power-on: the firmware measures its rest position. On the home screen,
between `<REC` and `PLAY>`, the **bars** show the Wi-Fi signal (4 = -55 dBm or better; `AP` = fallback
access point; `--` = Wi-Fi off).

### Uploading files from the web page

The uploaded file is written straight to the SD card, with Wi-Fi on, through the **SdFat** library.
The size limit is the free space on the card. Measured: 7.5 MB in 45 s (165 KB/s), no errors.

SD card errors appear in the log as "SD: error 0x.." and their count is also in the web page
status (`sdErr`). With the CRC on, transmission errors on the SPI bus are detected too.

### Downloading files from the web page

A download does not block PocketTape: the file is sent in pieces while the display, the joystick
and the web page keep working. During a download the display shows the **DOWNLOAD** screen (name,
KB sent, progress bar, speed) and the joystick is ignored; one download at a time, not during
REC/PLAY. At the end, a summary (speed, pauses) appears in the web page status and in the serial log.

Measured: 7.5 MB in 31 s (249 KB/s). Each summary also reports the access point used, its channel,
the signal and the minimum free memory.

### Wi-Fi

- **Strongest access point**: before each attempt the firmware scans for all the access points with
  the configured name and joins the strongest one (useful with mesh networks or repeaters that share
  the same name). The log lists every access point found and the one chosen.
- **Transmit power in two steps**: 8.5 dBm while connecting (at full power the Super Mini often fails
  to authenticate) and 19.5 dBm once connected (at lower power the access point loses packets).
  Both values are in `config.h`.
- **Antenna**: the Super Mini antenna is weak; see the optional antenna mod in
  [`hardware/WIRING.md`](hardware/WIRING.md).

### Wi-Fi during tape operations

The ESP32-C3 Wi-Fi runs on the same processor that times the signal and can add small delays.
The **"Turn Wi-Fi off during PLAY/REC"** setting on the web page removes them, but at the end of the operation the ESP32 has to reconnect to the network.

It is **off** by default (`DEFAULT_WIFI_OFF_DURING_TAPE false`): Wi-Fi stays on and the network does
not drop. At the end of every operation the status message reports the **maximum jitter** and the
lost samples: if a recording or playback fails and the jitter is high (tens of µs), turn the setting on.

## Step-by-step bring-up

1. **Wiring**: follow [`hardware/WIRING.md`](hardware/WIRING.md) and check the connector pinout with
   a multimeter.
2. **Input**: on the web page the *MT OUT* dot shows the pin level in real time. During a `CSAVE`
   it must flicker.
3. **Recording**: record a short program, download the WAV and analyze it:
   ```bash
   python3 tools/analyze_wav.py REC_0001.WAV
   ```
   You should see two sharp peaks in the histogram (e.g. about 125 µs and 250 µs for the PC-1261).
   For a full check, PocketTools `wav2bin` must convert the file back into the original program.
4. **Playback**: `NEW` on the pocket, then `CLOAD` of the file you just recorded.
5. If the pocket does not recognize the signal on playback, try the **"Invert the signal when
   playing"** option on the web page. WAVs recorded elsewhere are best analyzed
   with the script first.

## Limits

- Check the connector pinout and the logic levels **on your own unit** before connecting.
- The motor *remote* control is not used: recording starts and stops by itself, following the signal.
- WAVs to play must be PCM (8, 16, 24 or 32 bit, mono or stereo) up to 50 kHz. Files digitized from
  real cassettes are best cleaned up with PocketTools first.
- The SD card must be FAT16 or FAT32.

## Tests on a PC

```bash
cd test && g++ -std=c++11 -I../firmware/PocketTape test_wav.cpp -o test_wav && ./test_wav
```

## License

[MIT](LICENSE) © 2026 Paolo Iocco.
