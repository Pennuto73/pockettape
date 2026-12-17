// Driver minimo per display Nokia 5110 (controller PCD8544, 84x48 pixel).
// Usa il bus SPI condiviso con la SD (SCLK e DIN), piu' i pin SCE e D/C.
// Testo con font 5x7: 14 colonne x 6 righe.
#pragma once
#include <Arduino.h>

namespace lcd {

constexpr int W = 84;
constexpr int ROWS = 6;
constexpr int COLS = 14;

void preinit(int sce);   // porta SCE alto subito, prima di usare la SD sullo stesso bus
bool begin(int sce, int dc, int rst, uint8_t contrast, uint32_t spiHz);
bool ok();
void setContrast(uint8_t c);  // 0..127
void setBias(uint8_t b);      // 0..7 (default 4 = 1:48), usato dalla prossima setContrast
void rawCommand(uint8_t c);   // comando diretto al controller (diagnostica)
void reinit(uint8_t c);       // reset hardware (se RST e' su un pin) e nuova inizializzazione
void setRotate180(bool on);   // display montato capovolto
bool rotate180();

void clear();
void fillRow(int row, bool on);
void text(int col, int row, const char* s, bool inverted = false);
void textCenter(int row, const char* s, bool inverted = false);
void bar(int row, float fraction);  // barra di avanzamento su una riga
void hline(int y);                 // linea orizzontale di 1 pixel su tutta la larghezza
void invertPixel(int x, int y);     // inverte un singolo pixel (0..83, 0..47)
void flush();                       // invia il contenuto al display

}  // namespace lcd
