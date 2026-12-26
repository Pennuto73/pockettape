# Hardware wiring

PocketTape is made of:

- an **ESP32-C3 Super Mini** with an **SD card reader**, a **Nokia 5110 display** and a **joystick**,
  on a generic base board (PCB) with a small prototyping area, designed in EasyEDA:
  https://oshwlab.com/paolo.iocco/project_hsazzzwu;
- a shared **tape interface** (input clamp and output transistor), built on the prototyping area of
  the base board, with a 4-pin connector;
- **two cables**, one for **Sharp** pockets (11-pin connector) and one for the **TI-74** (DOCK-BUS),
  connected **one at a time**.

Schematics: the base board is the EasyEDA project linked above; the complete PocketTape wiring,
tape interface and cables included, is in [`easyeda/`](easyeda/) (EasyEDA) and [`kicad/`](kicad/)
(KiCad and PDF); the tape interface alone is drawn in
[`tape-interface/`](tape-interface/tape-interface.png). A one-page pinout is in [`pinout/`](pinout/).

## Parts

| Qty | Part | Notes |
|---|---|---|
| 1 | ESP32-C3 Super Mini | |
| 1 | SPI SD card reader (e.g. LC Studio) | powered from the +5 pin (on-board regulator) or from +3.3 |
| 1 | Nokia 5110 display (PCD8544, 84×48) | 3.3 V version |
| 1 | 330 Ω resistor | display backlight |
| 1 | PS2-style analog joystick (e.g. KY-023) | powered from 3V3 |
| **Tape interface** | | |
| 1 | **BC337** NPN transistor (BC547 or 2N3904 also work) | open-collector output |
| 1 | **1N4148** diode (or a BAT42, BAT43, BAT85 Schottky) | input, cathode towards the cable |
| 1 | **33 kΩ** resistor | input pull-up to 3V3 |
| 1 | **10 kΩ** resistor | output pull-up to the pocket Vcc |
| 1 | **2.2 kΩ** resistor | transistor base |
| 1 | **270 kΩ** resistor | base to ground |
| 1 | 4-pin connector | board ↔ cables |
| **Cables** | | |
| 1 | 11-pin male connector, 2.54 mm pitch | Sharp cable |
| 1 | 10-pin DOCK-BUS connector | TI-74 cable |
| | Wires and perfboard | |

## ESP32-C3 pin summary

