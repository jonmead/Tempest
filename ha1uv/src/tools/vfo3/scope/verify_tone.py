# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Tempitor. Part of Tempest, see LICENSE and NOTICE at the repository root.
"""Live tone and programmed tone-squelch checks (Unicorn): live CTCSS/DCS decode while receiving.
usage: verify_tone.py IMG.bin   (stock helpers 0xb39e / 0x35498 / 0x3547c run for real; BK4819 registers faked)"""
import sys,struct
import os
from unicorn import *
from unicorn.arm_const import *
img=open(sys.argv[1],'rb').read(); B=0x4000
SYM={k:int(v,16) for k,v in (l.split() for l in open(os.environ.get('TEMPEST_SCOPE_SYMBOLS', __file__.replace('verify_tone.py','scope_cave.sym'))))}
S=0x2001B000; STOP=0x7fff0; SP0=0x2001a000
O=dict(rx=156,tn_kind=224,tn_scan=225,tn_rxt=226,tn_hold=227,tn_val=228,tn_save=232)
ok=True
def check(n,c):
    global ok; ok&=bool(c); print(f'  {"OK  " if c else "FAIL"} {n}')
mu=Uc(UC_ARCH_ARM,UC_MODE_THUMB); mu.mem_map(0,0x80000); mu.mem_write(B,img); mu.mem_map(0x1fff8000,0x38000)
REG={}; R=[]; W=[]; TUNES=[]
def ret(uc,v=None):
    if v is not None: uc.reg_write(UC_ARM_REG_R0,v&0xffffffff)
    uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR))
def h_w(uc,a,s,u): r=uc.reg_read(UC_ARM_REG_R0); v=uc.reg_read(UC_ARM_REG_R1)&0xffff; REG[r]=v; W.append((r,v)); ret(uc)
def h_r(uc,a,s,u):
    reg=uc.reg_read(UC_ARM_REG_R0)
    R.append(reg)
    ret(uc,REG.get(reg,0))
def tune(uc,a,s,u):
    TUNES.append((uc.reg_read(UC_ARM_REG_R0),list(W)))
    ret(uc)
mu.hook_add(UC_HOOK_CODE,tune,begin=0x9fda,end=0x9fda)
mu.hook_add(UC_HOOK_CODE,h_w,begin=0x96bc,end=0x96bc); mu.hook_add(UC_HOOK_CODE,h_r,begin=0x9716,end=0x9716)
def run(fn,args=()):
    for i,a in enumerate(args): mu.reg_write(UC_ARM_REG_R0+i,a)
    mu.reg_write(UC_ARM_REG_SP,SP0); mu.reg_write(UC_ARM_REG_LR,STOP|1); mu.emu_start(fn|1,STOP,count=200000)
    return mu.reg_read(UC_ARM_REG_R0)
def g8(k): return mu.mem_read(S+O[k],1)[0]
def g16(k): return struct.unpack('<H',mu.mem_read(S+O[k],2))[0]
def s8(k,v): mu.mem_write(S+O[k],bytes([v]))
def label():
    buf=0x20003000; mu.mem_write(buf,bytes(32)); n=run(SYM['tone_label'],(buf,))
    return bytes(mu.mem_read(buf,32)).split(b'\0')[0].decode() if n else None
cfg=SYM['CFG']; base=struct.unpack_from('<22I',img,cfg-B)
check('CFG: tone_decode on, tone_diag off (raw readout dropped with the panel tag)',struct.unpack_from('<II',img,cfg-B+88)==(1,0))
CTX=0x20004000; RAD=0x20004100; REC=0x20004400; OTHER_REC=REC+0x40
mu.mem_write(0x1fff9518+8,struct.pack('<I',CTX))
mu.mem_write(CTX+4,struct.pack('<I',RAD))
mu.mem_write(RAD+0x144,struct.pack('<I',REC))
mu.mem_write(RAD+0xc,b'\x02')
def rec(t,v,offset=0x18):
    mu.mem_write(REC+offset,bytes([(t<<6)|((v>>8)&0xf),v&0xff]))
