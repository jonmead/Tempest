#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Append a private font bank to a Tempest Custom theme build."""
import argparse
from hashlib import sha256
from pathlib import Path
from struct import pack

from replace_display_font import FONTS, FLASH_BASE, STOCK_SHA256, glyphs_by_slot, replace_fonts
from native_radio_digits import native_digits
from hinted_verdana import verdana_digits_and_labels


BANK_ADDRESS = 0x7B200
MAX_FONT_RANGES = 48
NATIVE_BANK_ADDRESS = 0x7B200
VERDANA_DIGITS_ADDRESS = 0x7B300
VERDANA_BANK_ADDRESS = 0x7B900
VERDANA_AA_ADDRESS = 0x7F000
BANK_MAGIC = 0x31544643
FLASH_END = 0x80000


def font_ranges(stock, updated, descriptors=FONTS):
    spans = sorted({(start, start + height * stride)
                    for descriptor in descriptors
                    for _, start, _, height, stride in glyphs_by_slot(stock, descriptor)
                    if stock[start-FLASH_BASE:start-FLASH_BASE+height*stride] !=
                       updated[start-FLASH_BASE:start-FLASH_BASE+height*stride]})
    merged = []
    for start, end in spans:
        if merged and start <= merged[-1][1]:
            merged[-1] = (merged[-1][0], max(merged[-1][1], end))
        else:
            merged.append((start, end))
    # Keep the largest gaps in stock flash, where the renderer already
    # has their original bitmaps. Fold small gaps to bound the lookup table.
    while len(merged) > MAX_FONT_RANGES:
        i = min(range(len(merged)-1), key=lambda i: merged[i+1][0] - merged[i][1])
        merged[i:i+2] = [(merged[i][0], merged[i+1][1])]
    return merged


def pack_bank(firmware, address, updated, spans):
    offset=address-FLASH_BASE
    if len(firmware)>offset:
        raise ValueError('Custom theme code or font data overlaps the font bank')
    if not spans or len(spans)>MAX_FONT_RANGES:
        raise ValueError('Unexpected font bank layout')
    bank=bytearray(pack('<II',BANK_MAGIC,len(spans)))
    data=bytearray()
    for start,end in spans:
        pointer=address+8+12*len(spans)+len(data)
        bank.extend(pack('<III',start,end,pointer))
        data.extend(updated[start-FLASH_BASE:end-FLASH_BASE])
    out=firmware.ljust(offset,b'\xff')+bank+data
    out+=b'\xff'*(-len(out)%4)
    if FLASH_BASE+len(out)>FLASH_END:
        raise ValueError('Custom theme font bank does not fit in flash')
    return out


def append_bank(stock, firmware, font_path):
    if sha256(stock).hexdigest()!=STOCK_SHA256:
        raise ValueError('Expected HA1UV stock V1.01.14.002')
    if firmware[0x3c:0x40]==stock[0x3c:0x40]:
        raise ValueError('Custom theme hooks are missing from the firmware')
    kind,path=font_path.split(':',1) if font_path.startswith('verdana:') else (font_path,None)
    if kind in ('native-digits','verdana'):
        updated,changed,spans=native_digits(stock)
        address=VERDANA_DIGITS_ADDRESS if kind=='verdana' else NATIVE_BANK_ADDRESS
        firmware=pack_bank(firmware,address,updated,spans)
        if kind=='verdana':
            updated,n,spans,aa=verdana_digits_and_labels(stock,path)
            firmware=pack_bank(firmware,VERDANA_BANK_ADDRESS,updated,spans)
            aa_offset=VERDANA_AA_ADDRESS-FLASH_BASE
            if len(firmware)>aa_offset or VERDANA_AA_ADDRESS+len(aa)>FLASH_END:
                raise ValueError('The Verdana antialiasing bank does not fit in flash')
            firmware=firmware.ljust(aa_offset,b'\xff')+aa
            changed+=n
        return firmware,changed
    updated,changed=replace_fonts(stock,Path(font_path))
    if not changed:
        raise ValueError('No alternate glyphs were generated')
    spans = font_ranges(stock, updated)
    size = 8 + 12*len(spans) + sum(end-start for start,end in spans)
    if BANK_ADDRESS+size > FLASH_END:
        # Keep a heavy face in Stock when the complete bank does not fit.
        spans = font_ranges(stock, updated, (address for address in FONTS if address != 0x6DAC0))
        changed = len({start for address in FONTS for _,start,_,height,stride in glyphs_by_slot(stock,address)
                       if stock[start-FLASH_BASE:start-FLASH_BASE+height*stride] !=
                          updated[start-FLASH_BASE:start-FLASH_BASE+height*stride]
                       and any(left <= start < right for left,right in spans)})
    return pack_bank(firmware,BANK_ADDRESS,updated,spans),changed


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('stock', type=Path)
    parser.add_argument('firmware', type=Path)
    parser.add_argument('font', help='native-digits or a local font path')
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    image, changed = append_bank(args.stock.read_bytes(), args.firmware.read_bytes(), args.font)
    with args.output.open('xb') as output:
        output.write(image)
    print(f'{args.output}: {changed} alternate glyph bitmaps, {len(image)} bytes')
    print(f'SHA-256: {sha256(image).hexdigest()}')


if __name__ == '__main__':
    main()
