// Test sul PC della parte WAV del firmware:  g++ -std=c++11 -I../firmware/SharpTape test_wav.cpp && ./a.out
// Simula il percorso completo:  WAV "esterno" -> slicer (PLAY) -> livelli -> WAV registrato (REC)
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
#include "wav.h"

struct MemFile {
  std::vector<uint8_t> d;
  size_t p = 0;
  size_t size() { return d.size(); }
  bool seek(uint32_t pos) { if (pos > d.size()) return false; p = pos; return true; }
  size_t read(uint8_t* b, size_t n) {
    size_t k = std::min(n, d.size() - p);
    std::copy(d.begin() + p, d.begin() + p + k, b);
    p += k;
    return k;
  }
};

// Onda tipo FSK Sharp: bit 1 = 8 cicli a 4 kHz, bit 0 = 4 cicli a 2 kHz (2 ms per bit)
static std::vector<int> fskHalfPeriodsUs(const std::vector<int>& bits) {
  std::vector<int> hp;
  for (int b : bits) for (int i = 0; i < (b ? 16 : 8); i++) hp.push_back(b ? 125 : 250);
  return hp;
}

// WAV 16 bit stereo, sinusoidale-ish (per verificare lo slicer), con chunk extra "LIST"
static MemFile makeWav16(const std::vector<int>& halfUs, uint32_t rate) {
  std::vector<int16_t> s;
  double t = 0;
  for (size_t i = 0; i < halfUs.size(); i++) {
    double end = t + halfUs[i] * 1e-6;
    double sign = (i % 2) ? -1 : 1;
    while ((double)s.size() / rate < end) {
      double ph = ((double)s.size() / rate - t) / (end - t);
      s.push_back((int16_t)(sign * 20000 * std::sin(M_PI * ph)));
    }
    t = end;
  }
  MemFile f;
  auto put = [&](const void* p, size_t n) { const uint8_t* b = (const uint8_t*)p; f.d.insert(f.d.end(), b, b + n); };
  auto u32 = [&](uint32_t v) { uint8_t b[4]; wavWr32(b, v); put(b, 4); };
  auto u16 = [&](uint16_t v) { uint8_t b[2]; wavWr16(b, v); put(b, 2); };
  uint32_t dataBytes = s.size() * 4;
  put("RIFF", 4); u32(4 + 26 + 24 + 8 + dataBytes); put("WAVE", 4);
  put("LIST", 4); u32(5); put("abcde", 5); f.d.push_back(0);   // chunk dispari + padding
  put("fmt ", 4); u32(16); u16(1); u16(2); u32(rate); u32(rate * 4); u16(4); u16(16);
  put("data", 4); u32(dataBytes);
  for (int16_t v : s) { u16((uint16_t)v); u16((uint16_t)(-v)); }  // R invertito: deve essere ignorato
  return f;
}

// Misura le durate tra i fronti di una sequenza di livelli
static std::vector<double> edgesUs(const std::vector<uint8_t>& lv, uint32_t rate) {
  std::vector<double> out;
  size_t last = 0;
  for (size_t i = 1; i < lv.size(); i++)
    if (lv[i] != lv[i - 1]) { if (last) out.push_back((i - last) * 1e6 / rate); last = i; }
  return out;
}

int main() {
  std::vector<int> bits;
  for (int i = 0; i < 40; i++) bits.push_back(1);                 // leader
  uint8_t data[] = {0x5A, 0x00, 0xFF, 0x13};
  for (uint8_t d : data) for (int nib = 0; nib < 2; nib++) {
    bits.push_back(0);
    for (int k = 0; k < 4; k++) bits.push_back((d >> (nib * 4 + k)) & 1);
    for (int k = 0; k < 5; k++) bits.push_back(1);
  }
  std::vector<int> hp = fskHalfPeriodsUs(bits);

  for (uint32_t rate : {44100u, 48000u, 22050u}) {
    MemFile f = makeWav16(hp, rate);
    WavInfo w;
    assert(wavParse(f, w));
    assert(w.channels == 2 && w.bits == 16 && w.sampleRate == rate && w.blockAlign == 4);

    // PLAY: WAV -> livelli
    f.seek(w.dataOffset);
    std::vector<uint8_t> raw(w.dataSize);
    assert(f.read(raw.data(), raw.size()) == raw.size());
    WavSlicer sl(3000);
    std::vector<uint8_t> lv;
    for (size_t i = 0; i < raw.size(); i += w.blockAlign) lv.push_back(sl.feed(wavSample(&raw[i], w.bits)));

    std::vector<double> e = edgesUs(lv, rate);
    double tol = 1e6 / rate + 1;  // +-1 campione
    size_t bad = 0;
    for (size_t i = 0; i + 2 < e.size(); i++)
      if (std::fabs(e[i] - hp[i]) > tol) bad++;
    printf("rate %u: %zu semiperiodi, %zu fuori tolleranza (+-%.1f us)\n", rate, e.size(), bad, tol);
    assert(e.size() + 3 >= hp.size() && bad == 0);

    // REC: livelli -> WAV 8 bit mono -> rilettura
    MemFile r;
    r.d.resize(44);
    for (uint8_t v : lv) r.d.push_back(v ? 0xC0 : 0x40);
    uint32_t n = lv.size();
    if (n & 1) r.d.push_back(0x40);
    wavMakeHeader(r.d.data(), rate, n);
    WavInfo w2;
    assert(wavParse(r, w2));
    assert(w2.channels == 1 && w2.bits == 8 && w2.dataSize == n && w2.dataOffset == 44);
    WavSlicer sl2(3000);
    for (uint32_t i = 0; i < n; i++) assert(sl2.feed(wavSample(&r.d[44 + i], 8)) == lv[i]);
  }

  // File non validi
  MemFile bad;
  bad.d = {'R', 'I', 'F', 'F', 0, 0, 0, 0, 'A', 'V', 'I', ' '};
  WavInfo w;
  assert(!wavParse(bad, w));
  MemFile empty;
  assert(!wavParse(empty, w));

  printf("OK: tutti i test superati\n");
  return 0;
}
