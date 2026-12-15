# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Tempitor. Part of Tempest, see LICENSE and NOTICE at the repository root.
"""D031 checks (Unicorn): narrow/wide detect (bw_tick, bw_label, W/N tag placement, waterfall info line).
usage: verify_bw.py IMG.bin [labels.json]   (BK4819 registers faked; stock GUI calls hooked)"""
import sys,struct,json
import os
from unicorn import *
from unicorn.arm_const import *
img=open(sys.argv[1],'rb').read(); B=0x4000
SYM={k:int(v,16) for k,v in (l.split() for l in open(os.environ.get('TEMPEST_SCOPE_SYMBOLS', __file__.replace('verify_bw.py','scope_cave.sym'))))}
S=0x2001B000; STOP=0x7fff0; SP0=0x2001a000
O=dict(rx=156,layout=138,txon=141,hdlg=148,hw_meter=12,hw_wf=208,rxslot=179,hlcol=203,wfnew=207,theme=219,
       tn_kind=224,tn_rxt=226,tn_val=228,hw_tag=236,tn_slot=240,tag_slot=241,
       hw_bw=456,bw_slot=460,bw_sig=461,bw_kind=462,bw_chw=463,bw_n=464,bw_hold=465,wf_sig=467,bw_p64=468,bw_p6f=470,bw_dev=472)
ok=True; OUT={}
def check(n,c):
    global ok; ok&=bool(c); print(f'  {"OK  " if c else "FAIL"} {n}')
mu=Uc(UC_ARCH_ARM,UC_MODE_THUMB); mu.mem_map(0,0x80000); mu.mem_write(B,img); mu.mem_map(0x1fff8000,0x38000)
REG={}; W=[]
def ret(uc,v=None):
    if v is not None: uc.reg_write(UC_ARM_REG_R0,v&0xffffffff)
    uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR))
def h_w(uc,a,s,u): r=uc.reg_read(UC_ARM_REG_R0); v=uc.reg_read(UC_ARM_REG_R1)&0xffff; REG[r]=v; W.append((r,v)); ret(uc)
RD=[]
def h_r(uc,a,s,u): r=uc.reg_read(UC_ARM_REG_R0); RD.append(r); ret(uc,REG.get(r,0))
mu.hook_add(UC_HOOK_CODE,h_w,begin=0x96bc,end=0x96bc); mu.hook_add(UC_HOOK_CODE,h_r,begin=0x9716,end=0x9716)
def run(fn,args=()):
    for i,a in enumerate(args): mu.reg_write(UC_ARM_REG_R0+i,a)
    mu.reg_write(UC_ARM_REG_SP,SP0); mu.reg_write(UC_ARM_REG_LR,STOP|1); mu.emu_start(fn|1,STOP,count=400000)
    return mu.reg_read(UC_ARM_REG_R0)
def g8(k): return mu.mem_read(S+O[k],1)[0]
def g16(k): return struct.unpack('<H',mu.mem_read(S+O[k],2))[0]
def g32(k): return struct.unpack('<I',mu.mem_read(S+O[k],4))[0]
def s8(k,v): mu.mem_write(S+O[k],bytes([v]))
def s32(k,v): mu.mem_write(S+O[k],struct.pack('<I',v))
def label():
    buf=0x20003000; mu.mem_write(buf,bytes(32)); n=run(SYM['bw_label'],(buf,))
    return bytes(mu.mem_read(buf,32)).split(b'\0')[0].decode() if n else None
cfg=SYM['CFG']; CF=list(struct.unpack_from('<32I',img,cfg-B))
def setcfg(**kw):
    names=['bw_detect','bw_diag','bw_src','bw_scale_n','bw_scale_w','bw_thresh','bw_min','bw_skip']
    for k,v in kw.items(): mu.mem_write(cfg+4*(24+names.index(k)),struct.pack('<I',v))
print('--- 0. settings in this build ---')
print('   bw_detect,diag,src,scale_n,scale_w,thresh,min,skip =',CF[24:32])
check('CFG: tone decode still on, W/N detect OFF (D033: shelved)',CF[22]==1 and CF[24]==0)
check('glue CFG block holds all 32 words (tick_glue starts after it)',SYM['tick_glue']>=cfg+32*4)
run(SYM['hf_hook'],(145000000,))          # st_init
def tick(n=1,tx=0):
    for _ in range(n): run(SYM['bw_tick'],(tx,))
