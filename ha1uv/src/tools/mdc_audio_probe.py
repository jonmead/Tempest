#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Log 1200/1800 Hz tone candidates in captured HA1UV receive audio."""

import argparse
from array import array
from math import cos, pi, sqrt
import sys
import wave


TONE_BINS = {1200: (1150, 1200, 1250), 1800: (1750, 1800, 1850)}
WINDOW_MS = 8
MIN_RMS = 50


def tone_power(samples, coefficient):
    previous = older = 0.0
    for sample in samples:
        previous, older = sample + coefficient * previous - older, previous
    return max(0.0, previous**2 + older**2 - coefficient * previous * older)


def log_matches(audio, threshold, backoff_ms):
    channels = audio.getnchannels()
    sample_rate = audio.getframerate()
    if audio.getsampwidth() != 2 or sample_rate < 8000:
        raise ValueError("Expected 16-bit PCM WAV at 8 kHz or higher.")

    coefficients = {
        tone: [2 * cos(2 * pi * frequency / sample_rate) for frequency in bins]
        for tone, bins in TONE_BINS.items()
    }
    window = round(sample_rate * WINDOW_MS / 1000)
    backoff = round(sample_rate * backoff_ms / 1000)
    next_log = dict.fromkeys(TONE_BINS, 0)
    offset = 0
    found = 0

    while len(raw := audio.readframes(window)) == window * channels * 2:
        pcm = array("h", raw)
        if sys.byteorder == "big":
            pcm.byteswap()
        if channels == 1:
            samples = pcm
        else:
            samples = [sum(pcm[i:i + channels]) / channels for i in range(0, len(pcm), channels)]

        mean = sum(samples) / window
        centered = [sample - mean for sample in samples]
        rms = sqrt(sum(sample**2 for sample in centered) / window)
        if rms >= MIN_RMS:
            strength, tone = max(
                (2 * sqrt(max(tone_power(centered, coefficient) for coefficient in band)) / (window * rms), tone)
                for tone, band in coefficients.items()
            )
            if strength >= threshold and offset >= next_log[tone]:
                print(f"{offset / sample_rate:8.3f} s  {tone} Hz candidate  strength {strength:.2f}", flush=True)
                next_log[tone] = offset + backoff
                found += 1
        offset += window

    if not found:
        print("No 1200/1800 Hz tone candidates.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("audio", help="16-bit PCM WAV recording, or - to read WAV from stdin")
    parser.add_argument("--backoff-ms", type=int, default=250, help="minimum time between logs for each tone")
    parser.add_argument("--threshold", type=float, default=0.85, help="minimum tone amplitude divided by RMS")
    args = parser.parse_args()
    if args.backoff_ms < 0 or not 0 < args.threshold <= 2:
        parser.error("Backoff must be nonnegative and threshold must be in (0, 2].")

    try:
        with wave.open(sys.stdin.buffer if args.audio == "-" else args.audio, "rb") as audio:
            log_matches(audio, args.threshold, args.backoff_ms)
    except (ValueError, OSError, wave.Error, EOFError) as error:
        parser.exit(1, f"{error or 'Incomplete WAV header.'}\n")


if __name__ == "__main__":
    main()
