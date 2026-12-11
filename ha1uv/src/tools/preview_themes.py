#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Generate a standalone HTML palette comparison from a local User firmware build."""
import argparse
import json
from pathlib import Path
from struct import unpack

from unicorn import UC_ARCH_ARM, UC_MODE_THUMB, Uc
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_SP


FLASH_BASE = 0x4000
STATE = 0x2001B000
# Offsets of the theme fields in the radio's st_t.
THEME, OPTIONS, STATUS_PAINT = 219, 496, 536

ROLES = {
    'background': (0xFFFFFF, True),
    'ink': (0x000000, False),
    'dim': (0x6E6E78, False),
    'menu': (0x1E3C8C, True),
    'selected': (0x0000FF, True),
    'selectedInk': (0xFFFFFF, False),
    'rx': (0x00A000, True),
    'rxInk': (0xFFFFFF, False),
    'tx': (0xC80000, True),
    'statusBg': (0xFFFFFF, True),
    'statusInk': (0x0000FF, False),
}


def palettes(image, symbols):
    required = {'st_init', 'th_map', 'CUSTOM_PALETTES', 'preview_palette_count'}
    if required - symbols.keys():
        raise ValueError('Use a matching User-theme firmware and scope_cave.sym')
    cpu = Uc(UC_ARCH_ARM, UC_MODE_THUMB)
    cpu.mem_map(0, 0x80000)
    cpu.mem_map(0x20000000, 0x20000)
    cpu.mem_write(FLASH_BASE, image)

    def call(symbol, *args):
        for reg, value in zip((UC_ARM_REG_R0, UC_ARM_REG_R1), args):
            cpu.reg_write(reg, value)
        cpu.reg_write(UC_ARM_REG_SP, 0x2001A000)
        cpu.reg_write(UC_ARM_REG_LR, 0x7FFF1)
        cpu.emu_start(symbols[symbol] | 1, 0x7FFF0, count=10000)
        return cpu.reg_read(UC_ARM_REG_R0)

    call('st_init')
    count = cpu.mem_read(symbols['preview_palette_count'], 1)[0]
    if not 1 <= count <= 16:
        raise ValueError('Palette table does not match the firmware')
    entries = unpack(f'<{count}I', cpu.mem_read(symbols['CUSTOM_PALETTES'], count*4))
    ids = cpu.mem_read(symbols['PALETTE_IDS'], count) if 'PALETTE_IDS' in symbols else range(count)
    cpu.mem_write(STATE+THEME, bytes([4]))

    cards = []
    for index, ptr in zip(ids, entries):
        name = bytes(cpu.mem_read(ptr, 24)).split(b'\0', 1)[0].decode('ascii')
        cpu.mem_write(STATE+OPTIONS, bytes([(index&3) | ((index&4)<<3) | ((index&8)<<4)]))
        colors = {}
        for role, (rgb, paper) in ROLES.items():
            cpu.mem_write(STATE+STATUS_PAINT, bytes([role.startswith('status')]))
            value = call('th_map', 0xFF000000 | rgb, paper)
            # Convert the display's RGB565 channels back to CSS RGB.
            r, g, b = (value>>19)&31, (value>>10)&63, (value>>3)&31
            colors[role] = f'#{round(r*255/31):02x}{round(g*255/63):02x}{round(b*255/31):02x}'
        cards.append({'name': name.removeprefix('Preset: '), 'colors': colors})
    return cards


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('firmware', type=Path)
    parser.add_argument('symbols', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    symbols = {name: int(value, 16) for name, value in
               (line.split() for line in args.symbols.read_text().splitlines())}
    data = palettes(args.firmware.read_bytes(), symbols)
    template = Path(__file__).with_name('preview_themes.html').read_text()
    args.output.write_text(template.replace('/* FIRMWARE_PALETTES */ []',
                                            json.dumps(data).replace('<', '\\u003c')), encoding='utf-8')


if __name__ == '__main__':
    main()