setcfg(bw_detect=1,bw_diag=1)   # the logic below is tested with the feature switched on in RAM
print('--- 1. measuring: read-only, skips the opening transient ---')
REG.update({0x43:0x4048|(2<<4),0x64:9000,0x6f:40}); W.clear(); RD.clear(); s8('rx',1)
tick(1); check('first RX tick: "BW ..." shown at once, no register read yet (opening transient skipped)',label()=='BW ...' and RD==[])
tick(3); check('ticks 2-4 still skipped',RD==[])
tick(1); check('tick 5: reads REG_43, REG_64, REG_6F only, never writes a register',sorted(set(RD))==[0x43,0x64,0x6f] and W==[])
check('wide channel recognised from REG_43 bits 5:4 = 2',g8('bw_chw')==1)
print('--- 2. calibration build label: raw peaks since the squelch opened ---')
setcfg(bw_diag=1); lb=label(); print('   label:',lb); check('shows "900/40" (REG_64 peak / 10, REG_6F peak)',lb=='900/40')
REG.update({0x64:4000,0x6f:20}); tick(2); check('lower readings do not lower the peak',label()=='900/40')
REG.update({0x64:12000,0x6f:45}); tick(1); check('higher reading raises it',label()=='1200/45')
OUT['diag']=label()
print('--- 2b. D032 diagnostic 2: live ~0.5 s averages of REG_6F / 65 / 63, cycling every ~2 s ---')
O.update(bw_cyc=486,bw_a6f=482)
setcfg(bw_diag=2); s8('rx',0); tick(1); s8('rx',1); W.clear(); RD.clear()
seq=[(40,10,2),(42,14,4)]*4
for i,(a,b,c) in enumerate(seq): REG.update({0x6f:a,0x65:b,0x63:c}); tick(1) if i else tick(5)
check('reads REG_43/6F/65/63 only, never writes',sorted(set(RD))==[0x43,0x63,0x65,0x6f] and W==[])
av=tuple(mu.mem_read(S+482,3)); print('   averages:',av)
check('averages of 8 samples: 6F 41, 65 12, 63 3',av==(41,12,3))
labs=[]
for k in range(3):
    mu.mem_write(S+486,bytes([k*30])); labs.append(label())
print('   cycle:',labs); check('label cycles "6F 41" -> "65 12" -> "63 3"',labs==['6F 41','65 12','63 3'])
OUT['diag2']=labs
print('--- 3. normal label (scale applied per channel mode) ---')
setcfg(bw_diag=0,bw_scale_w=4,bw_scale_n=2,bw_thresh=35,bw_min=200)
s8('rx',0); tick(1); s8('rx',1); REG.update({0x64:11500,0x6f:30,0x43:0x4048|(2<<4)}); tick(5)
lb=label(); print('   label:',lb); check('11500 x 4/1000 = 4.6 kHz on a wide channel: "W 4.6k", not amber',lb=='W 4.6k' and run(SYM['bw_label'],(0x20003000,)) and g16('bw_dev')==46)
OUT['W']=lb
s8('rx',0); tick(1); s8('rx',1); REG.update({0x64:5500,0x43:0x4048|(2<<4)}); tick(5)
lb=label(); print('   label:',lb); check('5500 x 4/1000 = 2.2 kHz on a wide channel: "N 2.2k"',lb=='N 2.2k' and g8('bw_chw')==1)
OUT['Nwarn']=lb
s8('rx',0); tick(1); s8('rx',1); REG.update({0x64:12000,0x43:0x4048|(0<<4)}); tick(5)
lb=label(); print('   label:',lb); check('narrow channel uses its own scale: 12000 x 2/1000 = 2.4 kHz, "N 2.4k"',lb=='N 2.4k' and g8('bw_chw')==0)
OUT['N']=lb
s8('rx',0); tick(1); s8('rx',1); REG.update({0x64:100}); tick(8)
check('carrier only (peak below bw_min): stays "BW ..."',label()=='BW ...')
print('--- 4. squelch closes / transmit ---')
s8('rx',0); tick(1); check('measuring only (no voice) when RX ends: tag gone at once',label() is None)
s8('rx',1); REG.update({0x64:11500,0x43:0x4048|(2<<4)}); tick(6); s8('rx',0); tick(1)
check('measured value held after RX ends (~3 s)',label()=='W 4.6k' and g8('bw_hold')==45)
tick(44); check('still shown 44 ticks later',label()=='W 4.6k')
tick(1); check('gone after 45 ticks',label() is None)
s8('rx',1); tick(6); W.clear(); RD.clear(); tick(3,tx=1); check('transmitting: no register access',RD==[] and W==[])
print('--- 5. tag windows ---')
HD=0x5000; OBJ=0x20008000
PIDS=struct.unpack_from('<39I',img,0x5a25c-B)
HP={}; RECT={HD:(0,16,159,127)}
def widget(i,rect): h=0x5100+len(HP); HP[i]=h; RECT[h]=rect
WM=[]
def lock(uc,a,s,u):
    h=uc.reg_read(UC_ARM_REG_R0); o=OBJ+(h&0xff)*16
    if h not in RECT: ret(uc,0); return
    mu.mem_write(o,struct.pack('<4h',*RECT[h])); ret(uc,o)
