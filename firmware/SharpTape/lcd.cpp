#include "lcd.h"
#include <SPI.h>
#include "font5x7.h"
#include "driver/gpio.h"

namespace lcd {

static int s_sce = -1, s_dc = -1, s_rst = -1;
static uint32_t s_hz = 4000000;
static bool s_ok = false;
static bool s_rot180 = false;
static uint8_t s_bias = 4;
static uint8_t s_fb[W * ROWS];  // una riga di testo = 8 pixel = 1 byte per colonna

// Bus condiviso con la SD: SCE (e D/C) cambiano solo dentro la transazione SPI, cosi' il
// mutex di beginTransaction() protegge tutto il tratto in cui il display e' selezionato.
static void command(uint8_t c) {
  SPI.beginTransaction(SPISettings(s_hz, MSBFIRST, SPI_MODE0));
  digitalWrite(s_dc, LOW);
  digitalWrite(s_sce, LOW);
  SPI.transfer(c);
  digitalWrite(s_sce, HIGH);
  SPI.endTransaction();
}

// SCE alto prima di usare la SD sullo stesso bus. Il livello si imposta PRIMA di rendere il
// pin un'uscita, cosi' non c'e' nemmeno un breve impulso basso (il display leggerebbe il
// traffico della SD come comandi).
void preinit(int sce) {
  if (sce < 0) return;
  gpio_set_level((gpio_num_t)sce, 1);
  pinMode(sce, OUTPUT);
  digitalWrite(sce, HIGH);
}

bool begin(int sce, int dc, int rst, uint8_t contrast, uint32_t spiHz) {
  if (sce < 0 || dc < 0) return false;
  s_sce = sce;
  s_dc = dc;
  s_hz = spiHz;
  s_rst = rst;
  pinMode(s_sce, OUTPUT);
  digitalWrite(s_sce, HIGH);
  pinMode(s_dc, OUTPUT);
  if (rst >= 0) {  // altrimenti il reset lo fa il circuito RC all'accensione
    // Open-drain con pull-up: il pin viene solo portato basso per il reset e poi
    // rilasciato. Cosi' puo' condividere il GPIO con un tasto verso GND (es. BOOT
    // sul GPIO9) senza cortocircuiti.
    pinMode(rst, OUTPUT_OPEN_DRAIN);
    gpio_pullup_en((gpio_num_t)rst);
    digitalWrite(rst, LOW);
    delay(10);
    digitalWrite(rst, HIGH);
    delay(10);
  }
  s_ok = true;
  setContrast(contrast);
  clear();
  flush();
  return true;
}

bool ok() { return s_ok; }

void setContrast(uint8_t c) {
  if (!s_ok) return;
  if (c > 127) c = 127;
  command(0x21);       // set di istruzioni esteso
  command(0x80 | c);   // tensione LCD (contrasto)
  command(0x04);       // coefficiente di temperatura
  command(0x10 | (s_bias & 7));  // bias (4 = 1:48)
  command(0x20);       // set di istruzioni base, indirizzamento orizzontale
  command(0x0C);       // visualizzazione normale
}

void setBias(uint8_t b) { s_bias = b & 7; }

void rawCommand(uint8_t c) {
  if (s_ok) command(c);
}

void reinit(uint8_t c) {
  if (!s_ok) return;
  if (s_rst >= 0) {
    digitalWrite(s_rst, LOW);
    delay(2);
    digitalWrite(s_rst, HIGH);
    delay(2);
  }
  setContrast(c);
  flush();  // il reset cancella la memoria del display: ridisegna subito
}

void setRotate180(bool on) { s_rot180 = on; }
bool rotate180() { return s_rot180; }

static inline uint8_t reverseBits(uint8_t b) {
  b = (uint8_t)((b & 0xF0) >> 4 | (b & 0x0F) << 4);
  b = (uint8_t)((b & 0xCC) >> 2 | (b & 0x33) << 2);
  b = (uint8_t)((b & 0xAA) >> 1 | (b & 0x55) << 1);
  return b;
}

void clear() { memset(s_fb, 0, sizeof s_fb); }

void fillRow(int row, bool on) {
  if (row < 0 || row >= ROWS) return;
  memset(s_fb + row * W, on ? 0xFF : 0x00, W);
}

void text(int col, int row, const char* s, bool inverted) {
  if (row < 0 || row >= ROWS || col < 0) return;
  uint8_t* p = s_fb + row * W;
  for (int x = col * 6; *s && x + 6 <= W; s++, x += 6) {
    uint8_t c = (uint8_t)*s;
    if (c < 32 || c > 126) c = '?';
    const uint8_t* g = FONT5X7[c - 32];
    for (int i = 0; i < 5; i++) p[x + i] = inverted ? (uint8_t)~g[i] : g[i];
    p[x + 5] = inverted ? 0xFF : 0x00;
  }
}

void textCenter(int row, const char* s, bool inverted) {
  int len = (int)strlen(s);
  if (len > COLS) len = COLS;
  int col = (COLS - len) / 2;
  text(col, row, s, inverted);
}

void bar(int row, float fraction) {
  if (row < 0 || row >= ROWS) return;
  if (fraction < 0) fraction = 0;
  if (fraction > 1) fraction = 1;
  uint8_t* p = s_fb + row * W;
  int fill = (int)(fraction * (W - 2) + 0.5f);
  for (int x = 0; x < W; x++) {
    if (x == 0 || x == W - 1) p[x] = 0x7E;           // bordi
    else p[x] = (x - 1 < fill) ? 0x7E : 0x42;        // pieno / vuoto
  }
}

void hline(int y) {
  if (y < 0 || y >= ROWS * 8) return;
  for (int x = 0; x < W; x++) s_fb[(y / 8) * W + x] |= (uint8_t)(1 << (y % 8));
}

void invertPixel(int x, int y) {
  if (x < 0 || x >= W || y < 0 || y >= ROWS * 8) return;
  s_fb[(y / 8) * W + x] ^= (uint8_t)(1 << (y % 8));
}

void flush() {
  if (!s_ok) return;
  command(0x80);  // colonna 0
  command(0x40);  // riga 0
  SPI.beginTransaction(SPISettings(s_hz, MSBFIRST, SPI_MODE0));
  digitalWrite(s_dc, HIGH);
  digitalWrite(s_sce, LOW);
  if (s_rot180) {
    // Rotazione di 180 gradi: ordine dei byte invertito e bit di ogni byte invertiti
    static uint8_t rot[sizeof s_fb];
    for (size_t i = 0; i < sizeof s_fb; i++) rot[i] = reverseBits(s_fb[sizeof s_fb - 1 - i]);
    SPI.writeBytes(rot, sizeof rot);
  } else {
    SPI.writeBytes(s_fb, sizeof s_fb);
  }
  digitalWrite(s_sce, HIGH);
  SPI.endTransaction();
}

}  // namespace lcd
