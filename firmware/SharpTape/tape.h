// Motore di campionamento/riproduzione del segnale nastro.
// Un timer hardware genera un interrupt a frequenza fissa (es. 44100 Hz):
//  - in registrazione legge il pin MT OUT e mette il livello in un buffer circolare
//  - in riproduzione prende i livelli dal buffer e li scrive sul pin XIN
// Il loop principale si occupa della SD (svuota/riempie il buffer).
#pragma once
#include <Arduino.h>

namespace tape {

enum Mode : uint8_t { IDLE = 0, RECORD = 1, PLAY = 2 };

struct Stats {
  uint32_t samples;         // campioni registrati / riprodotti
  uint32_t edges;           // fronti visti in registrazione
  uint32_t lastEdgeSample;  // indice dell'ultimo fronte
  uint32_t overruns;        // campioni persi (SD troppo lenta in registrazione)
  uint32_t underruns;       // buffer vuoto in riproduzione
  uint32_t maxJitterUs;     // massimo scarto del periodo dell'interrupt
  float effectiveRate;      // frequenza reale misurata
  bool started;             // registrazione: arrivato il primo fronte
  bool done;                // riproduzione: buffer svuotato dopo setEof()
  uint8_t preLevel;         // registrazione: livello prima del primo fronte
  // Diagnosi: interrupt arrivati con oltre 1,5 periodi di ritardo (campioni persi)
  uint32_t gaps;            // quanti
  uint32_t gapLost;         // campioni persi in totale (stima)
  uint32_t gapMaxUs;        // ritardo massimo
  uint32_t gapByAct[6];     // per attivita' del programma in corso (vedi setActivity)
};

bool begin(uint8_t inPin, uint8_t outPin);
void setInvert(bool invIn, bool invOut);
void setOutputInverted(bool hwInverted);  // uscita attraverso un NPN (open-collector)
bool startRecord(uint32_t rate);
bool startPlay(uint32_t rate);   // riempire prima il buffer con ringWrite()
void setEof();                   // riproduzione: non arrivano altri dati
void stop();
Mode mode();
Stats stats();
uint8_t inputLevel();            // livello attuale di MT OUT (diagnostica)
// Diagnosi: attivita' in corso nel programma principale
// 0 altro, 1 scrittura SD, 2 display, 3 pagina web, 4 lettura SD, 5 seriale
void setActivity(uint8_t a);

void ringReset();
size_t ringUsed();
size_t ringFree();
size_t ringRead(uint8_t* dst, size_t n);
size_t ringWrite(const uint8_t* src, size_t n);

}  // namespace tape
