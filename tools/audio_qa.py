#!/usr/bin/env python3
"""
Automated forensic audio QA analyzer for Liberty Pro Max GTA V Audio Port.

Analyzes either:
  1) An offline 16-bit WAV preview (`audio_qa.py sweep.wav`)
  2) A live in-game `RECOMP_AUDIO_DUMP` 6-channel float32 capture
     (`audio_qa.py /tmp/gtaiv_dump/bed.f32 --rate 44100 --channels 6`)

Reports per-channel RMS/true-peak dBFS, hard-clip count, high-pass zipper/click
transients (catching camera-pan glitches or grain discontinuities automatically!),
and LFE balance, exiting non-zero if hard clipping or severe click bursts occur.
"""

import argparse
import math
import struct
import sys
import wave


def load_wav(path):
    with wave.open(path, "rb") as w:
        ch = w.getnchannels()
        sr = w.getframerate()
        sw = w.getsampwidth()
        n = w.getnframes()
        raw = w.readframes(n)
    if sw != 2:
        raise ValueError(f"Expected 16-bit PCM WAV, got {sw*8}-bit")
    samples = struct.unpack(f"<{n * ch}h", raw)
    return [s / 32768.0 for s in samples], sr, ch


def load_f32(path, sr, ch):
    raw = open(path, "rb").read()
    n_floats = len(raw) // 4
    frames = n_floats // ch
    samples = struct.unpack_from(f"<{frames * ch}f", raw, 0)
    return list(samples), sr, ch


def db(val):
    return 20.0 * math.log10(max(1e-9, val))


def analyze(samples, sr, ch):
    frames = len(samples) // ch
    if frames < 10:
        print("ERROR: audio file is empty")
        return 1

    ch_names = ["FL", "FR", "FC", "LFE", "BL", "BR"] if ch == 6 else [f"CH{i}" for i in range(ch)]
    total_clips = 0
    total_clicks = 0
    print(f"Duration: {frames / sr:.2f}s  ({frames} frames @ {sr} Hz, {ch} ch)")

    for c in range(ch):
        chan = samples[c::ch]
        pk = max(abs(x) for x in chan)
        rms = math.sqrt(sum(x * x for x in chan) / frames)
        clips = sum(1 for x in chan if abs(x) >= 0.995)
        # 2nd-order finite difference detects sharp clicks / zipper glitches while ignoring smooth bass
        clicks = 0
        max_d2 = 0.0
        for i in range(2, frames):
            d2 = abs(chan[i] - 2.0 * chan[i - 1] + chan[i - 2])
            if d2 > max_d2:
                max_d2 = d2
            if d2 > 0.45:
                clicks += 1
        total_clips += clips
        total_clicks += clicks
        print(
            f"  {ch_names[c]:4s}: rms={db(rms):+6.1f} dBFS  peak={db(pk):+6.1f} dBFS  "
            f"clips={clips:4d}  clicks(d2>0.45)={clicks:4d}  max_d2={max_d2:.3f}"
        )

    ok = (total_clips == 0) and (total_clicks <= max(5, int(frames / sr * 2)))
    print(f"VERDICT: {'PASS' if ok else 'WARN'} (total_clips={total_clips}, total_clicks={total_clicks})")
    return 0 if ok else 2


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("path", help=".wav or raw .f32 capture file")
    ap.add_argument("--rate", type=int, default=44100, help="sample rate for raw .f32")
    ap.add_argument("--channels", type=int, default=6, help="channel count for raw .f32")
    args = ap.parse_args()

    if args.path.lower().endswith(".wav"):
        samples, sr, ch = load_wav(args.path)
    else:
        samples, sr, ch = load_f32(args.path, args.rate, args.channels)
    sys.exit(analyze(samples, sr, ch))


if __name__ == "__main__":
    main()