def gdi(uc,a,s,u): ret(uc,HP.get(uc.reg_read(UC_ARM_REG_R1),0) if uc.reg_read(UC_ARM_REG_R0)==HD else 0)
def cc(uc,a,s,u):
    sp=uc.reg_read(UC_ARM_REG_SP); x=[uc.reg_read(UC_ARM_REG_R0+i) for i in range(4)]+list(struct.unpack('<4I',mu.mem_read(sp,16)))
    h=0x6000+len(WM); WM.append(('create',)+tuple(x[:7])+(h,)); RECT[h]=(x[0],x[1],x[0]+x[2]-1,x[1]+x[3]-1); ret(uc,h)
GUI=[]
def grab(n):
    def f(uc,a,s,u):
        a0=[uc.reg_read(UC_ARM_REG_R0+i) for i in range(4)]
        if n=='str':
            s_=bytes(mu.mem_read(a0[0],24)).split(b'\0')[0].decode(); r=struct.unpack('<4h',mu.mem_read(a0[1],8)); GUI.append(('str',s_,r))
        else: GUI.append((n,)+tuple(a0))
        ret(uc,0)
    return f
for a,f in ((0x406f0,lock),(0x4079c,lambda uc,a,s,u:ret(uc)),(0x493cc,gdi),(0x48f98,cc),
            (0x4a15c,lambda uc,a,s,u:(WM.append(('del',uc.reg_read(UC_ARM_REG_R0))),ret(uc))),
            (0x498c0,lambda uc,a,s,u:(WM.append(('inv',uc.reg_read(UC_ARM_REG_R0))),ret(uc))),
            (0x42ba6,grab('color')),(0x41ae8,grab('fill')),(0x411c8,grab('str')),(0x42be0,grab('font')),(0x42cd4,grab('mode'))):
    mu.hook_add(UC_HOOK_CODE,f,begin=a,end=a)
# single VFO: power widget y32 h16 (dialog y16), freq row widget at y72 h14
widget(0x81b,(146,32,165,47)); widget(PIDS[5*3+0],(30,72,140,85))
setcfg(bw_diag=0); s8('layout',1); s32('hdlg',HD); s32('hw_meter',0x7000); s32('hw_wf',0); s8('txon',0); s32('hw_tag',0); s32('hw_bw',0); s8('tag_slot',0xff); s8('bw_slot',0xff)
s8('rx',0); tick(50); s8('rx',1); REG.update({0x64:11500,0x43:0x4048|(2<<4)}); tick(6)
WM.clear(); run(SYM['tag_update']); c=[w for w in WM if w[0]=='create']
print('   created:',c)
check('single VFO: W/N tag on the freq row at x110, y56 (72-16), 36x14, SHOW|HASTRANS',any(w[1:5]==(110,56,36,14) and w[5]==HD and w[6]==3 for w in c))
hb=g32('hw_bw'); OUT['single_rect']=(110,56,36,14)
WM.clear(); run(SYM['tag_update']); check('same text next tick: nothing created or repainted',WM==[])
REG[0x64]=12500; tick(1); WM.clear(); run(SYM['tag_update']); check('value rises: tag repainted, not re-created',[w[0] for w in WM]==['inv'] and WM[0][1]==hb)
def paint(cb,h):
    GUI.clear(); m=0x20003100; mu.mem_write(m,struct.pack('<iIII',0x0f,h,0,0)); run(cb,(m,)); return list(GUI)
