# PocketTape - pinout (ESP32-C3 Super Mini, Nokia 5110 display, KY-023 joystick, microSD reader)

Source: firmware/PocketTape/config.h (PCB wiring). ESP32-C3 GPIO numbers.
Printable version: pinout.pdf / pinout.png (generated from pinout.html).

## ESP32-C3 Super Mini - physical pin positions
Seen from the component side, USB connector at the top, antenna at the bottom.

Left column (top to bottom)           | Right column (top to bottom)
GPIO5  - SD MISO                      | 5V   - SD reader +5
GPIO6  - SD MOSI + display DN         | G    - common GND
GPIO7  - SD CS                        | 3V3  - display VCC, joystick +, tape IN pull-up
GPIO8  - blue LED on the module (free)| GPIO4 - SD SCK + display SCLK
GPIO9  - display RST (BOOT button)    | GPIO3 - tape IN (recording)
GPIO10 - tape OUT (NPN base)          | GPIO2 - joystick SW
GPIO20 - display SCE                  | GPIO1 - joystick VRx
GPIO21 - display D/C                  | GPIO0 - joystick VRy

## By GPIO
GPIO0  joystick VRy (analog)
GPIO1  joystick VRx (analog)
GPIO2  joystick SW (press, internal pull-up)
GPIO3  tape interface IN (recording)
GPIO4  SPI SCK: SD SCK and display SCLK
GPIO5  SPI MISO: SD MISO
GPIO6  SPI MOSI: SD MOSI and display DN
GPIO7  SD CS
GPIO8  blue LED on the module (active low)
GPIO9  display RST (open-drain, shared with the BOOT button)
GPIO10 tape interface OUT (playback, NPN transistor base)
GPIO20 display SCE (needs "USB CDC On Boot: Enabled")
GPIO21 display D/C (needs "USB CDC On Boot: Enabled")

## microSD reader (SPI)
SD module -> ESP32-C3
GND  -> G
+5   -> 5V   (regulator on the module; alternatively +3.3 -> 3V3 and +5 not connected)
CS   -> GPIO7
MOSI -> GPIO6 (shared with display DN)
SCK  -> GPIO4 (shared with display SCLK)
MISO -> GPIO5
SD SPI at 20 MHz (SdFat library), card formatted FAT16 or FAT32.

## Nokia 5110 display (PCD8544, 84x48), blue module
Module pin -> ESP32-C3
1 VCC  -> 3V3
2 GND  -> G
3 SCE  -> GPIO20
4 RST  -> GPIO9
5 D/C  -> GPIO21
6 DN   -> GPIO6 (MOSI, shared with the SD)
7 SCLK -> GPIO4 (SCK, shared with the SD)
8 LED  -> 330 ohm resistor -> 3V3 (backlight)
Note: the red modules use a different pin order: connect by name, not by number.
Display SPI at 4 MHz; on the PCB the display is mounted upright (LCD_ROTATE_180 0).

## PS2 joystick (KY-023)
Module connector (5 pins, order printed on the KY-023; check on your own unit):
1 GND, 2 +5V, 3 VRx, 4 VRy, 5 SW

Joystick -> ESP32-C3
GND  -> G
+5V  -> 3V3   (power it at 3.3 V, NOT 5 V)
VRx  -> GPIO1 (left/right: REC / HOME / PLAY screens)
VRy  -> GPIO0 (up/down in the file list)
SW   -> GPIO2 (press: start / stop; internal pull-up, pressed = low)
On the PCB the axes are swapped compared with the first breadboard: PIN_JOY_X 1, PIN_JOY_Y 0.

Parameters: JOY_ENABLED 1, JOY_INVERT_X 1, JOY_INVERT_Y 0, JOY_THRESHOLD 1000, JOY_RELEASE 800
(0..4095 scale). The inversions can also be changed from the web page.
Do not touch the joystick at power-on: the firmware measures the rest position.
During REC and PLAY the axes are not read (only the SW press stays active, to stop);
during a download the joystick is ignored.

## Power
ESP32-C3 powered from USB, never from the pocket. Common GND for all the modules.
