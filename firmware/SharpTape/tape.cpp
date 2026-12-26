#include "tape.h"
#include "esp_timer.h"
#include "soc/gpio_reg.h"
#include "soc/soc.h"

namespace tape {

static constexpr uint32_t TIMER_HZ = 40000000;  // 80 MHz APB / 2
static constexpr uint32_t RING_SIZE = 65536;    // ~1.5 s at 44.1 kHz
static constexpr uint32_t RING_MASK = RING_SIZE - 1;

static uint8_t s_ring[RING_SIZE];
static volatile uint32_t s_head = 0;  // written by the producer
static volatile uint32_t s_tail = 0;  // written by the consumer

static hw_timer_t* s_timer = nullptr;
static uint32_t s_timerHz = TIMER_HZ;   // corrected by the calibration in begin()
static uint8_t s_inPin = 0, s_outPin = 0;
static uint32_t s_inMask = 0, s_outMask = 0;
static volatile uint8_t s_invIn = 0, s_invOut = 0;
static volatile uint8_t s_hwInvOut = 0;   // 1 = output through an NPN (inverts the signal)

static volatile Mode s_mode = IDLE;
static volatile bool s_primed, s_started, s_eof, s_done;
static volatile uint8_t s_last, s_preLevel;
static volatile uint32_t s_samples, s_edges, s_lastEdgeSample, s_overruns, s_underruns;
static volatile uint32_t s_periodNs, s_maxJitterNs, s_isrCount, s_elapsedUs;
static volatile int64_t s_prevUs, s_firstUs;
static volatile uint8_t s_act = 0;
static volatile uint32_t s_gaps, s_gapLost, s_gapMaxUs, s_gapByAct[6];

// Logic level v on the pocket's line (compensates for the NPN, if any, and the "invert" option)
static inline void IRAM_ATTR writeOut(uint8_t v) {
  if (v ^ s_invOut ^ s_hwInvOut) REG_WRITE(GPIO_OUT_W1TS_REG, s_outMask);
  else REG_WRITE(GPIO_OUT_W1TC_REG, s_outMask);
}

// Idle: GPIO low (with the NPN: transistor off, pocket line high)
static inline void IRAM_ATTR writeIdle() { REG_WRITE(GPIO_OUT_W1TC_REG, s_outMask); }

static inline uint8_t IRAM_ATTR readIn() {
  return (uint8_t)(((REG_READ(GPIO_IN_REG) & s_inMask) ? 1 : 0) ^ s_invIn);
}

static void ARDUINO_ISR_ATTR onTimer() {
  // --- measurement of the interrupt regularity (diagnostics) ---
  int64_t now = esp_timer_get_time();
  if (s_isrCount == 0) {
    s_firstUs = now;
  } else {
    int32_t dtNs = (int32_t)(now - s_prevUs) * 1000;
    if (s_mode != IDLE && dtNs > (int32_t)(s_periodNs + s_periodNs / 2)) {
      s_gaps++;
      s_gapLost += (uint32_t)(dtNs + (int32_t)s_periodNs / 2) / s_periodNs - 1;
      uint32_t us = (uint32_t)dtNs / 1000;
      if (us > s_gapMaxUs) s_gapMaxUs = us;
      s_gapByAct[s_act < 6 ? s_act : 0]++;
    }
    int32_t errNs = (int32_t)(now - s_prevUs) * 1000 - (int32_t)s_periodNs;
    if (errNs < 0) errNs = -errNs;
    if ((uint32_t)errNs > s_maxJitterNs) s_maxJitterNs = errNs;
    s_elapsedUs = (uint32_t)(now - s_firstUs);
  }
  s_prevUs = now;
  s_isrCount++;

  if (s_mode == RECORD) {
    uint8_t v = readIn();
    if (!s_started) {
      if (!s_primed) { s_last = v; s_primed = true; return; }
      if (v == s_last) return;             // waiting for the first edge
      s_started = true;
      s_preLevel = s_last;
    }
    if (v != s_last) {
      s_edges++;
      s_lastEdgeSample = s_samples;
      s_last = v;
    }
    uint32_t h = s_head;
    if (h - s_tail >= RING_SIZE) {
      s_overruns++;
    } else {
      s_ring[h & RING_MASK] = v;
      s_head = h + 1;
    }
    s_samples++;
  } else if (s_mode == PLAY) {
    uint32_t t = s_tail;
    if (t != s_head) {
      writeOut(s_ring[t & RING_MASK]);
      s_tail = t + 1;
      s_samples++;
    } else if (s_eof) {
      s_done = true;
      writeIdle();
    } else {
      s_underruns++;
    }
  }
}

static void calibrate();

bool begin(uint8_t inPin, uint8_t outPin) {
  s_inPin = inPin;
  s_outPin = outPin;
  s_inMask = 1UL << inPin;
  s_outMask = 1UL << outPin;
  pinMode(s_inPin, INPUT);
  pinMode(s_outPin, OUTPUT);
  writeIdle();
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  s_timer = timerBegin(TIMER_HZ);
  if (!s_timer) return false;
  timerStop(s_timer);
  timerAttachInterrupt(s_timer, &onTimer);
#else
  s_timer = timerBegin(0, 80000000 / TIMER_HZ, true);
  if (!s_timer) return false;
  timerAttachInterrupt(s_timer, &onTimer, false);
#endif
  calibrate();
  return true;
}

void setInvert(bool invIn, bool invOut) {
  s_invIn = invIn ? 1 : 0;
  s_invOut = invOut ? 1 : 0;
  if (s_mode == IDLE) writeIdle();
}

static void resetCounters(uint32_t rate) {
  s_primed = s_started = s_eof = s_done = false;
  s_last = s_preLevel = 0;
  s_samples = s_edges = s_lastEdgeSample = s_overruns = s_underruns = 0;
  s_maxJitterNs = s_isrCount = s_elapsedUs = 0;
  s_prevUs = s_firstUs = 0;
  s_periodNs = 1000000000UL / rate;
  s_gaps = s_gapLost = s_gapMaxUs = 0;
  for (auto& g : s_gapByAct) g = 0;
}

static void startTimer(uint32_t rate) {
  uint32_t ticks = (s_timerHz + rate / 2) / rate;
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  timerWrite(s_timer, 0);
  timerAlarm(s_timer, ticks, true, 0);
  timerStart(s_timer);
#else
  timerWrite(s_timer, 0);
  timerAlarmWrite(s_timer, ticks, true);
  timerAlarmEnable(s_timer);
#endif
}

static void stopTimer() {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  timerStop(s_timer);
#else
  timerAlarmDisable(s_timer);
#endif
}

// Measures the actual timer rate (the source clock can change between core
// versions) and corrects s_timerHz if it is off by more than 1%.
static void calibrate() {
  const uint32_t rate = 10000;
  resetCounters(rate);   // IDLE mode: the interrupt only measures
  startTimer(rate);
  delay(200);
  stopTimer();
  float eff = stats().effectiveRate;
  if (eff > rate * 0.2f) {
    float k = eff / rate;
    if (k < 0.99f || k > 1.01f) s_timerHz = (uint32_t)(TIMER_HZ * k);
  }
  Serial.printf("Timer: %.0f Hz measured for %u nominal, timer clock %u Hz\n", eff, (unsigned)rate,
                (unsigned)s_timerHz);
}

bool startRecord(uint32_t rate) {
  if (!s_timer || s_mode != IDLE) return false;
  ringReset();
  resetCounters(rate);
  s_mode = RECORD;
  startTimer(rate);
  return true;
}

bool startPlay(uint32_t rate) {
  if (!s_timer || s_mode != IDLE) return false;
  resetCounters(rate);   // does not clear the buffer: it has already been filled
  s_mode = PLAY;
  startTimer(rate);
  return true;
}

void setEof() { s_eof = true; }

void setOutputInverted(bool hwInverted) { s_hwInvOut = hwInverted ? 1 : 0; }

void stop() {
  if (s_timer) stopTimer();
  s_mode = IDLE;
  writeIdle();
}

Mode mode() { return s_mode; }

Stats stats() {
  Stats st;
  st.samples = s_samples;
  st.edges = s_edges;
  st.lastEdgeSample = s_lastEdgeSample;
  st.overruns = s_overruns;
  st.underruns = s_underruns;
  st.maxJitterUs = (s_maxJitterNs + 500) / 1000;
  uint32_t n = s_isrCount, el = s_elapsedUs;
  st.effectiveRate = (n > 1 && el > 0) ? (float)(n - 1) * 1e6f / (float)el : 0.0f;
  st.started = s_started;
  st.done = s_done;
  st.preLevel = s_preLevel;
  st.gaps = s_gaps;
  st.gapLost = s_gapLost;
  st.gapMaxUs = s_gapMaxUs;
  for (int i = 0; i < 6; i++) st.gapByAct[i] = s_gapByAct[i];
  return st;
}

uint8_t inputLevel() { return readIn(); }

void setActivity(uint8_t a) { s_act = a; }

void ringReset() { s_head = 0; s_tail = 0; }
size_t ringUsed() { return (size_t)(s_head - s_tail); }
size_t ringFree() { return RING_SIZE - ringUsed(); }

size_t ringRead(uint8_t* dst, size_t n) {
  uint32_t t = s_tail;
  size_t avail = (size_t)(s_head - t);
  if (n > avail) n = avail;
  for (size_t i = 0; i < n; i++) dst[i] = s_ring[(t + i) & RING_MASK];
  s_tail = t + n;
  return n;
}

size_t ringWrite(const uint8_t* src, size_t n) {
  uint32_t h = s_head;
  size_t space = RING_SIZE - (size_t)(h - s_tail);
  if (n > space) n = space;
  for (size_t i = 0; i < n; i++) s_ring[(h + i) & RING_MASK] = src[i];
  s_head = h + n;
  return n;
}

}  // namespace tape