def tk(n=1):
    for _ in range(n): run(SYM['tone_tick'],(0,))
run(SYM['hf_hook'],(145000000,))          # st_init
print('--- 1. squelch open on a no-tone channel: REG_51 goes to scan mode, then back ---')
REG.update({0x51:0x0000,0x68:0x8000,0x69:0x8000}); W.clear(); s8('rx',1)
run(SYM['tone_tick'],(0,))
check('first RX tick: REG_51 0x0000 saved, scan mode 0x300 written',W==[(0x51,0x300)] and g8('tn_scan')==1 and g16('tn_save')==0)
tk(30)
check('carrier without a decoded tone never produces a label',label() is None)
raw=round(1413*10000/4843); REG[0x68]=raw; W.clear()
run(SYM['tone_tick'],(0,))
check(f'REG_68={raw:#x} (141.3 Hz): kind CTCSS, value 1413, no register writes',g8('tn_kind')==1 and g16('tn_val')==1413 and W==[])
lb=label(); print('   label:',lb); check('label is exactly "PL 141.3" (no hex, S-meter scale untouched)',lb=='PL 141.3')
REG[0x68]=round(1418*10000/4843); run(SYM['tone_tick'],(0,))
check('141.8 Hz measured snaps to the standard 141.3 (within 1 %)',g16('tn_val')==1413)
REG[0x68]=round(2590*10000/4843); run(SYM['tone_tick'],(0,))
check('259.0 Hz (no standard tone within 1 %) shows as measured',g16('tn_val') in (2589,2590))
REG[0x68]=round(1612*10000/4843); run(SYM['tone_tick'],(0,))
check('161.2 Hz: nearest of 159.8 / 162.2 wins (162.2)',g16('tn_val')==1622)
print('--- 2. DCS ---')
dtab=struct.unpack_from('<105H',img,0x67948-B)
for idx in (0,57):
    word=run(0x3547c,(2,idx))&0xffffff
    REG.update({0x68:0x8000,0x69:(word>>12)&0xfff,0x6a:word&0xfff}); run(SYM['tone_tick'],(0,))
    lb=label(); want=f'DPL {dtab[idx]:03o}N'
    check(f'DCS word for {want} decoded',g8('tn_kind')==2 and g16('tn_val')==dtab[idx] and lb.startswith(want))
# an inverted code is the same bit stream as another code sent normal (023I = 047N, 343I = 532N): shown as the N form
for idx,alias in ((0,0o47),(57,0o532)):
    word=run(0x3547c,(3,idx))&0xffffff
    REG.update({0x68:0x8000,0x69:(word>>12)&0xfff,0x6a:word&0xfff}); run(SYM['tone_tick'],(0,))
    check(f'DCS {dtab[idx]:03o}I shows as its twin {alias:03o}N',g8('tn_kind')==2 and g16('tn_val')==alias)
