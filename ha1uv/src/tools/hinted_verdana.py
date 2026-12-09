# SPDX-License-Identifier: GPL-3.0-or-later
"""Rasterize a local Verdana into the original radio glyph cells."""
from pathlib import Path
from struct import pack

from PIL import Image, ImageFont

from replace_display_font import FLASH_BASE, glyphs_by_slot, ink_box


MENU_FACE = 0x6B020
FACES = (0x6A580, MENU_FACE, 0x6CA78, 0x6EDC0, 0x6FD28)
AA_MAGIC = 0x31414656  # VFA1


def glyph_mask(font, char, mode):
    mask, (x, y) = font.getmask2(char, mode=mode, anchor='ls')
    if not all(mask.size):
        return None
    bitmap = Image.frombytes('L', mask.size, bytes(mask))
    box = bitmap.getbbox()
    if box is None:
        return None
    return bitmap.crop(box), x+box[0], y+box[1]


def fitted_cell(glyph, width, height, baseline):
    bitmap, left, top = glyph
    # The stock renderer advances by the cell width. Reserve a physical
    # column between glyphs even when Verdana's natural ink is wider.
    size = min(bitmap.width, max(1,width-1)), min(bitmap.height,height)
    if bitmap.size!=size:
        bitmap = bitmap.resize(size,Image.Resampling.BOX)
    if bitmap.getextrema()[1]<192:
        peak=bitmap.getextrema()[1]
        bitmap=bitmap.point(lambda value: min(255,value*255//max(1,peak)))
    x=min(max(0,left),max(0,width-bitmap.width-1))
    y=min(max(0,baseline+top),height-bitmap.height)
    cell=Image.new('L',(width,height))
    cell.paste(bitmap,(x,y))
    return cell


def packed_cell(cell, stride, levels):
    depth=1 if levels==2 else 2
    data=bytearray(cell.height*stride*depth)
    for y in range(cell.height):
        for x in range(cell.width):
            coverage=cell.getpixel((x,y))
            if levels==2:
                pixel=int(coverage>=128)
            else:
                pixel=(coverage>=52)+(coverage>=117)+(coverage>=180)
            index=x*depth
            data[y*stride*depth+index//8] |= pixel << (8-depth-index%8)
    return bytes(data)


def verdana_digits_and_labels(stock, path):
    path=Path(path)
    result=bytearray(stock)
    spans=[]
    changed=0
    aa_bank=b''
    for address in FACES:
        glyphs={c:(a,w,h,s) for c,a,w,h,s in glyphs_by_slot(stock,address) if '!'<=c<='~'}
        start=min(a for a,_,_,_ in glyphs.values())
        end=max(a+h*s for a,_,h,s in glyphs.values())
        cap,w,cell,stride=glyphs['H']
        base=ink_box(stock[cap-FLASH_BASE:cap-FLASH_BASE+cell*stride],w,cell,stride)
        mode='L' if address==MENU_FACE else '1'
        target=base[3]-base[1]
        fonts=[ImageFont.truetype(str(path),size) for size in range(6,cell+1)]
        font=min(fonts,key=lambda candidate: abs(glyph_mask(candidate,'H',mode)[0].height-target))
        masks={char:glyph_mask(font,char,mode) for char in glyphs}
        descenders=max(mask.height+top for char,(mask,_,top) in masks.items() if char in 'gjpqy')
        baseline=min(base[3],cell-descenders)
        aa=bytearray(2*(end-start)) if address==MENU_FACE else None
        for char,(begin,width,height,stride) in glyphs.items():
            glyph=masks[char]
            if not glyph:
                continue
            offset=begin-FLASH_BASE
            size=height*stride
            pixels=fitted_cell(glyph,width,height,baseline)
            mono=packed_cell(pixels,stride,2)
            changed+=mono!=result[offset:offset+size]
            result[offset:offset+size]=mono
            if aa is not None:
                aa_offset=2*(begin-start)
                aa[aa_offset:aa_offset+2*size]=packed_cell(pixels,stride,4)
        if aa is not None:
            aa_bank=pack('<III',AA_MAGIC,start,end)+aa
        spans.append((start,end))
    return result,changed,sorted(spans),aa_bank
