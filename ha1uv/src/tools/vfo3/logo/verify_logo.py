#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Tempitor. Part of Tempest, see LICENSE and NOTICE at the repository root.
"""Check a logo build: patch sites, CPS picture-upload block, and an emulated render of logo_draw
(Unicorn, stock GUI calls hooked) compared pixel by pixel with the mockup (mock_bootlogo_e.e_final).
usage: verify_logo.py BASE.bin LOGO.bin [render.png] [--lcars] [--seal-preview preview.png]"""
import argparse, sys, os, struct
from binascii import crc_hqx
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.dirname(HERE))
from unicorn import *
from unicorn.arm_const import *
import capstone
from PIL import Image, ImageDraw
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('base')
parser.add_argument('logo')
parser.add_argument('render', nargs='?')
parser.add_argument('--lcars', action='store_true')
parser.add_argument('--seal-preview')
args = parser.parse_args()
base = open(args.base, 'rb').read(); img = open(args.logo, 'rb').read()
B = 0x4000; ok = True
def check(n, c):
    global ok; ok &= bool(c); print(f'  {"OK  " if c else "FAIL"} {n}')
md = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_THUMB)
def ins(a): return next(md.disasm(img[a-B:a-B+4], a))
ORG = B + len(base) + (-len(base) % 4)
print('--- 1. patch sites ---')
diff = [B + i for i in range(len(base)) if base[i] != img[i]]
sites = sorted({a & ~1 for a in diff})
check('only 0x15190 (boot paint), 0x2baba, 0x2bade, 0x2bb34 changed in the base image',
      all(any(s <= a < s + 4 for s in (0x15190, 0x2baba, 0x2bade, 0x2bb34)) for a in diff))
i = ins(0x15190); check(f'boot paint calls logo_draw at {ORG:#x} ({i.mnemonic} {i.op_str})', i.mnemonic == 'bl' and int(i.op_str[1:], 16) == ORG)
check('picture erase 0x2bade and erase+write 0x2bb34 return at once', img[0x2bade-B:0x2bade-B+2] == b'\x70\x47' and img[0x2bb34-B:0x2bb34-B+2] == b'\x70\x47')
check('picture packet write 0x2baba returns 1 without writing', img[0x2baba-B:0x2baba-B+4] == bytes.fromhex('01207047'))
END = B + len(img)
limit = 0x7E328 if os.environ.get('TEMPEST_CUSTOM_FONT', '').startswith('tahoma:') else 0x7E000
check(f'image ends {END:#x} <= {limit:#x}', END <= limit)
v = img.find(b'FW Ver:\0') + 8; check('version string ' + img[v:v+20].split(b'\0')[0].decode(), v > 7 and img[v:v+8] == b'Tempest ')

print('--- 2. emulated logo_draw ---')
mu = Uc(UC_ARCH_ARM, UC_MODE_THUMB); mu.mem_map(0, 0x80000); mu.mem_write(B, img); mu.mem_map(0x1fff8000, 0x38000)
calls = []; pc_ok = [True]
def r(n): return mu.reg_read(getattr(arm_const, 'UC_ARM_REG_' + n))
def hook(name, rv=0):
    def f(uc, a, s, u):
        calls.append((name, [r('R0'), r('R1'), r('R2'), r('R3')])); uc.reg_write(UC_ARM_REG_R0, rv)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
    return f
for a, n, rv in ((0x42ba6, 'color', 0), (0x42be0, 'font', 0x1234), (0x42cd4, 'tmode', 1), (0x41ae8, 'fill', 0),
                 (0x410b8, 'text', 0), (0xf18c, 'flush', 0)):
    mu.hook_add(UC_HOOK_CODE, hook(n, rv), begin=a, end=a)
eeprom = {}
def read_eeprom(uc, a, s, u):
    address, buf, length = r('R0'), r('R1'), r('R2')
    if address in eeprom:
        uc.mem_write(buf, eeprom[address])
    else:
        uc.mem_write(buf, bytes([255]) * length)
    uc.reg_write(UC_ARM_REG_R0, 1)
    uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
if args.lcars:
    mu.hook_add(UC_HOOK_CODE, read_eeprom, begin=0xf2a4, end=0xf2a4)
def anyc(uc, a, s, u):
    start = 0x73364 if args.lcars else ORG
    callbacks = (0x42ba6, 0x42be0, 0x42cd4, 0x41ae8, 0x410b8, 0xf18c, 0x7fff0)
    if not (start <= a < END or a in callbacks or (args.lcars and a == 0xf2a4)):
        pc_ok[0] = False; print('  stray pc', hex(a))
mu.hook_add(UC_HOOK_CODE, anyc)
wr = []
mu.hook_add(UC_HOOK_MEM_WRITE, lambda uc, acc, a, sz, v, u: wr.append(a) if not (0x2001a000 - 0x400 <= a < 0x2001a000) else None)
def draw_logo(settings):
    eeprom.clear()
    eeprom.update(settings)
    calls.clear()
    mu.reg_write(UC_ARM_REG_SP, 0x2001a000); mu.reg_write(UC_ARM_REG_LR, 0x7fff1)
    mu.emu_start(ORG | 1, 0x7fff0, count=2_000_000)
    assert mu.reg_read(UC_ARM_REG_PC) == 0x7fff0 and pc_ok[0]
