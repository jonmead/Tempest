# SPDX-License-Identifier: GPL-3.0-or-later
"""Build proportional one-bit faces for the radio's existing font renderer."""
from heapq import heappop, heappush
from struct import pack, pack_into, unpack_from

from PIL import Image, ImageFont

from replace_display_font import FLASH_BASE, PROPORTIONAL, ink_box

# The compact labels and soft keys keep their stock bitmap faces.
FACES = (0x6FD28, 0x6B020, 0x6CA78, 0x6EDC0)
TYPEFACE_MAGIC = b'TPF1'
FIRST_CHAR, LAST_CHAR = 0x20, 0x7E


def mono_glyph(font, char):
    mask, (left, top) = font.getmask2(char, mode='1', anchor='ls')
    if not all(mask.size):
        return None
    bitmap = Image.frombytes('L', mask.size, bytes(mask))
    box = bitmap.getbbox()
    if box is None:
        return None
    return bitmap.crop(box), left + box[0], top + box[1]


def load_font(path, size, weight):
    font = ImageFont.truetype(str(path), size)
    if weight is not None:
        font.set_variation_by_axes([weight])
    return font


def ascii_entries(stock, props):
    while props:
        first, last, table, props = unpack_from('<HHII', stock, props - FLASH_BASE)
        if first <= FIRST_CHAR and LAST_CHAR <= last:
            start = table - FLASH_BASE + 8 * (FIRST_CHAR - first)
            return stock[start:start + 8 * (LAST_CHAR - FIRST_CHAR + 1)]
    raise ValueError('Expected a proportional face with a complete ASCII table')


def rasterize_face(font, codepoints, height, baseline, stock_digit_advance):
    masks = {code: mono_glyph(font, chr(code)) for code in range(FIRST_CHAR + 1, LAST_CHAR + 1)
             if code in codepoints}
    masks = {code: glyph for code, glyph in masks.items() if glyph}
    top = min(y for _, _, y in masks.values())
    bottom = max(y + mask.height for mask, _, y in masks.values())
    if bottom - top > height:
        return None
    baseline = max(-top, min(baseline, height - bottom))
    # Keep the digits on an even grid. Fit all ten at the same size and
    # weight, including the widest digit, before adding one blank column.
    digit_advance = max(stock_digit_advance, *(masks[ord(c)][0].width + 1 for c in '0123456789'))
    space = max(1, round(font.getlength(' ')))
    result = {FIRST_CHAR: (space, bytes(height * ((space + 7) // 8)))}
    for code, (mask, left, top) in masks.items():
        char = chr(code)
        if '0' <= char <= '9':
            advance = digit_advance
            x = (advance - mask.width) // 2
        else:
            x = max(0, left)
            # Preserve the font's advance on the pixel grid and keep the
            # rightmost ink clear of the next character's drawing area.
            advance = max(round(font.getlength(char)), x + mask.width + 1)
        stride = (advance + 7) // 8
        rows = bytearray(height * stride)
        pixels = mask.load()
        for y in range(mask.height):
            for column in range(mask.width):
                if pixels[column, y]:
                    pixel = x + column
                    rows[(baseline + top + y) * stride + pixel // 8] |= 0x80 >> (pixel % 8)
        result[code] = (advance, bytes(rows))
    return result


def pack_pixels(glyphs):
    """Join overlapping byte runs while keeping each full glyph addressable."""
    unique = sorted(set(glyphs), key=lambda pixels: (-len(pixels), pixels))
    runs = {i: pixels for i, pixels in enumerate(unique)
            if not any(pixels in earlier for earlier in unique[:i])}
    candidates = []

    def consider(left, right):
        suffix, prefix = runs[left], runs[right]
        shared = min(len(suffix), len(prefix)) - 1
        while shared and not prefix.startswith(suffix[-shared:]):
            shared -= 1
        if shared:
            heappush(candidates, (-shared, left, right))

    for left in runs:
        for right in runs:
            if left != right:
                consider(left, right)
    new = len(unique)
    while candidates and len(runs) > 1:
        negative, left, right = heappop(candidates)
        if left not in runs or right not in runs:
            continue
        runs[new] = runs.pop(left) + runs.pop(right)[-negative:]
        for other in runs:
            if other != new:
                consider(other, new)
                consider(new, other)
        new += 1
    return b''.join(runs.values())


def build_typeface_bank(stock, path, address, *, weight=None):
    from fontTools.ttLib import TTFont

    with TTFont(path, lazy=True) as source:
        codepoints = frozenset(source.getBestCmap())
    required = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 '
    if any(ord(char) not in codepoints for char in required):
        raise ValueError('The display typeface must cover English letters, digits, and space')

    bank = bytearray(pack('<4sI', TYPEFACE_MAGIC, len(FACES)) + bytes(8 * len(FACES)))
    glyphs = []
    for index, original in enumerate(FACES):
        offset = original - FLASH_BASE
        descriptor = stock[offset:offset + 32]
        if unpack_from('<4I', descriptor) != PROPORTIONAL:
            raise ValueError(f'Expected a proportional face at {original:#x}')
        height = descriptor[24]
        stock_props, = unpack_from('<I', descriptor, 28)
        entries = ascii_entries(stock, stock_props)
        width, _, stride, _, glyph = unpack_from('<4BI', entries, 8 * (ord('H') - FIRST_CHAR))
        _, top, _, baseline = ink_box(stock[glyph-FLASH_BASE:glyph-FLASH_BASE+height*stride],
                                       width, height, stride)
        digit_advance = entries[8 * (ord('0') - FIRST_CHAR) + 1]
        faces = [load_font(path, size, weight) for size in range(6, height+1)]
        faces.sort(key=lambda font: (abs(mono_glyph(font, 'H')[0].height - (baseline - top)), font.size))
        for font in faces:
            bitmaps = rasterize_face(font, codepoints, height, baseline, digit_advance)
            if bitmaps is not None:
                break
        else:
            raise ValueError(f'The typeface cannot fit the {height}-pixel line height')

        face = address + len(bank)
        pack_into('<II', bank, 8 + 8 * index, original, face)
        bank.extend(descriptor[:28] + pack('<I', face + 32))
        bank.extend(pack('<HHII', FIRST_CHAR, LAST_CHAR, face + 44, stock_props))
        table = len(bank)
        bank.extend(entries)
        for code, (advance, pixels) in bitmaps.items():
            glyphs.append((table + 8 * (code - FIRST_CHAR), advance, pixels))

    # A face still points to complete one-bit glyphs. Share identical
    # pixel runs and the blank rows at adjacent glyph boundaries in flash.
    atlas = pack_pixels(pixels for _, _, pixels in glyphs)
    for entry, advance, pixels in glyphs:
        stride = (advance + 7) // 8
        offset = atlas.index(pixels)
        pack_into('<4BI', bank, entry, advance, advance, stride, 0, address + len(bank) + offset)
    bank.extend(atlas)
    bank.extend(bytes(-len(bank) % 4))
    return bank, len(glyphs)
