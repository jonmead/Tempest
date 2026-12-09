#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Replace the HA1UV Tempest P003U text font bitmaps with a local typeface."""
import argparse
from functools import lru_cache
from hashlib import sha256
from pathlib import Path
from struct import unpack_from
import unicodedata

from PIL import Image, ImageDraw, ImageFont


FLASH_BASE = 0x4000
P003U_SHA256 = '357aba015e97891c0e777cdf21c5e3819e7b5d688bfb7cf659865257ae3e082f'
STOCK_SHA256 = 'a56e1ab1fcecfa59a3bced3835afe4cae435abbc0ef5cf3214e70e54ddb076a0'
MONOSPACED = (0x40119, 0x4024D, 0x40265, 0x4026B)
PROPORTIONAL = (0x402A5, 0x4037D, 0x403C9, 0x403CF)

# These are all stock emWin text font descriptors in this image. Keep their
# advance widths and line heights so the stock dialog layouts still fit.
FONTS = {
    0x68308: 550,
    0x68928: 550,
    0x69558: 600,
    0x69E70: 500,
    0x6A580: 500,
    0x6B020: 450,
    0x6BAA8: 650,
    0x6CA78: 450,
    0x6DAC0: 650,
    0x6EDC0: 500,
    0x6FD28: 500,
}
SUPERSAMPLE = 8


def glyphs_by_slot(image, descriptor):
    """Yield the mapped characters and their existing bitmap slots."""
    offset = descriptor - FLASH_BASE
    renderer = unpack_from('<4I', image, offset)
    height = image[offset + 24]
    info, = unpack_from('<I', image, offset + 28)
    if renderer == PROPORTIONAL:
        while info:
            first, last, chars, info = unpack_from('<HHII', image, info - FLASH_BASE)
            for code in range(first, last + 1):
                entry = chars - FLASH_BASE + 8 * (code - first)
                width, _, stride, _, address = unpack_from('<4BI', image, entry)
                yield chr(code), address, width, height, stride
        return

    if renderer != MONOSPACED:
        raise ValueError(f'Unexpected font renderer at {descriptor:#x}')
    bitmap, extended, mapping, first, last, width, _, stride = unpack_from(
        '<IIIHHBBB', image, info - FLASH_BASE
    )
    size = height * stride
    for code in range(first, min(last, 0x7E) + 1):
        yield chr(code), bitmap + (code - first) * size, width, height, stride

    if mapping:
        low, high, entries = unpack_from('<HHI', image, mapping - FLASH_BASE)
        for code in range(max(low, 0xA0), high + 1):
            index, accent = unpack_from('<hh', image, entries - FLASH_BASE + 4 * (code - low))
            if index <= last - first:
                continue
            char = chr(code)
            if accent != -1:
                # The stock renderer combines this short glyph with a
                # separate accent. Fit the replacement base into its original box.
                char = unicodedata.normalize('NFD', char)[0]
                if char == 'i':
                    char = 'ı'
            yield char, extended + index * size, width, height, stride


def ink_box(bitmap, width, height, stride):
    columns = set()
    rows = set()
    for y in range(height):
        for x in range(width):
            if bitmap[y * stride + x // 8] & (0x80 >> (x % 8)):
                rows.add(y)
                columns.add(x)
    if rows:
        return min(columns), min(rows), max(columns) + 1, max(rows) + 1
    return None


def font_rasterizer(path):
    from fontTools.ttLib import TTFont
    with TTFont(path, lazy=True) as source:
        codepoints = frozenset(source.getBestCmap())
        axes = tuple(source['fvar'].axes) if 'fvar' in source else ()

    @lru_cache(maxsize=None)
    def get_font(weight):
        font = ImageFont.truetype(str(path), 32 * SUPERSAMPLE)
        values = {'opsz': 0, 'wght': weight}
        if axes:
            font.set_variation_by_axes([
                min(axis.maxValue, max(axis.minValue, values.get(axis.axisTag, axis.defaultValue)))
                for axis in axes
            ])
        return font

    @lru_cache(maxsize=None)
    def rasterize(char, weight):
        if ord(char) not in codepoints:
            return None
        font = get_font(weight)
        x0, y0, x1, y1 = font.getbbox(char, anchor='ls')
        if x1 <= x0 or y1 <= y0:
            return None
        mask = Image.new('L', (x1 - x0, y1 - y0))
        ImageDraw.Draw(mask).text((-x0, -y0), char, font=font, fill=255, anchor='ls')
        box = mask.getbbox()
        return mask.crop(box) if box else None

    return rasterize


def render_slot(char, bitmap, width, height, stride, rasterize, weight):
    box = ink_box(bitmap, width, height, stride)
    if box is None:
        return bitmap
    mask = rasterize(char, weight)
    if mask is None:
        return bitmap

    left, top, right, bottom = box
    # Keep the stock line position and fit the outline within the existing cell.
    target_height = bottom - top
    target_width = min(right - left, max(1, round(mask.width * target_height / mask.height)))
    left += (right - left - target_width) // 2
    mask = mask.resize((target_width, target_height), Image.Resampling.LANCZOS)
    rows = bytearray(height * stride)
    pixels = mask.load()
    for y in range(target_height):
        for x in range(target_width):
            if pixels[x, y] >= 112:
                column = left + x
                rows[(top + y) * stride + column // 8] |= 0x80 >> (column % 8)
    if not any(rows):
        raise ValueError(f'Glyph {char!r} lost all pixels in a {width}x{height} cell')
    return bytes(rows)


def replace_fonts(image, path):
    if sha256(image).hexdigest() not in (STOCK_SHA256, P003U_SHA256):
        raise ValueError('Input must be the verified stock HA1UV or Tempest P003U image')
    rasterize = font_rasterizer(path)
    patched = bytearray(image)
    replacements = {}
    for descriptor, weight in FONTS.items():
        for char, address, width, height, stride in glyphs_by_slot(image, descriptor):
            start = address - FLASH_BASE
            end = start + height * stride
            if not (0 < width <= 8 * stride and 0x67C14 <= address < end + FLASH_BASE <= 0x70730):
                raise ValueError(f'Unexpected glyph bitmap at {address:#x}')
            glyph = image[start:end]
            replacement = render_slot(char, glyph, width, height, stride, rasterize, weight)
            if start in replacements and replacements[start] != replacement:
                raise ValueError(f'Conflicting glyphs share bitmap {address:#x}')
            replacements[start] = replacement

    previous_end = 0
    changed = 0
    for start, bitmap in sorted(replacements.items()):
        end = start + len(bitmap)
        if start < previous_end:
            raise ValueError(f'Overlapping glyph at {start + FLASH_BASE:#x}')
        previous_end = end
        if bitmap != image[start:end]:
            patched[start:end] = bitmap
            changed += 1
    return bytes(patched), changed


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('firmware', type=Path, help='verified stock HA1UV or P003U firmware')
    parser.add_argument('font', type=Path, help='local OpenType or TrueType font file')
    parser.add_argument('output', type=Path, help='new firmware image')
    args = parser.parse_args()
    result, changed = replace_fonts(args.firmware.read_bytes(), args.font)
    with args.output.open('xb') as output:
        output.write(result)
    print(f'{args.output}: {changed} glyph bitmaps changed across {len(FONTS)} fonts')
    print(f'SHA-256: {sha256(result).hexdigest()}')


if __name__ == '__main__':
    main()

