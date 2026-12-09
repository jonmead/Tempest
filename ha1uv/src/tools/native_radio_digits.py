# SPDX-License-Identifier: GPL-3.0-or-later
"""Pixel drawings for the large HA1UV frequency digits."""
from replace_display_font import FLASH_BASE, glyphs_by_slot

# Eight columns by thirteen rows. The spaces above and below this ink
# are set by the firmware's original font cell.
DIGITS = (
    """
..####..
.######.
##....##
##....##
##....##
##....##
##....##
##....##
##....##
##....##
##....##
.######.
..####..
""",
    """
...##...
..###...
.####...
##.##...
...##...
...##...
...##...
...##...
...##...
...##...
...##...
.######.
.######.
""",
    """
..####..
.######.
##....##
......##
......##
.....##.
....##..
...##...
..##....
.##.....
##......
########
########
""",
    """
..####..
.######.
##....##
......##
......##
.....##.
..####..
.....##.
......##
......##
##....##
.######.
..####..
""",
    """
....##..
...###..
...###..
..####..
..#.##..
.##.##..
.##.##..
##..##..
########
########
....##..
....##..
....##..
""",
    """
########
########
##......
##......
##......
#######.
.######.
......##
......##
......##
##....##
.######.
..####..
""",
    """
...###..
..#####.
.##...##
##......
##......
##.###..
#######.
##....##
##....##
##....##
##....##
.######.
..####..
""",
    """
########
########
......##
.....##.
.....##.
....##..
....##..
...##...
...##...
..##....
..##....
.##.....
.##.....
""",
    """
..####..
.######.
##....##
##....##
##....##
.##..##.
..####..
.##..##.
##....##
##....##
##....##
.######.
..####..
""",
    """
..####..
.######.
##....##
##....##
##....##
##....##
.#######
..###.##
......##
......##
##...##.
.#####..
..###...
""",
)


def large_digit(rows):
    """Open the counters and keep the two-pixel outside stems at 10 × 15."""
    draw = [row[:4] + row[3:5] + row[4:] for row in rows]
    return draw[:4] + [draw[3]] + draw[4:10] + [draw[9]] + draw[10:]


def native_digits(stock):
    result = bytearray(stock)
    spans = []
    changed = 0
    # A/B test the three biggest digit faces. Keep their stock advance,
    # baseline, punctuation, letterforms, and bitmap stride.
    for font, cell, top in ((0x6CA78, 20, 3), (0x6DAC0, 20, 3), (0x6EDC0, 24, 4)):
        addresses = []
        for char, address, width, height, stride in glyphs_by_slot(stock, font):
            if char not in '0123456789':
                continue
            rows = DIGITS[int(char)].strip().splitlines()
            if cell == 24:
                rows = large_digit(rows)
            if width != cell // 2 or height != cell or stride != 2 or len(rows) != cell - top - 4 - (cell == 24):
                raise ValueError(f'Unexpected digit cell for font {font:#x}')
            glyph = bytearray(height * stride)
            for y, row in enumerate(rows, top):
                if len(row) != width - 2:
                    raise ValueError(f'Unexpected row width for digit {char!r}')
                for x, pixel in enumerate(row, 1):
                    if pixel == '#':
                        glyph[y * stride + x // 8] |= 0x80 >> (x % 8)
            offset = address - FLASH_BASE
            changed += result[offset:offset + len(glyph)] != glyph
            result[offset:offset + len(glyph)] = glyph
            addresses.append(address)
        if len(addresses) != 10 or addresses != list(range(addresses[0], addresses[0]+10*cell*2, cell*2)):
            raise ValueError(f'Unexpected digit addresses for font {font:#x}')
        spans.append((addresses[0], addresses[-1] + cell * 2))
    return result, changed, spans