REG.update({0x69:0x8000})
print('--- 3. squelch closes: REG_51 restored, label held ~3 s ---')
W.clear(); s8('rx',0); REG[0x51]=0x300; run(SYM['tone_tick'],(0,))
check('REG_51 written back to the saved 0x0000, scan flag cleared',W==[(0x51,0)] and g8('tn_scan')==0)
check('label kept after RX ends',label() is not None and g8('tn_hold')==45)
for _ in range(44): run(SYM['tone_tick'],(0,))
check('still shown 44 ticks later',g8('tn_kind')!=0)
run(SYM['tone_tick'],(0,)); check('gone after 45 ticks (~3 s)',g8('tn_kind')==0 and label() is None)
print('--- 4. channels with an RX tone and transmit are left alone ---')
REG[0x51]=0x9000|0x1000; W.clear(); s8('rx',1); run(SYM['tone_tick'],(0,)); run(SYM['tone_tick'],(0,))
check('REG_51 bit15 set (tone squelch on): REG_51 never written',all(r!=0x51 for r,v in W))
W.clear(); s8('rx',0); run(SYM['tone_tick'],(0,)); check('squelch closes on a tone channel: no write',W==[])
REG[0x51]=0; s8('rx',1); run(SYM['tone_tick'],(0,)); check('no-tone channel again: scan mode on',REG[0x51]==0x300)
W.clear(); s8('rx',0); run(SYM['tone_tick'],(1,))
check('PTT while scanning: no REG_51 write (stock TX set-up owns it), scan flag dropped',W==[] and g8('tn_scan')==0)
W.clear(); run(SYM['tone_tick'],(0,)); check('after TX: still no write (stock RX set-up rewrote REG_51)',W==[])
REG[0x51]=0x1234; s8('rx',1); run(SYM['tone_tick'],(0,)); W.clear(); REG[0x51]=0x0000
run(SYM['tone_tick'],(0,)); check('stock rewrote REG_51 during RX (e.g. retune): scan mode re-applied',W==[(0x51,0x300)])
s8('rx',0); REG[0x51]=0x300; W.clear(); run(SYM['tone_tick'],(0,)); check('restores the latest saved value',W==[(0x51,0)])
print('--- 5. tag window on the receiving panel top row ---')
O.update(layout=138,txon=141,hdlg=148,hw_meter=12,hw_wf=208,rxslot=179,hlcol=203,hw_tag=236,tn_slot=240,tag_slot=241,tag_sig=242)
def s32(k,v): mu.mem_write(S+O[k],struct.pack('<I',v))
def g32(k): return struct.unpack('<I',mu.mem_read(S+O[k],4))[0]
HD=0x5000; HP={0x81b:0x5101,0x81c:0x5102,0x81d:0x5103}; OBJ=0x20008000
RECT={HD:(0,16,159,127),0x5101:(146,32,165,47)}
WM=[]
def lock(uc,a,s,u):
    h=uc.reg_read(UC_ARM_REG_R0); o=OBJ+(h&0xff)*16
    if h not in RECT and h<0x6000: ret(uc,0); return
    mu.mem_write(o,struct.pack('<4h',*RECT.get(h,(0,0,0,0)))); ret(uc,o)
def gdi(uc,a,s,u): ret(uc,HP.get(uc.reg_read(UC_ARM_REG_R1),0) if uc.reg_read(UC_ARM_REG_R0)==HD else 0)
def cc(uc,a,s,u):
    sp=uc.reg_read(UC_ARM_REG_SP); x=[uc.reg_read(UC_ARM_REG_R0+i) for i in range(4)]+list(struct.unpack('<4I',mu.mem_read(sp,16)))
    WM.append(('create',)+tuple(x[:6])); ret(uc,0x6000+len(WM))
for a,f in ((0x406f0,lock),(0x4079c,lambda uc,a,s,u:ret(uc)),(0x493cc,gdi),(0x48f98,cc),
            (0x4a15c,lambda uc,a,s,u:(WM.append(('del',uc.reg_read(UC_ARM_REG_R0))),ret(uc))),
            (0x498c0,lambda uc,a,s,u:(WM.append(('inv',uc.reg_read(UC_ARM_REG_R0))),ret(uc)))):
    mu.hook_add(UC_HOOK_CODE,f,begin=a,end=a)
s8('layout',1); s32('hdlg',HD); s32('hw_meter',0x7000); s32('hw_wf',0); s8('txon',0); s32('hw_tag',0); s8('tag_slot',0xff)
REG.update({0x51:0,0x68:round(1413*10000/4843),0x69:0x8000}); s8('rx',1); s8('tn_rxt',0)
run(SYM['tone_tick'],(0,)); run(SYM['tone_tick'],(0,)); WM.clear(); run(SYM['tag_update'])
c=[w for w in WM if w[0]=='create']
check('single VFO: tag created at x92, y16 (power widget y32 - dialog y16), 54x16, child of the main dialog, SHOW|HASTRANS',
      len(c)==1 and c[0][1:6]==(92,16,54,16,HD) and c[0][6]==3 if c else False)