draw_logo({})
check('no RAM written outside its own stack', not wr)
names = [c[0] for c in calls]
if args.lcars:
    check('Tempest splash flushes without drawing version text', 'text' not in names and names[-1] == 'flush')
else:
    check('ends: font 8 px, text mode 2, grey text centred at (80,118), modes restored, flush',
          names[-7:] == ['font', 'tmode', 'color', 'text', 'tmode', 'font', 'flush'] and calls[-7][1][0] == 0x68928
          and calls[-6][1][0] == 2 and calls[-4][1][1:3] == [80, 118] and calls[-3][1][0] == 1
          and calls[-2][1][0] == 0x1234)
nf = names.count('fill'); print(f'   {nf} FillRect calls')
from mock import text
from font import width
def s16(x): return struct.unpack('<i', struct.pack('<I', x))[0]
def read_text(address):
    return bytes(mu.mem_read(address, 32)).split(b'\0')[0].decode()
def render():
    image = Image.new('RGB', (160, 128), (255, 0, 255))
    draw = ImageDraw.Draw(image)
    for name, a in calls:
        if name == 'color':
            assert a[0] >> 24 == 0xff
            color = ((a[0] >> 16) & 255, (a[0] >> 8) & 255, a[0] & 255)
        elif name == 'fill':
            draw.rectangle(tuple(map(s16, a)), fill=color)
        elif name == 'text':
            label = read_text(a[0])
            text(image, 0x68928, a[1] - width(0x68928, label) // 2, a[2], label, color)
    return image

im = render()
from mock_bootlogo_e import e_final
from mock_bootlogo import q565
ref = e_final()
if args.lcars:
    ref.paste((0, 0, 0), (0, 118, 160, 128))
q = lambda m: [q565(p) for p in m.getdata()]
a, b = q(im), q(ref)
bad = [k for k in range(len(a)) if a[k] != b[k]]
check(f'emulated render == mockup at RGB565 ({len(bad)} pixels differ)', not bad)
for k in bad[:10]: print('   ', (k % 160, k // 160), a[k], b[k])
if args.render:
    S = 4; out = Image.new('RGB', (160 * S * 2 + 60, 128 * S + 50), (40, 40, 40)); od = ImageDraw.Draw(out)
    out.paste(im.resize((160 * S, 128 * S), Image.NEAREST), (20, 40)); out.paste(ref.resize((160 * S, 128 * S), Image.NEAREST), (160 * S + 40, 40))
    od.text((20, 14), 'emulated firmware (logo_draw)', fill=(255, 255, 255)); od.text((160 * S + 40, 14), 'approved mockup', fill=(255, 255, 255))
    out.save(args.render)
if args.lcars:
    print('--- 3. theme-dependent splash ---')
    def record(generation, palette, flags):
        data = b'TMP1' + bytes((generation, palette, flags)) + bytes(15)
        return data + struct.pack('<H', crc_hqx(data, 0xffff))
    user = {0xfc: b'\x60', 0xfe: b'\x83'}
    for description, settings, seal in (
            ('top-level LCARS theme', {0xfc: b'\x89'}, True),
            ('User LCARS preset', user, True),
            ('LCARS with saved swatches', {**user, 0xfe: b'\xd4', 0xd900: record(7, 11, 1)}, True),
            ('Dark with User palette still saved', {**user, 0xfc: b'\x20'}, False),
            ('erased theme setting', {**user, 0xfc: b'\xff'}, False),
            ('Paper preset', {**user, 0xfe: b'\x80'}, False),
            ('newer custom palette', {**user, 0xd900: record(255, 11, 1), 0xd980: record(0, 8, 1)}, False),
            ('incomplete reset to defaults', {**user, 0xd900: record(7, 0, 48)}, False),
            ('bad CRC in custom palette record', {**user, 0xd900: record(7, 8, 1)[:-2] + bytes(2)}, True)):
        draw_logo(settings)
        labels = [read_text(a[0]) for name, a in calls if name == 'text']
        check(description + ' uses the expected logo',
              labels == (['UNITED FEDERATION OF PLANETS'] if seal else []) and calls[-1][0] == 'flush')
    draw_logo(user)
    preview = render()
    check('splash uses the black LCARS canvas, pastel rail, white seal and blue starfield',
          [preview.getpixel(p) for p in ((0, 0), (16, 6), (80, 17), (80, 51), (87, 43))] ==
          [(0,0,0), (255,192,134), (239,242,255), (33,27,102), (239,242,255)])
    check('theme selection only uses the stack', not wr)
    if args.seal_preview:
        preview.resize((640, 512), Image.NEAREST).save(args.seal_preview)
print('ALL OK' if ok else 'FAILURES'); sys.exit(0 if ok else 1)
