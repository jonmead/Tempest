# SPDX-License-Identifier: GPL-3.0-or-later
"""Fit locally installed, hinted Verdana glyphs into the radio's 1-bit cells."""
from pathlib import Path
from PIL import Image, ImageFont

from replace_display_font import FLASH_BASE, glyphs_by_slot, ink_box

# Smallest stock labels have five useful columns. Keep those and the
# narrow, bold body faces in Stock, plus any glyph that cannot fit unscaled.
FACES = (0x6A580, 0x6FD28, 0x6B020, 0x6CA78, 0x6EDC0)


def mono_glyph(font, char):
    mask, (x, y) = font.getmask2(char, mode='1', anchor='ls')
    if not mask.size[0] or not mask.size[1]:
        return None
    bitmap = Image.frombytes('L', mask.size, bytes(mask))
    rect = bitmap.getbbox()
    if rect is None:
        return None
    return bitmap.crop(rect), x + rect[0], y + rect[1]


def hinted_face(path, cap_height, cell):
    # Match the visible stock cap height while keeping FreeType's native
    # monochrome hinting. No resizing takes place after rasterization.
    faces = [ImageFont.truetype(str(path), size) for size in range(6, cell+1)]
    return min(faces, key=lambda font: (abs(mono_glyph(font,'H')[0].height-cap_height),font.size))


def verdana_digits_and_labels(stock, path):
    path=Path(path)
    result=bytearray(stock)
    spans=[]
    changed=0
    for address in FACES:
        glyphs={c:(a,w,h,s) for c,a,w,h,s in glyphs_by_slot(stock,address)}
        cap,w,cell,stride=glyphs['H']
        base=ink_box(stock[cap-FLASH_BASE:cap-FLASH_BASE+cell*stride],w,cell,stride)
        baseline=base[3]
        font=hinted_face(path,base[3]-base[1],cell)
        region=[]
        for char,(begin,width,height,stride) in glyphs.items():
            if not '!'<=char<='~':
                continue
            offset=begin-FLASH_BASE
            end=offset+height*stride
            region.append((begin,end+FLASH_BASE))
            old=result[offset:end]
            box=ink_box(old,width,height,stride)
            glyph=mono_glyph(font,char)
            if not box or not glyph:
                continue
            mask,left,top=glyph
            y=baseline+top
            x=max(0,min(box[0],width-mask.width-1))
            if y<0 or y+mask.height>height or mask.width>=width:
                continue
            pixels=mask.load()
            data=bytearray(height*stride)
            for row in range(mask.height):
                for col in range(mask.width):
                    if pixels[col,row]:
                        pixel=x+col
                        data[(y+row)*stride+pixel//8]|=0x80>>(pixel%8)
            changed+=data!=old
            result[offset:end]=data
        spans.append((min(a for a,_ in region),max(b for _,b in region)))
    return result,changed,spans
