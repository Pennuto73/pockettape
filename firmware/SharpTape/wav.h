// Lettura/scrittura minima di file WAV PCM. Nessuna dipendenza da Arduino,
// cosi' puo' essere testato anche sul PC (vedi test/test_wav.cpp).
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

struct WavInfo {
  uint32_t sampleRate = 0;
  uint16_t channels = 0;
  uint16_t bits = 0;
  uint16_t blockAlign = 0;   // byte per frame
  uint32_t dataOffset = 0;
  uint32_t dataSize = 0;     // byte
};

static inline uint16_t wavRd16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static inline uint32_t wavRd32(const uint8_t* p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static inline void wavWr16(uint8_t* p, uint16_t v) { p[0] = v & 0xFF; p[1] = v >> 8; }
static inline void wavWr32(uint8_t* p, uint32_t v) {
  p[0] = v & 0xFF; p[1] = (v >> 8) & 0xFF; p[2] = (v >> 16) & 0xFF; p[3] = v >> 24;
}

// Header di 44 byte per WAV PCM 8 bit mono.
// dataBytes = lunghezza dei dati; se dispari va aggiunto un byte di padding
// dopo i dati (incluso nel RIFF size, come da specifica).
static inline void wavMakeHeader(uint8_t h[44], uint32_t rate, uint32_t dataBytes) {
  uint32_t pad = dataBytes & 1;
  memcpy(h, "RIFF", 4);
  wavWr32(h + 4, 36 + dataBytes + pad);
  memcpy(h + 8, "WAVEfmt ", 8);
  wavWr32(h + 16, 16);       // dimensione chunk fmt
  wavWr16(h + 20, 1);        // PCM
  wavWr16(h + 22, 1);        // mono
  wavWr32(h + 24, rate);
  wavWr32(h + 28, rate);     // byte/s
  wavWr16(h + 32, 1);        // block align
  wavWr16(h + 34, 8);        // bit
  memcpy(h + 36, "data", 4);
  wavWr32(h + 40, dataBytes);
}

// F deve offrire: size_t read(uint8_t*, size_t); bool seek(uint32_t); size_t size();
template <class F>
bool wavParse(F& f, WavInfo& w) {
  uint8_t b[16];
  const size_t fsize = f.size();
  if (!f.seek(0) || f.read(b, 12) != 12) return false;
  if (memcmp(b, "RIFF", 4) != 0 || memcmp(b + 8, "WAVE", 4) != 0) return false;
  uint32_t pos = 12;
  bool haveFmt = false;
  while ((size_t)pos + 8 <= fsize) {
    if (!f.seek(pos) || f.read(b, 8) != 8) return false;
    uint32_t len = wavRd32(b + 4);
    pos += 8;
    if (memcmp(b, "fmt ", 4) == 0) {
      if (len < 16 || f.read(b, 16) != 16) return false;
      uint16_t fmt = wavRd16(b);
      w.channels = wavRd16(b + 2);
      w.sampleRate = wavRd32(b + 4);
      w.blockAlign = wavRd16(b + 12);
      w.bits = wavRd16(b + 14);
      if (fmt != 1 && fmt != 0xFFFE) return false;  // solo PCM intero
      haveFmt = true;
    } else if (memcmp(b, "data", 4) == 0) {
      if (!haveFmt) return false;
      w.dataOffset = pos;
      uint32_t avail = (uint32_t)(fsize - pos);
      // len 0 / 0xFFFFFFFF = file scritto in streaming: usa fino a fine file
      w.dataSize = (len == 0 || len > avail) ? avail : len;
      if (w.channels < 1 || w.channels > 8) return false;
      if (w.bits != 8 && w.bits != 16 && w.bits != 24 && w.bits != 32) return false;
      if (w.blockAlign != w.channels * (w.bits / 8)) return false;
      if (w.sampleRate < 1000 || w.sampleRate > 384000) return false;
      w.dataSize -= w.dataSize % w.blockAlign;
      return true;
    }
    if (len > fsize) return false;
    pos += len + (len & 1);
  }
  return false;
}

// Campione del primo canale, portato su scala 16 bit con segno.
static inline int16_t wavSample(const uint8_t* frame, uint16_t bits) {
  switch (bits) {
    case 8:  return (int16_t)(((int)frame[0] - 128) * 256);
    case 16: return (int16_t)wavRd16(frame);
    case 24: return (int16_t)wavRd16(frame + 1);
    default: return (int16_t)wavRd16(frame + 2);
  }
}

// Converte l'audio in livello logico 0/1 con isteresi attorno allo zero.
struct WavSlicer {
  int16_t hyst;
  uint8_t level = 0;
  explicit WavSlicer(int16_t h = 3000) : hyst(h) {}
  uint8_t feed(int16_t s) {
    if (s > hyst) level = 1;
    else if (s < -hyst) level = 0;
    return level;
  }
};
