// Minimal driver for the Nokia 5110 display (PCD8544 controller, 84x48 pixels).
// Uses the SPI bus shared with the SD card (SCLK and DIN), plus the SCE and D/C pins.
// Text with a 5x7 font: 14 columns x 6 rows.
#pragma once
#include <Arduino.h>

namespace lcd {

constexpr int W = 84;
constexpr int ROWS = 6;
constexpr int COLS = 14;

void preinit(int sce);   // drives SCE high at once, before using the SD card on the same bus
bool begin(int sce, int dc, int rst, uint8_t contrast, uint32_t spiHz);
bool ok();
void setContrast(uint8_t c);  // 0..127
void setBias(uint8_t b);      // 0..7 (default 4 = 1:48), used by the next setContrast
void rawCommand(uint8_t c);   // direct command to the controller (diagnostics)
void reinit(uint8_t c);       // hardware reset (if RST is on a pin) and new initialization
void setRotate180(bool on);   // display mounted upside down
bool rotate180();

void clear();
void fillRow(int row, bool on);
void text(int col, int row, const char* s, bool inverted = false);
void textCenter(int row, const char* s, bool inverted = false);
void bar(int row, float fraction);  // progress bar on one row
void hline(int y);                 // 1-pixel horizontal line across the full width
void invertPixel(int x, int y);     // inverts a single pixel (0..83, 0..47)
void flush();                       // sends the content to the display

}  // namespace lcd
