#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Append a private font bank to a Tempest Custom theme build."""
import argparse
import os
from hashlib import sha256
from pathlib import Path
from struct import pack

from replace_display_font import FONTS, FLASH_BASE, STOCK_SHA256, glyphs_by_slot, replace_fonts
from native_radio_digits import native_digits
from hinted_display_font import build_typeface_bank, install_fixed_typeface


BANK_ADDRESS = 0x7C740
MAX_FONT_RANGES = 48
TYPEFACE_BANK_ADDRESS = 0x7CC70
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


def append_bank(stock, firmware, font_path, *, micro_weight=500):
    if sha256(stock).hexdigest()!=STOCK_SHA256:
        raise ValueError('Expected HA1UV stock V1.01.14.002')
    if firmware[0x3c:0x40]==stock[0x3c:0x40]:
        raise ValueError('Custom theme hooks are missing from the firmware')
    kind, separator, path = font_path.partition(':')
    has_typeface = separator and kind in ('tahoma', 'verdana', 'micro-grotesk', 'antonio')
    if has_typeface and kind == 'tahoma':
        image, changed = install_fixed_typeface(stock, firmware, path)
        if FLASH_BASE + len(image) > FLASH_END:
            raise ValueError('The fixed typeface does not fit in flash')
        return image, changed
    if font_path == 'native-digits' or has_typeface:
        updated,changed,spans=native_digits(stock)
        firmware=pack_bank(firmware,BANK_ADDRESS,updated,spans)
        if has_typeface:
            weight = {'micro-grotesk': micro_weight, 'antonio': 650}.get(kind)
            address = TYPEFACE_BANK_ADDRESS
            bank,n=build_typeface_bank(stock,path,address,weight=weight)
            offset=address-FLASH_BASE
            if len(firmware)>offset or address+len(bank)>FLASH_END:
                raise ValueError('The display typeface bank does not fit in flash')
            firmware=firmware.ljust(offset,b'\xff')+bank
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
    parser.add_argument('font', help='native-digits, tahoma:PATH, verdana:PATH, micro-grotesk:PATH, antonio:PATH, or a local font path')
    parser.add_argument('output', type=Path)
    parser.add_argument('--micro-weight', type=int, default=os.environ.get('TEMPEST_MICRO_GROTESK_WEIGHT', 500),
                        help='Micro Grotesk weight, from 100 to 900 (default: 500)')
    args = parser.parse_args()
    if not 100 <= args.micro_weight <= 900:
        parser.error('Micro Grotesk weight must be between 100 and 900')
    image, changed = append_bank(args.stock.read_bytes(), args.firmware.read_bytes(), args.font,
                                 micro_weight=args.micro_weight)
    with args.output.open('xb') as output:
        output.write(image)
    print(f'{args.output}: {changed} alternate glyph bitmaps, {len(image)} bytes')
    print(f'SHA-256: {sha256(image).hexdigest()}')


if __name__ == '__main__':
    main()