cb=c[-1][7]; g=paint(cb,hb)
txt=[x for x in g if x[0]=='str']; fills=[x for x in g if x[0]=='fill']; cols=[x[1] for x in g if x[0]=='color']
print('   paint:',txt,[hex(x) for x in cols])
check('paints a green box (C_RX) with white "W 5.0k" centred',txt and txt[0][1]=='W 5.0k' and cols[0]==0xFF00A000 and cols[-1]==0xFFFFFFFF and txt[0][2]==(0,0,35,13))
OUT['single_label']=txt[0][1]
s8('rx',0); tick(1); s8('rx',1); REG.update({0x64:5500}); tick(6); run(SYM['tag_update'])
g=paint(cb,g32('hw_bw')); cols=[x[1] for x in g if x[0]=='color']; txt=[x for x in g if x[0]=='str']
check('narrow signal on a wide channel: amber box, black text "N 2.2k"',cols[0]==0xFFFFAA00 and cols[-1]==0xFF000000 and txt[0][1]=='N 2.2k')
s8('txon',1); WM.clear(); run(SYM['tag_update']); check('transmitting: W/N tag deleted',('del',hb) in WM or (g32('hw_bw')==0 and any(w[0]=='del' for w in WM)))
s8('txon',0)
# 3 VFOs: C receiving, power widget 0x81d at y79 h10 (dialog y16)
widget(0x81d,(148,79,157,88)); s8('layout',3); s8('rxslot',2); s8('hlcol',1)
REG.update({0x64:11500}); s8('rx',0); tick(1); s8('rx',1); tick(6)
WM.clear(); run(SYM['tag_update']); c=[w for w in WM if w[0]=='create']; print('   created:',[w[1:7] for w in c])
check('3 VFOs: W/N tag on panel C top row at x58, y63, 32x10, left of the tone tag (x92)',any(w[1:5]==(58,63,32,10) for w in c))
g=paint(cb,g32('hw_bw')); cols=[x[1] for x in g if x[0]=='color']; fonts=[x[1] for x in g if x[0]=='font']
check('panel C is green: white box, green text, 8 px font',cols[0]==0xFFFFFFFF and cols[-1]==0xFF00A000 and fonts==[0x68928])
setcfg(bw_diag=1); s8('txon',1); run(SYM['tag_update']); s8('txon',0); s8('rx',0); tick(1); s8('rx',1); tick(6); WM.clear(); run(SYM['tag_update']); c=[w for w in WM if w[0]=='create']
check('calibration build, 3 VFOs: wider tag x46..89 for the raw numbers',any(w[1:5]==(46,63,44,10) for w in c))
s8('layout',1); s8('rxslot',0xff); WM.clear(); run(SYM['tag_update']); c=[w for w in WM if w[0]=='create']
check('calibration build, single VFO: wider tag x98..145 on the freq row',any(w[1:5]==(98,56,48,14) for w in c))
print('--- 5b. D033: feature off -> no W/N tag at all ---')
setcfg(bw_detect=0); s32('hw_wf',0); s8('txon',0); s8('layout',1); s8('rxslot',0xff); WM.clear(); run(SYM['tag_update'])
check('bw_detect 0: W/N tag window removed and not re-created',g32('hw_bw')==0 and not any(w[0]=='create' and w[1] in (98,110) for w in WM))
setcfg(bw_detect=1)
print('--- 6. waterfall page (W1): tags replace the span labels while receiving ---')
setcfg(bw_diag=0); s32('hw_wf',0x7100); s8('wf_sig',0); s8('wfnew',0)
REG.update({0x64:11500,0x51:0,0x68:round(1413*10000/4843),0x69:0x8000}); s8('rx',0); tick(1); s8('rx',1); tick(6)
run(SYM['tone_tick'],(0,)); run(SYM['tone_tick'],(0,))
WM.clear(); run(SYM['tag_update'])
check('main-screen tags removed on the waterfall page',g32('hw_bw')==0 and g32('hw_tag')==0)
check('info line marked for repaint (on the next redraw tick, not at once)',g8('wfnew')==1 and g8('wf_sig')!=0 and not any(w[0]=='inv' for w in WM))
OUT['wf']=1
print('RESULT:','ALL CHECKS PASS' if ok else 'FAILURES PRESENT')
if len(sys.argv)>2: json.dump(OUT,open(sys.argv[2],'w'))
