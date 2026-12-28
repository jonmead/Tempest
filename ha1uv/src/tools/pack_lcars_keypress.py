#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Pack the supplied TrekCore Keypress 3 recording for the stock keypad PWM."""
from pathlib import Path
from struct import iter_unpack
from subprocess import check_output
import os
import sys

FLASH_BASE = 0x4000
KEYPRESS_ADDRESS = 0x7FDB4
TAHOMA_KEYPRESS_ADDRESS = 0x6DAE4  # ASCII bitmap data superseded by the fixed Tahoma face
SAMPLE_RATE = 8000
LEADING_SILENCE = 240
SAMPLE_COUNT = 912
BITS_PER_SAMPLE = 5
PACKED_SIZE = ((SAMPLE_COUNT * BITS_PER_SAMPLE + 7) // 8 + 4) & ~3


def pack_samples(recording):
    pcm = check_output(["ffmpeg", "-v", "error", "-i", recording, "-map", "0:a:0",
                        "-ac", "1", "-ar", str(SAMPLE_RATE), "-f", "s16le", "-"])
    samples = [value for (value,) in iter_unpack("<h", pcm)]
    samples = samples[LEADING_SILENCE:LEADING_SILENCE + SAMPLE_COUNT]
    # The second tone is about 20 dB quieter than the opening. Raise it
    # gradually at the transition so it survives five-bit quantization.
    tail_start, fade = 48 * SAMPLE_RATE // 1000, 4 * SAMPLE_RATE // 1000
    samples = [sample * (1 + 2 * min(fade, max(0, i - tail_start)) / fade)
               for i, sample in enumerate(samples)]
    peak = max(map(abs, samples), default=0)
    if len(samples) != SAMPLE_COUNT or not peak:
        raise ValueError("Expected the complete TrekCore Keypress 3 sample")
    packed = bytearray((SAMPLE_COUNT * BITS_PER_SAMPLE + 7) // 8 + 1)
    for i, sample in enumerate(samples):
        value = 16 + round(sample * 15 / peak)
        byte, shift = divmod(i * BITS_PER_SAMPLE, 8)
        packed[byte] |= (value << shift) & 0xff
        packed[byte + 1] |= value >> (8 - shift)
    return packed


if __name__ == "__main__":
    firmware = Path(sys.argv[1])
    samples = pack_samples(sys.argv[2])
    samples += b"\xff" * (-len(samples) % 4)
    image = firmware.read_bytes()
    if os.environ.get("TEMPEST_CUSTOM_FONT", "").startswith("tahoma:"):
        from replace_display_font import FONTS, glyphs_by_slot

        start = TAHOMA_KEYPRESS_ADDRESS
        end = start + len(samples)
        for face in FONTS:
            for _, address, _, height, stride in glyphs_by_slot(image, face):
                if address < end and start < address + height * stride:
                    raise ValueError("Keypress 3 sample overlaps an active display glyph")
        offset = start - FLASH_BASE
        firmware.write_bytes(image[:offset] + samples + image[offset + len(samples):])
    else:
        offset = KEYPRESS_ADDRESS - FLASH_BASE
        if len(image) > offset or KEYPRESS_ADDRESS + len(samples) > 0x80000:
            raise ValueError("Keypress 3 sample overlaps the firmware or font bank")
        firmware.write_bytes(image.ljust(offset, b"\xff") + samples)
    print("== LCARS Keypress 3 audio")
