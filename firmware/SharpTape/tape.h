// Sampling/playback engine for the tape signal.
// A hardware timer raises an interrupt at a fixed rate (e.g. 44100 Hz):
//  - when recording it reads the MT OUT pin and puts the level in a ring buffer
//  - when playing it takes the levels from the buffer and writes them to the XIN pin
// The main loop handles the SD card (drains/fills the buffer).
#pragma once
#include <Arduino.h>

namespace tape {

enum Mode : uint8_t { IDLE = 0, RECORD = 1, PLAY = 2 };

struct Stats {
  uint32_t samples;         // samples recorded / played
  uint32_t edges;           // edges seen while recording
  uint32_t lastEdgeSample;  // index of the last edge
  uint32_t overruns;        // lost samples (SD card too slow while recording)
  uint32_t underruns;       // empty buffer during playback
  uint32_t maxJitterUs;     // largest deviation of the interrupt period
  float effectiveRate;      // measured actual rate
  bool started;             // recording: the first edge has arrived
  bool done;                // playback: buffer drained after setEof()
  uint8_t preLevel;         // recording: level before the first edge
  // Diagnostics: interrupts that came more than 1.5 periods late (lost samples)
  uint32_t gaps;            // how many
  uint32_t gapLost;         // total lost samples (estimate)
  uint32_t gapMaxUs;        // largest delay
  uint32_t gapByAct[6];     // by program activity at the time (see setActivity)
};

bool begin(uint8_t inPin, uint8_t outPin);
void setInvert(bool invIn, bool invOut);
void setOutputInverted(bool hwInverted);  // output through an NPN (open collector)
bool startRecord(uint32_t rate);
bool startPlay(uint32_t rate);   // fill the buffer with ringWrite() first
void setEof();                   // playback: no more data will come
void stop();
Mode mode();
Stats stats();
uint8_t inputLevel();            // current MT OUT level (diagnostics)
// Diagnostics: current activity of the main program
// 0 other, 1 SD write, 2 display, 3 web page, 4 SD read, 5 serial
void setActivity(uint8_t a);

void ringReset();
size_t ringUsed();
size_t ringFree();
size_t ringRead(uint8_t* dst, size_t n);
size_t ringWrite(const uint8_t* src, size_t n);

}  // namespace tape
