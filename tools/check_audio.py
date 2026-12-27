#!/usr/bin/env python3
"""Wertet eine Tonaufnahme aus: check_audio.py DATEI.raw [Abtastrate] [Bilder.png]

Aufnehmen ohne Lautsprecher: SDL_AUDIO_DRIVER=disk SDL_AUDIO_DISK_OUTPUT_FILE=<Datei> SDL_AUDIO_DEVICE_SAMPLE_FRAMES=882 tools/run_game.sh foto 60
(882: SDL nimmt dann genau alle 20 ms Ton ab. Mit den ueblichen 1024 rundet es auf 23 ms und laeuft 1 % zu schnell.)
Format: 44100 Hz, 16 Bit, Stereo, little-endian. Dazu WIICOMPILED_AUDIO_TRACE=1: das Protokoll meldet jede leere Warteschlange. Meldet je 5 s Lautstaerke, Uebersteuerung, Luecken und Spruenge.
Eine Luecke ist genau 0 auf beiden Kanaelen, 0,2 bis 200 ms lang, mitten in lautem Ton: ein Zeichen fuer Aussetzer."""
import sys
import numpy as np


def luecken(x, rate, laut=300):
    """Anfaenge (s) und Laengen (ms) von Nullstrecken, vor und nach denen es laut ist"""
    still = np.concatenate(([0], (np.abs(x).max(axis=1) == 0).astype(np.int8), [0]))
    k = np.flatnonzero(np.diff(still)); r, n = [], rate // 50
    for a, b in zip(k[::2], k[1::2]):
        if not rate // 5000 <= b - a <= rate // 5 or a < n or b + n > len(x): continue
        if min(np.abs(x[a - n:a]).max(), np.abs(x[b:b + n]).max()) >= laut: r.append((a / rate, (b - a) * 1000 / rate))
    return r


def bericht(x, rate, fenster=5):
    l = luecken(x, rate); z = []
    for i in range(0, len(x) - rate // 2, fenster * rate):
        t = x[i:i + fenster * rate].astype(np.float64); s = i / rate
        z.append((s, *np.sqrt((t ** 2).mean(axis=0)), np.abs(t).max(), float((np.abs(t) >= 32767).mean() * 100),
                  sum(s <= a < s + fenster for a, _ in l), int((np.abs(np.diff(t, axis=0)) > 20000).sum())))
    return z, l


if __name__ == "__main__":
    rate = int(sys.argv[2]) if len(sys.argv) > 2 else 44100
    x = np.fromfile(sys.argv[1], "<i2"); x = x[:len(x) // 2 * 2].reshape(-1, 2)
    print(f"{len(x) / rate:.1f} s bei {rate} Hz")
    z, l = bericht(x, rate)
    print("    ab s  links rechts Spitze  voll%  Luecken Spruenge")
    for q in z: print("%8.0f %6.0f %6.0f %6.0f %6.2f %8d %8d" % q)
    print("Luecken gesamt:", len(l), [f"{a:.2f}s/{b:.1f}ms" for a, b in l[:12]])
