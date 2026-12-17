#!/usr/bin/env python3
"""Analizza un WAV registrato da PocketTape (o qualsiasi WAV di nastro Sharp o TI-74).

Mostra la durata, i blocchi di segnale separati da silenzi e l'istogramma
delle durate dei semiperiodi: con un segnale pulito si vedono due picchi netti
(es. ~125 us = 4 kHz e ~250 us = 2 kHz per la famiglia PC-12xx/13xx/14xx).

Uso:  python3 analizza_wav.py REC_0001.WAV [--isteresi 3000]
Solo libreria standard.
"""
import argparse
import struct
import sys
import wave
from collections import Counter


def leggi_livelli(path, isteresi):
    with wave.open(path, "rb") as w:
        ch, sw, rate, n = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()
        raw = w.readframes(n)
    step = ch * sw
    livelli = bytearray(n)
    lv = 0
    for i in range(n):
        off = i * step
        if sw == 1:
            s = (raw[off] - 128) * 256
        else:  # prendi i 16 bit piu' significativi del primo canale
            s = struct.unpack_from("<h", raw, off + sw - 2)[0]
        if s > isteresi:
            lv = 1
        elif s < -isteresi:
            lv = 0
        livelli[i] = lv
    return livelli, rate


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("wav")
    ap.add_argument("--isteresi", type=int, default=3000, help="soglia su scala 16 bit (default 3000)")
    ap.add_argument("--silenzio-ms", type=float, default=20, help="pausa minima tra blocchi (default 20 ms)")
    a = ap.parse_args()

    livelli, rate = leggi_livelli(a.wav, a.isteresi)
    us = 1e6 / rate
    fronti = [i for i in range(1, len(livelli)) if livelli[i] != livelli[i - 1]]
    print(f"File: {a.wav}")
    print(f"Durata: {len(livelli) / rate:.2f} s a {rate} Hz, fronti: {len(fronti)}")
    if len(fronti) < 2:
        print("Nessun segnale trovato: controlla i collegamenti (MT OUT -> GPIO) e il partitore.")
        return 1

    # blocchi separati da silenzio
    soglia = a.silenzio_ms * 1000 / us
    blocchi, inizio = [], fronti[0]
    for p, q in zip(fronti, fronti[1:]):
        if q - p > soglia:
            blocchi.append((inizio, p))
            inizio = q
    blocchi.append((inizio, fronti[-1]))
    print(f"\nBlocchi di segnale: {len(blocchi)}")
    for k, (s, e) in enumerate(blocchi, 1):
        print(f"  {k:2d}: da {s / rate:7.3f} s a {e / rate:7.3f} s  ({(e - s) / rate:6.3f} s)")

    # istogramma dei semiperiodi (in us, arrotondati al campione)
    semi = [(q - p) * us for p, q in zip(fronti, fronti[1:]) if q - p <= soglia]
    hist = Counter(round(d / 10) * 10 for d in semi)
    tot = len(semi)
    print(f"\nSemiperiodi (us, gruppi da 10 us), totale {tot}:")
    massimo = max(hist.values())
    for d in sorted(hist):
        c = hist[d]
        if c / tot < 0.002:
            continue
        freq = 1e6 / (2 * d) if d else 0
        print(f"  {d:5d} us (~{freq:6.0f} Hz) {c:8d} {'#' * max(1, int(50 * c / massimo))}")
    print("\nDue picchi stretti = segnale pulito. Picchi larghi o sparsi = disturbi o problemi di livello.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
