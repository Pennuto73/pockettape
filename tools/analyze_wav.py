#!/usr/bin/env python3
"""Analyze a WAV recorded by PocketTape (or any Sharp or TI-74 tape WAV).

Shows the duration, the signal blocks separated by silence, and the histogram
of the half-period durations: a clean signal shows two sharp peaks
(e.g. ~125 us = 4 kHz and ~250 us = 2 kHz for the PC-12xx/13xx/14xx family).

Usage:  python3 analyze_wav.py REC_0001.WAV [--hysteresis 3000]
Standard library only.
"""
import argparse
import struct
import sys
import wave
from collections import Counter


def read_levels(path, hysteresis):
    with wave.open(path, "rb") as w:
        ch, sw, rate, n = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()
        raw = w.readframes(n)
    step = ch * sw
    levels = bytearray(n)
    lv = 0
    for i in range(n):
        off = i * step
        if sw == 1:
            s = (raw[off] - 128) * 256
        else:  # take the 16 most significant bits of the first channel
            s = struct.unpack_from("<h", raw, off + sw - 2)[0]
        if s > hysteresis:
            lv = 1
        elif s < -hysteresis:
            lv = 0
        levels[i] = lv
    return levels, rate


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("wav")
    ap.add_argument("--hysteresis", type=int, default=3000, help="threshold on a 16-bit scale (default 3000)")
    ap.add_argument("--silence-ms", type=float, default=20, help="minimum gap between blocks (default 20 ms)")
    a = ap.parse_args()

    levels, rate = read_levels(a.wav, a.hysteresis)
    us = 1e6 / rate
    edges = [i for i in range(1, len(levels)) if levels[i] != levels[i - 1]]
    print(f"File: {a.wav}")
    print(f"Duration: {len(levels) / rate:.2f} s at {rate} Hz, edges: {len(edges)}")
    if len(edges) < 2:
        print("No signal found: check the wiring (pocket data output -> tape board IN -> GPIO3).")
        return 1

    # blocks separated by silence
    threshold = a.silence_ms * 1000 / us
    blocks, start = [], edges[0]
    for p, q in zip(edges, edges[1:]):
        if q - p > threshold:
            blocks.append((start, p))
            start = q
    blocks.append((start, edges[-1]))
    print(f"\nSignal blocks: {len(blocks)}")
    for k, (s, e) in enumerate(blocks, 1):
        print(f"  {k:2d}: from {s / rate:7.3f} s to {e / rate:7.3f} s  ({(e - s) / rate:6.3f} s)")

    # histogram of half-periods (in us, rounded to the sample)
    half = [(q - p) * us for p, q in zip(edges, edges[1:]) if q - p <= threshold]
    hist = Counter(round(d / 10) * 10 for d in half)
    tot = len(half)
    print(f"\nHalf-periods (us, 10 us bins), total {tot}:")
    peak = max(hist.values())
    for d in sorted(hist):
        c = hist[d]
        if c / tot < 0.002:
            continue
        freq = 1e6 / (2 * d) if d else 0
        print(f"  {d:5d} us (~{freq:6.0f} Hz) {c:8d} {'#' * max(1, int(50 * c / peak))}")
    print("\nTwo narrow peaks = clean signal. Wide or scattered peaks = noise or level problems.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