WM.clear(); run(SYM['tag_update']); check('same text next tick: nothing created or repainted',WM==[])
REG[0x68]=round(1000*10000/4843); run(SYM['tone_tick'],(0,)); WM.clear(); run(SYM['tag_update'])
check('tone changes: tag repainted, not re-created',[w[0] for w in WM]==['inv'])
s8('txon',1); WM.clear(); run(SYM['tag_update']); check('transmitting: tag deleted',[w[0] for w in WM]==['del'] and g32('hw_tag')==0)
s8('txon',0); run(SYM['tag_update'])
# 3-VFO: receiving on slot 2 (power widget 0x81d at y63+16)
RECT[0x5103]=(148,79,157,88); s8('layout',3); s8('rxslot',2); s8('hlcol',1); WM.clear(); run(SYM['tag_update'])
c=[w for w in WM if w[0]=='create']
check('3 VFOs, C receiving: old tag deleted, new one at y63 h10 on panel C',[w[0] for w in WM]==['del','create'] and c[0][1:5]==(92,63,54,10))
s8('rx',0); REG[0x51]=0x300; run(SYM['tone_tick'],(0,)); s8('rxslot',0xff); WM.clear(); run(SYM['tag_update'])
check('squelch closed: tag stays on panel C during the 3 s hold',WM==[] or all(w[0]=='inv' for w in WM))
for _ in range(46): run(SYM['tone_tick'],(0,))
WM.clear(); run(SYM['tag_update']); check('hold over: tag deleted',[w[0] for w in WM]==['del'])
print('--- 6. programmed PL/DPL, scan, and VFO handoffs ---')
REG.update({0x68:0x8000,0x69:0x8000})
s8('rx',1)
for kind,value,stock_reg in ((1,1413,0x9000),(2,0o23,0x8000),(3,0o23,0),(1,0,0)):
    rec(kind,value); REG[0x51]=stock_reg; W.clear(); R.clear()
    tk(46)
    check(f'programmed RX kind {kind}, REG_51={stock_reg:#x}: no hardware reads/writes or label for unmatched carrier',
          W==[] and R==[] and REG[0x51]==stock_reg and label() is None and g8('tn_scan')==0)

rec(0,0); rec(3,0o23,0x1b)
mu.mem_write(REC+0x1e,b'\x08')
W.clear(); R.clear(); tk()
check('reverse uses the programmed TX field for RX and leaves the stock decoder alone',W==[] and R==[])
mu.mem_write(REC+0x1e,b'\x10')
tk()
check('Talk Around leaves the unset RX field eligible for live decode',W==[(0x51,0x300)])

W.clear(); R.clear()
mu.mem_write(RAD+0xc,b'\x03')
tk(46)
check('starting stock scan releases the live detector once, then leaves scan alone even with carrier',
      W==[(0x51,0)] and R==[0x51] and label() is None and g8('tn_scan')==0)

mu.mem_write(RAD+0xc,b'\x02')
REG[0x68]=round(1413*10000/4843); tk(2)
check('uncoded receive can decode again when scan ends',label()=='PL 141.3')
mu.mem_write(OTHER_REC+0x18,b'\x45\x85')
mu.mem_write(RAD+0x144,struct.pack('<I',OTHER_REC))
W.clear()
run(SYM['hf_hook'],(146000000,))
check('watch retune releases the old live detector before changing RF frequency',
      TUNES[-1]==(146000000,[(0x51,0)]) and not g8('tn_kind') and label() is None)
REG[0x51]=0x9000; W.clear(); R.clear(); tk(46)
check('the other watched VFO retains its programmed tone-squelch through unmatched carrier',
      W==[] and R==[] and REG[0x51]==0x9000)

mu.mem_write(RAD+0x144,struct.pack('<I',REC))
REG[0x51]=0; tk()
REG[0x51]=0x9000; W.clear()
run(SYM['hf_hook'],(145000000,))
check('watch retune preserves a tone-squelch register already configured by stock',W==[] and REG[0x51]==0x9000)
print('RESULT:','ALL CHECKS PASS' if ok else 'FAILURES PRESENT')
sys.exit(not ok)