| GPIO | Use |
|---|---|
| 0 | joystick VRy (analog) |
| 1 | joystick VRx (analog) |
| 2 | joystick SW (press) |
| 3 | tape board **IN** (recording) |
| 4, 5, 6, 7 | SPI: SD SCK, MISO, MOSI, CS (SCK and MOSI also go to the display) |
| 8 | on-board LED |
| 9 | display RST (also the board's BOOT button) |
| 10 | tape board **OUT** (playback) |
| 20, 21 | display SCE, D/C |

All pins can be changed in `firmware/SharpTape/config.h`.

Pin positions on the Super Mini, **component side facing you, USB at the top**, with the function of
each pin:

```
                                 ┌────────┐
                                 │  USB   │
                        ┌────────┴────────┴────────┐
SD MISO               ──○ 5                     5V ○── SD reader +5
SD MOSI + LCD DN      ──○ 6                      G ○── common GND (SD, LCD, joystick, tape)
SD CS                 ──○ 7                     3V ○── 3V3: LCD, joystick, IN pull-up
blue LED (on module)  ──○ 8                      4 ○── SD SCK + LCD SCLK
LCD RST (BOOT button) ──○ 9      ESP32-C3        3 ○── tape IN  (recording)
tape OUT (NPN)        ──○ 10    Super Mini       2 ○── joystick SW
LCD SCE               ──○ 20                     1 ○── joystick VRx
LCD D/C               ──○ 21                     0 ○── joystick VRy
                        └──────────────────────────┘
```

## SD card reader

```
  SD reader          ESP32-C3
  GND  ───────────── G
  +5   ───────────── 5V     (module regulator; alternatively +3.3 → 3V, +5 not connected)
  SCK  ───────────── GPIO4
  MISO ───────────── GPIO5
  MOSI ───────────── GPIO6
  CS   ───────────── GPIO7
```

Card formatted **FAT16 or FAT32** (exFAT is not supported). The firmware uses the SdFat library with
SPI at 20 MHz, sharing the bus with the display (`SHARED_SPI`). The SPI signals are driven with
"soft" edges (`SD_SOFT_EDGES 1`, minimum drive strength) and MISO has the internal pull-up
(`SD_MISO_PULLUP`). If the log shows CRC errors (0x1A, 0x21), try `SD_SOFT_EDGES 0` or 10 MHz.

## Nokia 5110 display

It shares the **SCK (GPIO4)** and **MOSI (GPIO6)** lines with the SD card.

```
  Display (back)           ESP32-C3
  1 VCC  ───────────────── 3V
  2 GND  ───────────────── G
  3 SCE  ───────────────── GPIO20
  4 RST  ───────────────── GPIO9  (display reset at every ESP32 boot)
  5 D/C  ───────────────── GPIO21
  6 DN   ───────────────── GPIO6  (MOSI, shared with the SD)
  7 SCLK ───────────────── GPIO4  (SCK,  shared with the SD)
  8 LED  ──── 330 Ω ────── 3V   (if it does not light up, take the resistor to GND instead)
```

- **GPIO20 and GPIO21** are free only with **USB CDC On Boot: Enabled**: with that option off the
  firmware does not compile, and says so.
- **RST on GPIO9**, shared with the **BOOT** button: the firmware drives it **open-drain** (it only
  pulls it low), so pressing BOOT never causes a short; at most it resets the display.
- The display chip select (SCE) changes only inside the SPI transaction, so SD and display transfers
  can never mix; at boot SCE is set high before the SD card is initialized.
- 180° rotation (`LCD_ROTATE_180`, 0 on the PCB: display mounted upright) and contrast are set in
  `config.h` and on the web page. These pin numbers are for the blue module: the red modules use a
  different order, so connect by name, not by number.

## Joystick (controls)

On the PCB the axes are wired the other way round compared with the first breadboard:
**VRx on GPIO1, VRy on GPIO0** (`PIN_JOY_X 1`, `PIN_JOY_Y 0` in `config.h`).

```
  Joystick        ESP32-C3     Function
  GND   ───────── G
  +5V   ───────── 3V           (NOT 5V!)
  VRx   ───────── GPIO1        left / right: REC screen ⟷ HOME ⟷ PLAY
  VRy   ───────── GPIO0        up / down: file list on the PLAY screen
  SW    ───────── GPIO2        press: start / stop REC or PLAY
```

- **Power it from 3V3**, even if the module says +5V: at 5 V the ESP32 inputs would get more than
  they can take.
- **Do not touch the joystick at power-on**: the firmware measures the rest position, and GPIO2 is a
  boot pin.
- Swapped axes: check boxes on the web page (settings) or `JOY_INVERT_X` / `JOY_INVERT_Y`.
- During REC and PLAY the axes are not read (analog reads would cost tape samples): only the press
  (STOP) works.

## Tape interface: shared board

One circuit for all the pockets, built on the prototyping area of the base board. Diode input (suitable for any pocket voltage) and open-collector
output powered by the pocket.

![Tape interface board](tape-interface/tape-interface.png)

```
                 TAPE INTERFACE BOARD

  4-pin
  connector
                       ┌──────────────── 3V3 (ESP32)
                     33 kΩ
                       │
  IN  ───────|◄────────┴──────────────── GPIO3
          cathode    anode
           (1N4148 or BAT42/43/85 Schottky: band towards the cable)

  VCC ───────────────┐                    (pocket Vcc, from the cable)
                    10 kΩ
                     │
  OUT ───────────────┤ collector
                     │ NPN BC337
                     ├── base ──┬── 2.2 kΩ ──── GPIO10
                     │          └── 270 kΩ ──── GND
                     │ emitter
  GND ───────────────┴─────────────────────────── G
```

BC337 pinout (TO-92, flat side towards you, leads down): **C B E** from left to right. Checking it
with a component tester is a good idea.

**How it works**

- **IN → GPIO3**: when the pocket pulls the line low the diode conducts and GPIO3 reads a low
  voltage; when the line is high (any voltage above 3.3 V) the diode blocks and GPIO3 reads 3.3 V
  through the pull-up. The ESP32 never sees the 5–6 V of the pocket, and with the ESP32 off no current
  flows into the pocket.
- **GPIO10 → OUT**: the transistor pulls the pocket line to ground or releases it; the high level
  comes from the 10 kΩ pull-up to the **pocket Vcc** (VCC pin of the connector; with the TI-74, the
  2.2 kΩ pull-up inside the TI). The 270 kΩ resistor keeps the transistor off while the ESP32 boots.
- At rest GPIO10 is low: transistor off, pocket line **high**.
- The transistor inverts the signal (`TAPE_OUT_INVERTED 1` compensates). With the Sharp and TI
  formats the pulse length matters, not the polarity; if needed there is **"Inverti il segnale in
  riproduzione"** (invert the playback signal) on the web page.

**Calculated values**

| Point | 1N4148 + 33 kΩ | Schottky (BAT42/43/85) + 33 kΩ |
|---|---|---|
| Diode current, line low | about 0.09 mA | about 0.09 mA |
| Diode drop | about 0.5 V | about 0.15–0.2 V |
| GPIO3 with the line low (pocket output 0.1–0.2 V) | about 0.6–0.7 V | about 0.3–0.4 V |

- The guaranteed ESP32-C3 low-level threshold is about 0.8 V: with the 1N4148 the margin is small
  but enough, with a Schottky it is large.
- Rising edge on the input: about 1 µs (33 kΩ × 20–30 pF), against half-periods of 125 µs and more.
  Keep the wires between the diode and GPIO3 short.
- Output: base current about 1.2 mA; collector current about 0.6 mA with the Sharp (10 kΩ to 5–6 V)
  and about 2.3 mA with the TI-74 (internal 2.2 kΩ). The BC337 is well saturated and the low level
  stays below 0.1 V.

**Testing the board**

1. **IN connected to GND**: GPIO3 must be **below about 0.65 V** (about 0.3 V with a Schottky). If it
   is higher, replace the 1N4148 with a Schottky.
2. **Output**: connect the board VCC to 5 V. With GPIO10 low (idle) OUT is at 5 V; with GPIO10 high
   OUT drops below 0.1 V.

**Board connector (4 pins)**: 1 GND, 2 IN, 3 OUT, 4 VCC.

## Sharp cable (11-pin connector)

Sharp pockets with the 11-pin connector (PC-1260/1261/1262, PC-1350, PC-140x, PC-E500, ...), the same
one used by the CE-126P interface.

| Board | Sharp pin | Signal |
|---|---|---|
| GND | **3** | GND |
| IN | **7** | MT OUT (data to the "cassette", recording) |
| OUT | **6** | XIN (data from the "cassette", playback) |
| VCC | **2** | pocket Vcc (output pull-up) |

The other pins (1, 4, 5, 8, 9, 10, 11) stay unconnected.

> ⚠️ **Check before connecting**, with a multimeter and the pocket on:
> - pin 3 has continuity with the battery negative;
> - between pin 3 and pin 2 there is the supply voltage (about 4.5–6 V);
> - during a `CSAVE` pin 7 "moves" (an intermediate, unstable voltage).
>
> The numbering depends on which side you look at the connector from: find GND and Vcc first.
>
> Sources: the PC-G850V(S) manual (appendix A) gives, in tape mode, pin 2 VCC (+5 V), pin 3 GND,
> pin 6 XIN (input), pin 7 XOUT (output); the PC-E500 service manual confirms pin 2 = VCC and
> pin 3 = GND on the 11-pin connector.
>
> Orientation, from the PC-G850V(S) manual: looking at the **left side** of the pocket, pin 1 is the
> leftmost and pin 11 the rightmost. With the pocket lying on the table this should put pin 1 towards
> the **edge away from you** (display side), but this is not confirmed for the PC-1261 and PC-E500.
> If you count the other way, pin 3 becomes the third from the other end (that is, pin 9): continuity
> with the battery negative tells you right away which one is correct.

The pocket connector is female, 2.54 mm pitch: a strip of male pin header glued to a small piece of
perfboard (or in a 3D-printed shell) holds better and cannot be plugged in the wrong way.

## TI-74 cable (10-pin DOCK-BUS)

DOCK-BUS connector on the back of the TI-74: 10 contacts in a row, with a square notch **in the
middle** that acts as a key. The TI manual (figure 7, page 18) draws it like this, without saying
from which side it is seen:

```
              ┌────┐
   ┌──────────┘    └──────────┐
   │  ○ ○ ○ ○ ○ ○ ○ ○ ○ ○     │
   └──────────────────────────┘
      1 2 3 4 5 6 7 8 9 10
```

The CIduino7 project puts pin 1 on the left and pin 10 on the right, looking at the back of the
calculator. The two sources are not enough to rule out a "mirrored" connector: **confirm pin 10
(GND) with a multimeter**, as described below.

| Pin | Signal (TI manual) | Use in the cable |
|---|---|---|
| 1 | PO, +6 V from the batteries | **do not connect** |
| 2 | PI, power into the TI | do not connect |
| **3** | D0 | board **OUT** (data to the TI, playback) |
| 4 | D1 | do not connect |
| 5 | D2 | do not connect |
| **6** | D3 | board **IN** (data from the TI, recording) |
| 7 | HSK | do not connect |
| 8 | BAV | do not connect |
| 9 | RESET | do not connect |
| **10** | GND | board **GND** |

| Board | TI-74 pin |
|---|---|
| GND | **10** |
| IN | **6** (D3) |
| OUT | **3** (D0) |
| VCC | **not connected** |

- **VCC not connected**: on the same connector the TI-74 already has **2.2 kΩ pull-ups to its VDD**
  on all the data lines (manual schematic, page 28). The only supply available on the DOCK-BUS is PO
  (+6 V from the batteries), higher than the CPU voltage: a pull-up to PO would push current into the
  TI through its internal protection diodes.
- **Tape mode**: in normal use the DOCK-BUS is a 4-bit handshaked bus for intelligent peripherals
  (CI-7, printer); for tape the TI-74 uses D3 as the signal output and D0 as the input instead, as the
  CIduino7 interface does. Format: bit 0 = one 700 µs half-period, bit 1 = two 350 µs half-periods.

> ⚠️ **Find pin 10 before connecting.**
> 1. Batteries in, TI-74 off: one of the two end contacts has **continuity with the battery
>    negative**. That is **pin 10 (GND)**; the other end is pin 1 (PO).
> 2. Confirm: between pin 1 and pin 10 you read the battery voltage (about 6 V).
> 3. Count from there: pin 6 (D3) is the fifth contact from pin 10, pin 3 (D0) the eighth.
> 4. With the TI-74 on and nothing connected, you read about 4–5 V between pin 3 and pin 10 and
>    between pin 6 and pin 10 (the internal pull-up).

Sources: *TI-74 BASICALC Technical Data Manual* (pinout on pages 17–18, schematic on page 28);
CIduino7 project (github.com/molleraj/ti95interface) for the use of D0/D3 in tape mode.

## Important notes

- **Power**: the ESP32 is powered **from USB** (or a power bank), **never** from the pocket.
- **One cable at a time**: Sharp and TI-74 use the same board pins.
- **Common ground**: the pocket GND reaches the board through the cable.
- **ESP32-C3 strapping pins**: GPIO2, GPIO8 and GPIO9 affect booting. Here they are used for the
  joystick press (2), the LED (8) and the display RST (9), which do not force their level at boot;
  avoid them for the tape signals.

## Alternatives for the Sharp (earlier versions)

Before the shared board, the Sharp could also be connected as shown below. These still work, but
not with the TI-74 (which has open-drain lines with internal pull-ups).

**Resistors only**

```
  pin 7  MT OUT ───── 10 kΩ ────┬──────── GPIO3
                               R2   (15 kΩ with Vcc 4.5–5.5 V; 12 kΩ with 5.5–6 V)
  pin 3  GND  ──────────────────┴──────── G
  pin 6  XIN  ──────── 2.2 kΩ ──────────── GPIO10
```

It works if the XIN input accepts 3.3 V as a high level (to be checked). With a direct connection set
`TAPE_OUT_INVERTED 0`.

**74xx logic**: a 74HC4050 powered at 3.3 V from MT OUT to GPIO3; a 74HCT125 powered from the pocket
Vcc (pin 2) from GPIO10 to XIN. A 100 nF capacitor next to each chip, unused inputs to GND, unused
`/OE` of the 74HCT125 to VCC. The 74HC versions (without the **T**) are not suitable for XIN.

## Super Mini antenna mod (optional)

The Super Mini receives and transmits weakly (in our tests: -59/-71 dBm a few meters from the
router). A documented mod (Elektor Labs, Annex RDS forum, Hackaday, CNX Software): a **31 mm** copper
wire (e.g. 1 mm silver-plated) with a small loop of about 5 mm at the base and the rest straight up,
soldered **to both ends of the ceramic antenna**, which stays in place. Reported gain: +6..+10 dB.
Source with photos: https://www.elektormagazine.com/labs/esp32-c3-supermini-antenna-mod
