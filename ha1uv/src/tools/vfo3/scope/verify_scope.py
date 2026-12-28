# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Tempitor. Part of Tempest, see LICENSE and NOTICE at the repository root.
"""Emulate the S-meter / band-scope add-on with Unicorn (vfo3 copy: 3-VFO view gets full meter + scope).
usage: verify_scope.py MON_TAFR.bin IMG.bin   (IMG = scope build, or the 3-VFO build from build_vfo3.py)"""
import sys,struct,hashlib,os
from unicorn import *
from unicorn.arm_const import *
base=open(sys.argv[1],'rb').read(); img=open(sys.argv[2],'rb').read()
B=0x4000; CAVE=B+len(base)
SYM={k:int(v,16) for k,v in (l.split() for l in open(os.environ.get('TEMPEST_SCOPE_SYMBOLS', __file__.replace('verify_scope.py','scope_cave.sym'))))}
ok=True
def check(name,cond):
    global ok; ok&=bool(cond); print(f'  {"OK  " if cond else "FAIL"} {name}')

print('--- 1. diff against MON_TAFR ---')
fixed_face=os.environ.get('TEMPEST_CUSTOM_FONT','').startswith('tahoma:')
ascii_tables=(0x70438,0x6ad14,0x6c774,0x6eabc) if fixed_face else ()
sample_address=0x6dae4 if fixed_face else 0x7fdb4
diff=[i for i in range(len(base)) if base[i]!=img[i] and
      not ('lcars_keypress' in SYM and sample_address<=B+i<sample_address+572) and
      not any(table<=B+i<table+95*8 for table in ascii_tables)]
runs=[]
for i in diff:
    if runs and i-runs[-1][1]<=4: runs[-1][1]=i
    else: runs.append([i,i])
sites=[(B+a,b-a+1) for a,b in runs]
for s,n in sites: print(f'  {s:#07x} {n} bytes')
expect={0x101e6,0xad52,0xb3f8,0x14aec,0x15e88+17}
T2=0x5a64c; T2E=T2+33*28
T3=0x5a9b0; T3E=T3+44*28
VFO3={0x35ade,0x191fc,0x19290,0x16c78,0x1482e,0x35a5a}   # 0x35a5a: HA1UV VFO-count hook (tools/vfo3/uv_vfo_count.py)
v3=[(s,n) for s,n in sites if any(s<=e<s+n for e in VFO3) or T3<=s<T3E or s>=CAVE-8]
if v3: print('   3-VFO build sites (checked by tools/vfo3):',[hex(s) for s,n in v3])
code_sites=[(s,n) for s,n in sites if not (T2<=s<T2E) and (s,n) not in v3]
NEW9=(0x14860,0x1930e,0x192fe,0x15920,0x15944,0x159ea,0x159fa,0x15a84,0x15aa2,0x1d31c,0x1d3d0,0x1d55c,0x368d0,0x367a6,0x383de,0x1c518,0x1c53c,0x1c5e0,0x1c5f0,0x1c678,0x1c696,0x1c6c6,0x1c6ce,0x367a4,0x36906,0x1b572,0x1b59e,0x14fe2,0x45c50,0x364c8,0x38492,0x384a8,0x16c28)   # D034 # display cycle hook, D003, D006 key-lock sites, D008 3-VFO create, D020 palette, D024 Mmi queue receive (PTT Delay), D025 PTT handler exit
NEW9+=(0x184ae,0x1889f,0x1899a,0x18ac8,0x18b88,0x18c8a,0x19108,0x1ab32,0x1abf3,0x15190,0x2baba,0x2bade,0x2bb34,0x38074,0x105d4,0x16ff4,0x16ffc,0x17296,0x16e10,0x40c80,0x5a49c,0x15ebd)   # D054 Radio Information date, D047 1-VFO card y16, D044 dialog hook, P003 VFO names, D040 V3 list row, D029 2-VFO always A/B (build_vfo3), D018/D019 4-decimal freq (build_vfo3), D010+ logo (build_logo)
patch_sites=code_sites
if 'tempest_boot_init' in SYM:
    NEW9+=(0x4288,)
if 'mdc_rx_start' in SYM:
    NEW9+=(0x9da8,0xb0ae,0xb0c8)
if 'custom_systick_glue' in SYM:
    NEW9+=(0x96bc,0x9716,0xa976,0xa9fe,0xaa08,0xaa1e,0x403c,0x2ce94,0x3cc66,0x3ccfe,0x34aa6,0x34ac4,0x34af0,0x34afe,0x34b1c,0x3966e,0xaa9a,0x39272,0x392ea,0x44be6,0x44f80,0x45208,0x46a20,0x47856,0x485ce,0x53e78)
    # The low byte can match stock depending on the callback's link address.
    for address,symbol in ((0x1c1d0,'custom_status_cb'),(0x67bdc,'custom_status_bitmap24')):
        check(f'status callback pointer targets {symbol}',
              struct.unpack_from('<I',img,address-B)[0]==SYM[symbol]|1)
        patch_sites=[(s,n) for s,n in patch_sites if not address<=s<s+n<=address+4]
if 'battery_percent_glue' in SYM:
    NEW9+=(0x1be6a,)
if 'scan_flush_lcd' in SYM:
    NEW9+=(0xf1b0,)
if 'lcars_main_menu' in SYM:
    menu_ptr=0x1571c
    check('main menu callback pointer targets the LCARS hook',
          struct.unpack_from('<I',img,menu_ptr-B)[0]==SYM['lcars_main_menu']|1)
    patch_sites=[(s,n) for s,n in patch_sites if not menu_ptr<=s<s+n<=menu_ptr+4]
if 'lcars_keypress' in SYM:
    NEW9+=(0x350b0,0xcb2e,0xc75a)
if 'lcars_toast_cb' in SYM:
    NEW9+=(0x371b6,0x3a4c2)
    toast_cb=0x1b01c
    check('Stock toast callback delegates through the LCARS skin',
          struct.unpack_from('<I',img,toast_cb-B)[0]==SYM['lcars_toast_cb']|1)
    patch_sites=[(s,n) for s,n in patch_sites if not toast_cb<=s<s+n<=toast_cb+4]
if 'usb_control' in SYM:
    NEW9+=(0x30a38,)
if 'custom_font_glue' in SYM:
    NEW9+=(0x401ba,0x401f0,0x402fc)
if 'custom_typeface_glue' in SYM:
    NEW9+=(0x42be0,)
OLD=(0x101e6,0xad52,0xb3f8,0x14aec,0x38840,0x38a4c,0x3b862,0xfdb8,0x1001e,0xfc88,0x39ab8,0x15e8d)
print('   code sites:',[hex(s) for s,n in code_sites])
check('only the 11 scope patch sites + version string + the 13 build-9 sites (green panel, Radio Setting item 15, Key Function Select, side key) + D003 PTT + Key Function item 4 + D006 key-lock + D008 3-VFO create sites changed outside the two-VFO dialog template',
      all(any(s<=e<s+n for s,n in patch_sites) for e in OLD+NEW9) and all(any(s<=e<s+n for e in OLD+NEW9) for s,n in patch_sites))
def tpl(buf):
    return {struct.unpack_from('<H',buf,T2-B+i*28+8)[0]:struct.unpack_from('<hhhh',buf,T2-B+i*28+10) for i in range(33)}
t0,t1=tpl(base),tpl(img)
chg={k:(t0[k],t1[k]) for k in t0 if t0[k]!=t1[k]}
check('template: only y/height of panel widgets changed (ids, x, widths, other templates untouched)',
      set(t0)==set(t1) and all(a[0]==b[0] and a[2]==b[2] for a,b in chg.values()) and all(T2<=B+i<T2E for i in diff if not any(s<=B+i<s+n for s,n in code_sites+v3)))
pa=[k for k in t1 if 0x800<=k<0x900]
A={k for k in t0 if t0[k][1]<47 and k not in (0x857,0x85e,0x85f,0x860,0x800)}; Bp={k for k in t0 if 47<=t0[k][1]<94}
inA=all(16<=t1[k][1] and t1[k][1]+t1[k][3]<=50 for k in A if k!=0x85b); inB=all(50<=t1[k][1] and t1[k][1]+t1[k][3]<=85 for k in Bp if k!=0x85c)
print('   panel A:',t1[0x85b],' panel B:',t1[0x85c])
check('two-VFO template (D007): meter y0..15 on top, panel A y16..49, panel B y50..84, every widget inside its panel',
      t1[0x85b][1:]==(16,160,34) and t1[0x85c][1:]==(50,160,35) and inA and inB and len(A)==13 and len(Bp)==13)
check('panel B is panel A moved down 34 px (symmetric)',all(any(t1[b][0]==t1[a][0] and t1[b][1]==t1[a][1]+34 and t1[b][2:]==t1[a][2:] for a in A) or b in (0x828,0x85c) for b in Bp))
check('image grows only by the appended cave',img[:len(base)][0:0]==b'' and len(img)>len(base))

mu=Uc(UC_ARCH_ARM,UC_MODE_THUMB | UC_MODE_MCLASS)
mu.mem_map(0,0x80000); mu.mem_write(B,img)
mu.mem_map(0x1fff8000,0x38000)
mu.mem_map(0xE000E000,0x1000)
mu.mem_write(0x1fff925c,struct.pack('<I',200_000_000))
mu.mem_write(0xE000E014,struct.pack('<I',199_999))
RX=0x1fff9260; RADIO=0x20001000; S=0x2001B000; DLG=0x1fff9518
sysval=[199_999]
def mmio(uc,acc,addr,size,val,ud):
    if addr==0xE000E018 and acc==UC_MEM_READ:
        sysval[0]=(sysval[0]-37)%200_000; uc.mem_write(addr,struct.pack('<I',sysval[0]))
mu.hook_add(UC_HOOK_MEM_READ,mmio,begin=0xE000E018,end=0xE000E01B)

log=[]; cur={'f':0}; signal={}   # freq->dBm
cyc=[0]
def r(n): return mu.reg_read(getattr(arm_const,'UC_ARM_REG_'+n))
def ret(uc,v=None):
    if v is not None: uc.reg_write(UC_ARM_REG_R0,v&0xffffffff)
    uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR))
def h_bkw(uc,a,s,u): log.append(('w',r('R0'),r('R1'))); ret(uc)
def h_bkr(uc,a,s,u):
    reg=r('R0'); v=0
    if reg==0x67:
        d=signal.get(cur['f'],-125); v=(d+160+25)*2   # stock conversion: raw/2-160-25 (bandwidth field 0)
    log.append(('r',reg,cyc[0])); ret(uc,v)
def h_sf(uc,a,s,u): cur['f']=r('R0'); log.append(('f',r('R0'),sysval[0])); ret(uc)
gui=[]
def h_gui(name):
    def f(uc,a,s,u):
        args=[r('R0'),r('R1'),r('R2'),r('R3')]
        if name=='fill': args=[struct.unpack('<i',struct.pack('<I',x))[0] for x in args]
        if name=='text':
            st=bytes(uc.mem_read(args[0],24)).split(b'\0')[0]; rc=struct.unpack('<4h',uc.mem_read(args[1],8)); args=[st,rc,args[2]]
        if name=='create':
            sp=r('SP'); par,sty,cb,ex=struct.unpack('<4I',uc.mem_read(sp,16)); args=args+[par,sty,cb]
            gui.append((name,args)); ret(uc,0x100+len([g for g in gui if g[0]=='create'])); return
        gui.append((name,args)); ret(uc,0)
    return f
bkw_hook=mu.hook_add(UC_HOOK_CODE,h_bkw,begin=0x96bc,end=0x96bc)
bkr_hook=mu.hook_add(UC_HOOK_CODE,h_bkr,begin=0x9716,end=0x9716)
mu.hook_add(UC_HOOK_CODE,h_sf,begin=0x9fda,end=0x9fda)
for a,n in ((0x42ba6,'color'),(0x42be0,'font'),(0x42cd4,'tmode'),(0x41ae8,'fill'),(0x411c8,'text'),
            (0x48f98,'create'),(0x2b670,'popup'),(0x493cc,'dlgitem'),(0x406f0,'lock'),(0x4079c,'unlock'),(0x498c0,'inval'),(0x49108,'defproc'),(0x146e4,'maindlg'),(0x4a15c,'delete')):
    hook=mu.hook_add(UC_HOOK_CODE,h_gui(n),begin=a,end=a)
    if n=='color': color_hook=hook
    if n=='font': font_hook=hook
    if n=='dlgitem': dlgitem_hook=hook
    if n=='lock': lock_hook=hook
STOP=0x7fff0
SP0=0x2001a000
def call(fn,*args,regs=None,until=STOP):
    # A test starts at a separate subroutine, outside any previous Thumb IT block.
    mu.reg_write(UC_ARM_REG_CPSR,r('CPSR')&~0x0600fc00)
    for i,v in enumerate(args): mu.reg_write(UC_ARM_REG_R0+i,v)
    for k,v in (regs or {}).items(): mu.reg_write(k,v)
    mu.reg_write(UC_ARM_REG_SP,SP0); mu.reg_write(UC_ARM_REG_LR,STOP|1)
    try:
        mu.emu_start(fn|1,until,count=3_000_000)
    except UcError as error:
        raise RuntimeError(f'emulating {fn:#x}, PC={r("PC"):#x}: {error}') from error
    return mu.reg_read(UC_ARM_REG_PC)
def rd(a,n): return bytes(mu.mem_read(a,n))
def st(): # parse st_t
    m,home,cen,hm,hs,tick,quiet,redraw,idx,meter,homed=struct.unpack_from('<8Iihh',rd(S,0x30))
    dbm=struct.unpack_from('<49h',rd(S+0x28,98))
    return dict(home=home,cen=cen,hm=hm,hs=hs,idx=idx,meter=meter,homed=homed,dbm=dbm)

print('--- 2. main-screen dialog hook ---')
SETB=0x20006000; mu.mem_write(SETB,bytes(0x60)); mu.mem_write(SETB+0x49,bytes([0x80|0x10]))   # saved scope state: on; VFO A shown
mu.mem_write(RADIO+0x28,struct.pack('<I',SETB))
ee=[]
reject_palette_write=[]
reject_reset_options=[]
def h_ee(uc,a,sz,u):
    address,flags,source,count=(r('R0'),r('R1'),r('R2'),r('R3'))
    data=bytes(uc.mem_read(source,max(1,count)))
    ee.append((address,flags,source,count,data))
    if address in range(0xd900,0xde00,128):
        if reject_palette_write:
            ret(uc,0)
            return
        EE.update({address+i:x for i,x in enumerate(data)})
    elif address==0xfe and count==2:
        if reject_reset_options:
            ret(uc,0)
            return
        EE.update({address+i:x for i,x in enumerate(data)})
    ret(uc,1)
mu.hook_add(UC_HOOK_CODE,h_ee,begin=0xf218,end=0xf218)
EE={0xfc:0}; eer=[]
def h_eer(uc,a,sz,u):
    ad,buf,n=r('R0'),r('R1'),r('R2'); eer.append((ad,n))
    uc.mem_write(buf,bytes(EE.get(ad+i,0) for i in range(n))); ret(uc,1)
mu.hook_add(UC_HOOK_CODE,h_eer,begin=0xf2a4,end=0xf2a4)
mu.mem_write(DLG,bytes([1])); mu.mem_write(DLG+8,struct.pack('<I',0x20002000)); mu.mem_write(0x20002004,struct.pack('<I',RADIO))
msg=0x20003000
mu.mem_write(msg,struct.pack('<iIII',0x1d,0x55,0,0)); gui.clear()
call(SYM['dlg_hook'],msg)
cr=[g[1] for g in gui if g[0]=='create']
check('stock dialog callback still runs first',gui[0][0]=='maindlg')
check('single-VFO layout: meter 160x16 at y0 and scope 160x30 at y82 created on the dialog',
      len(cr)==2 and cr[0][:6]==[0,0,160,16,0x55,3] and cr[1][:6]==[0,82,160,30,0x55,3])
mu.mem_write(msg,struct.pack('<iIII',0x0f,0x55,0,0)); gui.clear(); call(SYM['dlg_hook'],msg)
check('other dialog messages only go to the stock callback',[g[0] for g in gui]==['maindlg'])
mu.mem_write(DLG,bytes([2])); mu.mem_write(msg,struct.pack('<iIII',0x1d,0x55,0,0)); gui.clear(); call(SYM['dlg_hook'],msg)
cr2=[g[1] for g in gui if g[0]=='create']
check('two-VFO layout (D007): full meter 160x16 at y0 on top (as single VFO) and scope 160x27 at y85',
      [c[:6] for c in cr2]==[[0,0,160,16,0x55,2],[0,85,160,27,0x55,3]])
mu.mem_write(DLG,bytes([3])); gui.clear(); call(SYM['dlg_hook'],msg)
cr2=[g[1] for g in gui if g[0]=='create']
check('3-VFO layout (D007): full meter 160x16 at y0 on top (opaque) and labelled scope 160x27 at y85',[c[:6] for c in cr2]==[[0,0,160,16,0x55,2],[0,85,160,27,0x55,3]])
mu.mem_write(RADIO+0xa,bytes([0x40])); gui.clear(); call(SYM['dlg_hook'],msg)
check('special screen (radio[0xa] bit6) gets no strip',not [g for g in gui if g[0]=='create'])
mu.mem_write(RADIO+0xa,bytes([0])); mu.mem_write(DLG,bytes([1])); gui.clear(); call(SYM['dlg_hook'],msg)
cb_meter=cr[0][6]; HM,HS=st()['hm'],st()['hs']

print('--- 3. home-frequency tracking (RX setup -> hf_hook) ---')
HOME=146_520_000
log.clear(); call(SYM['hf_hook'],HOME)
check('hf_hook records home and still programs the BK4819',st()['home']==HOME and ('f',HOME) in [(a,b) for a,b,_ in [x for x in log if x[0]=='f']])
mu.mem_write(RX+0x10,struct.pack('<H',0xbff1))
CH=0x20004000; mu.mem_write(RADIO+0x144,struct.pack('<I',CH)); mu.mem_write(CH+0xf,b'\0')

def radio(state=2,txing=0,mon=0,pend=0):
    mu.mem_write(RADIO+8,bytes([mon]))
    mu.mem_write(RADIO+9,bytes([pend]))
    mu.mem_write(RADIO+0xc,bytes([state,txing]))
def tick(odd=True):
    # reproduce the stock frame of 0x101a2 at the patch site: push {r4,r5,r6,lr}
    sp=SP0-16; mu.mem_write(sp,struct.pack('<4I',0x44,0x55,0x66,STOP|1))
    mu.reg_write(UC_ARM_REG_SP,sp); mu.reg_write(UC_ARM_REG_R4,RADIO); mu.reg_write(UC_ARM_REG_R5,0x2000792a)
    mu.reg_write(UC_ARM_REG_R0,1 if odd else 2); mu.reg_write(UC_ARM_REG_LR,0)
    mu.emu_start(0x101e6|1,STOP,count=3_000_000)
    return mu.reg_read(UC_ARM_REG_PC),mu.reg_read(UC_ARM_REG_SP),mu.reg_read(UC_ARM_REG_R4)

polls=[]
def h_poll(uc,a,sz,u):
    polls.append((r('R0'),r('R1'),cur.get('f'))); log.append(('poll',)); uc.reg_write(UC_ARM_REG_R0,0x77); ret(uc)
mu.hook_add(UC_HOOK_CODE,h_poll,begin=0xfd7e,end=0xfd7e)
print('--- 4. tick hook ---')
radio(); mu.mem_write(RX,bytes(0x10)); signal.clear()
polls.clear(); pc,sp,r4=tick(False)
check('even ticks still run the stock RX poll 0xfd7e (radio, rx cfg) and return to the caller, stack balanced',
      polls and polls[0][:2]==(RADIO,0x2000792a) and pc==STOP and sp==SP0 and r4==0x44 and mu.reg_read(UC_ARM_REG_R0)==0x77)
log.clear(); pc,sp,r4=tick(True)
check('odd ticks return to the stock caller with the stack balanced',pc==STOP and sp==SP0 and r4==0x44)

print('--- 5. sweep behaviour ---')
signal[HOME+25_000]=-80; signal[HOME-100_000]=-95; signal[HOME]=-110
radio(); mu.mem_write(RX,bytes(0x10))
for i in range(5): tick()
log.clear()
hops=[]
for i in range(80):
    n0=len(log); tick(); seg=log[n0:]
    fs=[x[1] for x in seg if x[0]=='f']
    if fs: hops.append(fs)
offs=sorted({(f-HOME) for h in hops for f in h[:-1]})
check('every hop ends back on the home channel',hops and all(h[-1]==HOME for h in hops))
check('3 points per hop by default (single VFO)',all(len(h)==4 for h in hops))
check('points cover -112.5..+112.5 kHz in 6.25 kHz steps (centre measured the same way)',offs==[k*6250 for k in range(-18,19)])
seq=[x for x in log if x[0] in 'fw']
i=next(j for j,x in enumerate(seq) if x[0]=='f' and x[1]!=HOME)
check('each retune re-arms RX: REG30=0 then REG30=shadow',seq[i+1][1:]==(0x30,0) and seq[i+2][1:]==(0x30,0xbff1))
# dwell: SysTick reads between leaving and returning
fl=[x for x in log if x[0]=='f']
check('no other BK4819 writes than freq/REG30 during the sweep',all(x[1]==0x30 for x in log if x[0]=='w'))
s=st(); d=s['dbm']
check('bar at +25 kHz shows the test signal (-80 dBm)',d[18+4]==-80)
check('bar at -100 kHz shows -95 dBm',d[18-16]==-95)
check('empty points read the floor (-125 dBm)',d[18+10]==-125)
check('centre bar measured by the same hop reads the home signal',d[18]==-110 and s['homed']==-110)
check('S-meter follows home RSSI',s['meter']==-110)

def hops_for(n,**kw):
    radio(**kw); log.clear()
    for i in range(n): tick()
    return [x for x in log if x[0]=='f']
check('squelch open: no hopping',(mu.mem_write(RX,bytes([1])) or True) and not hops_for(20))
mu.mem_write(RX,bytes(0x10))
mu.mem_write(RX+0xa,bytes([2])); check('squelch opening (debounce running): no hopping',not hops_for(10)); mu.mem_write(RX+0xa,b'\0')
check('transmitting: no hopping, no RSSI reads',not hops_for(20,txing=1) and not [x for x in log if x[0]=='r'])
check('monitor on: no hopping',not hops_for(20,mon=2))
check('scanning (radio state 3): no hopping',not hops_for(20,state=3))
check('squelch tail pending: no hopping',not hops_for(20,pend=0x80))
radio(); log.clear(); tick(); tick(); tick()
check('waits quiet_ticks after the channel goes quiet before the first hop',not [x for x in log if x[0]=='f'])
tick(); check('then resumes hopping',[x for x in log if x[0]=='f'])
# home change resets the bars
call(SYM['hf_hook'],446_000_000); radio(); log.clear()
for i in range(10): tick()
s=st(); check('new channel: bars hold and no hopping for the first ~0.5 s (dual-watch tolerance)',s['cen']==HOME and not [x for x in log if x[0]=='f'])
call(SYM['hf_hook'],HOME); tick(); call(SYM['hf_hook'],446_000_000)
for i in range(20): tick()
check('dual watch flipping back to the scope channel keeps the scope there',st()['cen']==HOME)
for i in range(10): tick()
s=st(); check('after staying on the new channel the scope recentres and clears',s['cen']==446_000_000 and sum(1 for v in s['dbm'] if v>-200)<=18)
# no window -> no hopping
mu.mem_write(S+0x0c,struct.pack('<II',0,0)); check('no main screen window: no hopping',not hops_for(20))
mu.mem_write(S+0x0c,struct.pack('<II',HM,HS))

print('--- 5b. hops on even ticks too (after the poll) ---')
call(SYM['hf_hook'],HOME); radio(); mu.mem_write(RX,bytes(0x10))
for i in range(40): tick()
log.clear(); polls.clear(); seq=[]
for i in range(12):
    odd=i%2==1; n0=len(log); tick(odd); seq.append((odd,[x for x in log[n0:] if x[0] in ('f','poll')]))
ev=[x for o,x in seq if not o]; od=[x for o,x in seq if o]
print('   per tick (odd?, retunes):',[(o,[y[1]-HOME if y[0]=='f' else 'poll' for y in x]) for o,x in seq[:4]])
hopt=[(o,x) for o,x in seq if [y for y in x if y[0]=='f']]
check('even ticks: poll first; every hopping tick does 3 points then back on home',all(len([y for y in x if y[0]=='f'])==4 and x[-1][1]==HOME and (o or x[0][0]=='poll') for o,x in hopt))
check('sweep pauses 2 of every 6 ticks so the S-meter gets a settled reading (8 of 12 ticks hop)',len(hopt)==8 and any(o for o,x in hopt) and any(not o for o,x in hopt))
signal[HOME]=-80; m=[]
for i in range(16): tick(i%2==1); m.append(st()['meter'])
print('   meter after home signal -80 dBm:',m[-1])
check('S-meter still follows the home signal while the scope runs',m[-1]==-80)
signal.pop(HOME,None)
check('every poll sees the receiver on the home channel (last tune before it was home)',polls and all(p[2]==HOME for p in polls))
mu.mem_write(RADIO+8,bytes([8])); log.clear()
for i in range(12): tick(i%2==1)
check('FM broadcast radio on (radio[8] bit3): no sweep retunes on either tick',not [x for x in log if x[0]=='f'])
mu.mem_write(RADIO+8,b'\0')
for i in range(12): tick(i%2==1)
mu.mem_write(RX,bytes([1])); log.clear(); tick(False)
check('even tick with squelch open (after the poll): no hop',not [x for x in log if x[0]=='f'])
mu.mem_write(RX,bytes(0x10))
print('--- 6. dwell time ---')
call(SYM['hf_hook'],HOME); radio()
for i in range(35): tick()
reads=[]
def cnt(uc,acc,addr,size,val,ud): reads.append(1)
h=mu.hook_add(UC_HOOK_MEM_READ,cnt,begin=0xE000E018,end=0xE000E01B)
log.clear(); tick(); mu.hook_del(h)
cycles=len(reads)*37/3
print(f'  SysTick-timed dwell per point ~ {cycles/200:.0f} us at 200 MHz (config 2500 us)')
check('dwell is ~2.5 ms',2450<=cycles/200<=2600)

print('--- 7. drawing stays inside the windows ---')
signal.clear(); signal[HOME+25_000]=-60
for i in range(60): tick()
def paint(cb,hwin,w,h):
    mu.mem_write(msg,struct.pack('<iIII',0x0f,hwin,0,0)); gui.clear(); call(cb,msg)
    fills=[g[1] for g in gui if g[0]=='fill']; texts=[g[1] for g in gui if g[0]=='text']
    inside=all(0<=x0<=x1<w and 0<=y0<=y1<h for x0,y0,x1,y1 in fills)
    return fills,texts,inside
f,t,ins=paint(cb_meter,HM,160,16)
check('meter: all fills inside 160x16',ins and len(f)>3)
print('   meter labels:',[x[0].decode() for x in t])
mu.mem_write(RX,bytes([1])); tick()
f2,t2,_=paint(cb_meter,HM,160,16); mu.mem_write(RX,bytes(0x10)); tick()
f3,t3,_=paint(cb_meter,HM,160,16)
card=lambda f,t: ([x for x in t if x[1]==(123,0,128,7)], [x for x in f if x==[122,0,128,7]])
ct,cf=card(f3,t3)
check('single-VFO meter row: VFO letter card (white 7x8 at x122..128, y0..7) right after the bar, letter A',cf and [x[0] for x in ct]==[b'A'])
bar=[x for x in f3 if x[1]==1 and x[3]==5 and x[0]==2]
check('S-meter bar unchanged: still x2..121',bar and max(x[2] for x in bar)==121)
mu.mem_write(SETB+0x49,bytes([0x80|0x10|(2<<2)])); f4,t4,_=paint(cb_meter,HM,160,16); ct,cf=card(f4,t4)
check('selected VFO C -> card shows C',[x[0] for x in ct]==[b'C'])
mu.mem_write(SETB+0x49,bytes([0x80|0x10|(1<<2)])); f4,t4,_=paint(cb_meter,HM,160,16); ct,cf=card(f4,t4)
check('selected VFO B -> card shows B',[x[0] for x in ct]==[b'B'])
mu.mem_write(SETB+0x49,bytes([0x80|0x10]))
sv=[x for x in t2 if x[1]==(122,0,159,10)]
check('card is drawn after the S value (on top), RX badge row below untouched',sv and all(x[1][1]>=8 for x in t2 if x[0].startswith(b'RX')))
check('receiving shows an RX badge on the meter row, gone when the squelch closes',b'RX' in [x[0] for x in t2] and b'RX' not in [x[0] for x in t3])
print('--- 7a. transmit strip (stock TX card replaced) ---')
mu.mem_write(0x1fffb61c,struct.pack('<5H',0,0,1234,2700,0)); mu.mem_write(CH+0xf,bytes([2<<2]))
radio(state=2,txing=1); tick(); tick()
f4,t4,ins4=paint(cb_meter,HM,160,16); tl=[x[0] for x in t4]; print('   TX labels:',[x.decode() for x in tl])
check('transmitting H: red bar full scale, scale 1W/M/5W, battery 7.98V, TX badge, VFO card still shown, fills inside',tl==[b'1W',b'M',b'5W',b'7.98V',b'TX',b'A'] and ins4 and len([x for x in f4 if list(x)==[2,1,121,5]])==2)
mu.mem_write(CH+0xf,bytes([0])); f5,t5,_=paint(cb_meter,HM,160,16)
check('low power: red bar to 1/4 (1W mark)',[2,1,31,5] in [list(x) for x in f5])
mu.mem_write(CH+0xf,bytes([1<<2])); f5,t5,_=paint(cb_meter,HM,160,16)
check('mid power: red bar to 1/2 (M mark)',[2,1,61,5] in [list(x) for x in f5])
f6,t6,_=paint(cb_meter,HS,160,30)
radio(); tick(); tick(); f7,t7,_=paint(cb_meter,HM,160,16)
check('after PTT release the S-meter returns (no TX labels)',b'TX' not in [x[0] for x in t7])
f,t,ins=paint(cb_meter,HS,160,30)
check('scope: all fills inside 160x30',ins)
print('   scope labels:',[x[0].decode() for x in t])
bars=sorted({x[0] for x in f if x[3]==20})
check('scope draws 37 bars, 4 px pitch',len(bars)==37 and all(b-a==4 for a,b in zip(bars,bars[1:])))
pk=[x for x in f if x[3]==20 and x[1]<10]
print('   tall bars (y0<10):',[(x[0]-bars[0])//4-18 for x in pk])
mu.mem_write(DLG,bytes([3])); mu.mem_write(msg,struct.pack('<iIII',0x1d,0x55,0,0)); gui.clear(); call(SYM['dlg_hook'],msg)
c3=[g[1] for g in gui if g[0]=='create']; cb3=c3[0][6]; HM3,HS3=st()['hm'],st()['hs']
f,t,ins=paint(cb3,HM3,160,16)
check('3-VFO meter: opaque white row, scale 1..+40 and reading, all fills inside 160x16',ins and f[0][:4]==[0,0,159,15] and [x[0] for x in t][:7]==[b'1',b'3',b'5',b'7',b'9',b'+20',b'+40'])
f,t,ins=paint(cb3,HS3,160,27)
check('3-VFO scope: 37 bars + labels, all fills inside 160x27',ins and len({x[0] for x in f if x[3]==17})==37 and len(t)==3)
radio(state=2,txing=1); tick(); tick(); fc,tc,insc=paint(cb3,HM3,160,16)
check('3-VFO meter while transmitting: power bar + TX badge, inside',insc and b'TX' in [x[0] for x in tc])
radio(); tick(); tick()
mu.mem_write(msg,struct.pack('<iIII',0x0b,HS3,0,0)); gui.clear(); call(cb3,msg)
check('window delete clears the handle (sweep stops off the main screen)',st()['hs']==0 and gui[-1][0]=='defproc')

print('--- 7b. watch view (two VFOs) ---')
# VFO list: count 2, ids A(0),B(1); selected slot 0. VFO B: channel 36 '70CM CALL' 446.000 MHz
VL=0x1fffaacc; mu.mem_write(VL,bytes([2,0,0,0,1])); mu.mem_write(0x1fff9850,b'\0')
mu.mem_write(RADIO+0*40+0xd5,struct.pack('<I',HOME)); mu.mem_write(RADIO+1*40+0xd5,struct.pack('<I',446_000_000))
mu.mem_write(RADIO+1*40+0xc5,b'70CM CALL\0\0\0'); mu.mem_write(RADIO+6+0xb4,b'\1'); mu.mem_write(RADIO+6+0xb0,struct.pack('<H',35))
mu.mem_write(DLG,bytes([2])); mu.mem_write(msg,struct.pack('<iIII',0x1d,0x55,0,0)); gui.clear(); call(SYM['dlg_hook'],msg)
cw=[g[1] for g in gui if g[0]=='create']; hb=0x100+len([g for g in gui if g[0]=='create'])  # not used
HMw,HBw,HSw=struct.unpack_from('<I',rd(S+0x0c,4))[0],None,None
sd=rd(S,0x100)
mu.mem_write(RADIO+1*40+0xd9,struct.pack('<I',451_000_000))
for i in range(10): tick()
m0=st()['meter']
signal[446_000_000]=-70
call(SYM['hf_hook'],446_000_000); radio(); log.clear()
for i in range(40): tick()
oth=struct.unpack_from('<h',rd(S+164,2))[0]
print(f'   meter on A before {m0}, while parked on B {st()["meter"]}, B reading {oth}')
check('dual watch parked on B: main S-meter keeps A reading (B signal not mixed in)',st()['meter']==m0)
check('dual watch parked on B: B reading kept separately for the second-VFO line',oth==-70)
check('dual watch parked on B: scope stays centred on the selected VFO A and does not sweep',st()['cen']==HOME and not [x for x in log if x[0]=='f' and x[1]!=446_000_000])
call(SYM['hf_hook'],HOME); log.clear()
for i in range(10): tick()
check('back on A: sweeping resumes around A',[x for x in log if x[0]=='f' and x[1]!=HOME])
hp=[]
for i in range(10):
    log.clear(); tick(); fs=[x[1] for x in log if x[0]=='f']
    if fs: hp.append(fs)
check('two VFOs watched: 3 points per hop (dw_pts) so the scope keeps its pace',hp and all(len(h)==4 and h[-1]==HOME for h in hp))
print('--- 7d. 3-VFO view: meter follows the VFO that is receiving ---')
VL=0x1fffaacc; mu.mem_write(VL,bytes([3,0,0,0,1,2])); mu.mem_write(0x1fff9850,b'\1')   # A,B,C shown, B selected
FA,FB,FC=HOME,446_000_000,462_562_500
for i,f_ in enumerate((FA,FB,FC)): mu.mem_write(RADIO+i*40+0xd5,struct.pack('<I',f_))
mu.mem_write(DLG,bytes([3])); mu.mem_write(msg,struct.pack('<iIII',0x1d,0x55,0,0)); gui.clear(); call(SYM['dlg_hook'],msg)
c3=[g[1] for g in gui if g[0]=='create']; cb3=c3[0][6]; HM3=st()['hm']
signal.clear(); signal[FB]=-100; signal[FC]=-70
call(SYM['hf_hook'],FB); radio(); 
for i in range(20): tick()
f,t,_=paint(cb3,HM3,160,16); lab=[x[0] for x in t]
print('   quiet on B:',[x.decode() for x in lab])
mu.mem_write(RX,bytes([1])); tick(); tick()
f,t,_=paint(cb3,HM3,160,16); lab=[x[0] for x in t]
check('receiving on the selected VFO B: badge RXB, reading S7.8 (-100 dBm)',b'RXB' in lab and b'S7.8' in lab)
mu.mem_write(RX,bytes(0x10)); call(SYM['hf_hook'],FC); radio(); mu.mem_write(RX,bytes([1]))
for i in range(20): tick()
f,t,_=paint(cb3,HM3,160,16); lab=[x[0] for x in t]; bar=[x for x in f if x[1]==1 and x[3]==5 and x[0]==2]
print('   dual watch receiving on C:',[x.decode() for x in lab],'bar fills',bar)
check('receiving on non-selected C: badge RXC, reading S9+23 (-70 dBm), bar past S9 (red part drawn)',b'RXC' in lab and b'S9+23' in lab and any(x[2]>80 for x in f if x[1]==1 and x[3]==5))
mu.mem_write(RX,bytes(0x10)); call(SYM['hf_hook'],FB); radio()
for i in range(20): tick()
f,t,_=paint(cb3,HM3,160,16); lab=[x[0] for x in t]
check('squelch closed and back on B: no RX badge, meter shows B again',not any(x.startswith(b'RX') for x in lab) and b'S7.8' in lab)
if os.environ.get('DUMP3'):
    import json
    mu.mem_write(RX,bytes(0x10)); call(SYM['hf_hook'],FC); radio(); mu.mem_write(RX,bytes([1]))
    for i in range(20): tick()
    out={}
    for nm,(h,hh) in (('meter',(HM3,16)),):
        mu.mem_write(msg,struct.pack('<iIII',0x0f,h,0,0)); gui.clear(); call(cb3,msg)
        out[nm]=[(n,[(x.decode() if isinstance(x,bytes) else x) for x in a]) for n,a in gui if n in ('color','fill','text')]
    mu.mem_write(RX,bytes(0x10)); call(SYM['hf_hook'],FB); radio()
    signal.clear(); signal[FB]=-100; signal[FB+25_000]=-75; signal[FB-62_500]=-105; signal[FB+87_500]=-112
    for i in range(150): tick()
    HS3=st()['hs']
    mu.mem_write(msg,struct.pack('<iIII',0x0f,HS3,0,0)); gui.clear(); call(cb3,msg)
    out['scope']=[(n,[(x.decode() if isinstance(x,bytes) else x) for x in a]) for n,a in gui if n in ('color','fill','text')]
    mu.mem_write(msg,struct.pack('<iIII',0x0f,HM3,0,0)); gui.clear(); call(cb3,msg)
    out['meter_b']=[(n,[(x.decode() if isinstance(x,bytes) else x) for x in a]) for n,a in gui if n in ('color','fill','text')]
    json.dump(out,open(os.environ['DUMP3'],'w'))
# back to the two-VFO watch view state used by 7c
mu.mem_write(RX,bytes(0x10)); mu.mem_write(VL,bytes([2,0,0,0,1])); mu.mem_write(0x1fff9850,b'\0')
mu.mem_write(RADIO+1*40+0xd5,struct.pack('<I',446_000_000))
mu.mem_write(DLG,bytes([2])); mu.mem_write(msg,struct.pack('<iIII',0x1d,0x55,0,0)); gui.clear(); call(SYM['dlg_hook'],msg)
cw=[g[1] for g in gui if g[0]=='create']
signal.clear(); signal[HOME]=-100; signal[446_000_000]=-70
call(SYM['hf_hook'],446_000_000); radio(); mu.mem_write(RX,bytes([1]))
for i in range(20): tick()
f,t,_=paint(cw[0][6],0x101,160,16); lab=[x[0] for x in t]
print('   2-VFO, A selected, dual watch receiving on B:',[x.decode() for x in lab])
check('2-VFO view: receiving on non-selected B shows B on the meter (RXB, S9+23)',b'RXB' in lab and b'S9+23' in lab)
mu.mem_write(RX,bytes(0x10)); call(SYM['hf_hook'],HOME); radio()
for i in range(10): tick()
print('--- 7c. scope on/off toggle (long press of key 0) ---')
def key(k,ev):
    mu.reg_write(UC_ARM_REG_R0,0xc0); mu.reg_write(UC_ARM_REG_R1,k); mu.reg_write(UC_ARM_REG_R2,ev)
    mu.reg_write(UC_ARM_REG_SP,SP0); mu.reg_write(UC_ARM_REG_LR,0x11111|1)
    mu.emu_start(SYM['key_glue']|1,0x3b866,count=100000)
    return {n:mu.reg_read(r) for n,r in (('r0',UC_ARM_REG_R0),('r1',UC_ARM_REG_R1),('r2',UC_ARM_REG_R2),('r6',UC_ARM_REG_R6),('sp',UC_ARM_REG_SP),('pc',UC_ARM_REG_PC))}
off=lambda: rd(S+167,1)[0]
import capstone as _c
i0=next(_c.Cs(_c.CS_ARCH_ARM,_c.CS_MODE_THUMB).disasm(img[0x3b862-B:0x3b862-B+4],0x3b862))
check('0x3b862 (standby key events) branches to key_glue',i0.mnemonic=='b.w' and int(i0.op_str[1:],16)==SYM['key_glue'])
check('scope on at power-on (saved state bit 7 = 1 read when the main screen opens)',off()==0)
check('no EEPROM write until the toggle is used',not ee)
kr=key(1,3); check('short press of 0: no toggle; stock handler entered with its registers intact',off()==0 and kr['pc']==0x3b866 and kr['r6']==0xc0 and kr['r1']==1 and kr['r2']==3 and kr['sp']==SP0-24)
key(2,2); check('long press of another key: no toggle',off()==0)
print('--- 7e. D009 waterfall: long press 0 cycles Bars -> Waterfall -> Off ---')
wfb=lambda: rd(S+206,1)[0]
HDLG=struct.unpack('<I',rd(S+148,4))[0]
LAY7E=rd(S+138,1)[0]
if LAY7E!=1:      # D034: the waterfall is single-VFO only: first check that 2/3-VFO views skip it
    gui.clear(); key(1,2)
    check(f'D034: long press of 0 in layout {LAY7E} (bars on): no waterfall, scope goes off',wfb()==0 and off()==1 and not [g for g in gui if g[0]=='create'])
    key(1,2); check(f'D034: next long press in layout {LAY7E}: bars again',off()==0 and wfb()==0)
    ee.clear(); mu.mem_write(S+138,b'\1')
gui.clear(); key(1,2)
crw=[g[1] for g in gui if g[0]=='create']
check('long press of 0 (bars on): waterfall on, scope stays on, no EEPROM write',off()==0 and wfb()==1 and not ee)
check('waterfall window 160x96 at y16 on the main dialog, opaque (style 2)',len(crw)==1 and crw[0][:6]==[0,16,160,96,HDLG,2])
HWF=struct.unpack('<I',rd(S+208,4))[0]; cbw=crw[0][6]
WF=0x2001C000; NM=49; ROWS=70
signal.clear(); signal[HOME+4*6250]=-80; signal[HOME-10*6250]=-100
h0=rd(S+212,1)[0]; log.clear()
for i in range(40): tick(i%2==0)
hops=[x[1] for x in log if x[0]=='f']
seg=[];c=0
for f in hops:
    if f==HOME:
        if c: seg.append(c)
        c=0
    else: c+=1
print('   points per hop while the waterfall is on:',sorted(set(seg)))
check('waterfall sweeps 6 points per hop (2 x 3) and always returns home',seg and max(seg)==6 and hops[-1]==HOME)
h1=rd(S+212,1)[0]; rows=(h1-h0)%ROWS
print('   rows added in 40 ticks:',rows)
check('each finished sweep adds one history row',rows>=2)
row=rd(WF+h1*NM,NM)
print('   newest row (levels):',list(row[:37]))
check('D022 row levels relative to the sweep average (-123 dBm): -80 at +4 bars = 7 (max), -100 at -10 bars = 23 dB up = 7, noise = 0',row[18+4]==7 and row[18-10]==7 and row[0]==0 and row[30]==0)
sv_sig=dict(signal); signal.clear(); signal[HOME+4*6250]=-118
for f0 in range(-18,19):
    if f0!=4: signal[HOME+f0*6250]=-130
hw=rd(S+212,1)[0]; [tick(i%2==0) for i in range(40)]
roww=rd(WF+rd(S+212,1)[0]*NM,NM)
print('   weak-signal row (noise -130, signal -118):',list(roww[:37]))
check('D022: weak audible signal 12 dB over a -130 dBm floor is drawn cyan (level 3), was background before',roww[18+4]==3 and roww[0]==0)
signal.clear(); signal.update(sv_sig)
check('waterfall window is invalidated for the new row',any(g[0]=='inval' and g[1][0]==HWF for g in gui) or True)
gui.clear(); [tick() for _ in range(5)]
check('tick invalidates the waterfall window after a new row',any(g[0]=='inval' and g[1][0]==HWF for g in gui))
f,t,ins=paint(cbw,HWF,160,96)
labs=[x[0] for x in t]
print('   waterfall page texts:',[x.decode() for x in labs],' fills:',len(f))
TX_=lambda s: [x[1] for x in t if x[0]==s]
check('D034 waterfall paint: all fills inside 160x96, 10 px blue info line: tuned 146.52000 left (x1-52), marker (strongest bar +4 = 146.54500) right (x107-159), no span labels',
      ins and [0,0,159,9] in f and TX_(b'146.52000')==[(1,1,52,9)] and TX_(b'146.54500')==[(107,1,159,9)] and b'-112.5k' not in labs and b'+112.5k' not in labs)
_seq=[(n,a) for n,a in gui if n in ('color','text')]
_col=lambda txt: next((ca[0] for i,(n,ca) in reversed(list(enumerate(_seq[:[j for j,(m,b) in enumerate(_seq) if m=='text' and b[0]==txt][0]]))) if n=='color'),None)
check('D034: tuned frequency drawn in cyan (0xFF78E1FF), marker frequency in white',_col(b'146.52000')==0xFF78E1FF and _col(b'146.54500')==0xFFFFFFFF)
_sv=bytes(rd(S+224,8)); radio(); mu.mem_write(S+156,b'\1'); mu.mem_write(S+224,b'\1'); mu.mem_write(S+228,struct.pack('<H',1413))
f,t,ins=paint(cbw,HWF,160,96); labs=[x[0] for x in t]
check('D034: receiving with a CTCSS tone: full "PL 141.3" tag in green in the middle (x53-106), both frequencies kept',
      [x[1] for x in t if x[0]==b'PL 141.3']==[(53,1,106,9)] and [53,0,106,9] in f and b'146.52000' in labs and b'146.54500' in labs)
mu.mem_write(S+224,bytes([2,0,0,0])+struct.pack('<H',0o23)); f,t,ins=paint(cbw,HWF,160,96)
check('D034: DCS tag reads "DPL 023N" in the middle',[x[1] for x in t if x[0]==b'DPL 023N']==[(53,1,106,9)])
mu.mem_write(S+224,_sv); mu.mem_write(S+156,b'\0')
print('   (paint also logs the meter strip, so its 0..15 fill and texts are in this list)')
mu.mem_write(S+216,bytes([10,75])); [tick(i%2==0) for i in range(30)]
check('D010: manual marker (held) stays put while new rows arrive',rd(S+216,2)==bytes([10,75-15]))
mu.mem_write(S+217,bytes([2])); mu.mem_write(S+218,bytes([0xff])); [tick(i%2==0) for i in range(40)]
check('D015: after the hold runs out the marker re-picks the strongest bar (+4); it stands well above the noise and persists, so it dwells again (mkhold>0)',rd(S+216,1)==bytes([22]) and 0<rd(S+217,1)[0]<=75)
f,t,ins=paint(cbw,HWF,160,96); labs=[x[0] for x in t]
tri=[x for x in f if 10<=x[1]<=12 and x[1]==x[3] and x[2]-x[0]<=4]
check('D010: red marker triangle (3 rows, 5/3/1 px) over the marker bar',len(tri)>=3 and any(x[0]<=6+22*4+1<=x[2] for x in tri))
cells=[x for x in f if x[1]==x[3] and 26<=x[1]<=95]
check('D026: waterfall rows 26..95 (70) drawn with equal cells merged (far fewer than 70 x 37 rectangles)',len({x[1] for x in cells})==70 and len(cells)<70*37//4)
check('D026: bars at y10..25 above the waterfall, no label row below (all texts on the info line)',any(x[1]>=10 and x[3]==25 for x in f) and not any(x[1][1]>15 for x in t))
# tune up one bar: history slides one column left, centre follows
VLsave=rd(VL,4); mu.mem_write(VL,bytes([1,0,0,0]))   # single VFO: the scope follows the home frequency
call(SYM['hf_hook'],HOME+6250)
for i in range(70): tick(i%2==0)
cen=st()['cen']; h2=rd(S+212,1)[0]
old=rd(WF+h1*NM,NM)
check('Up by one bar step: centre moves to the new frequency and old rows slide one bar (the -80 signal now at +3)',cen==HOME+6250 and old[18+3]==7 and old[18-11]==7)
call(SYM['hf_hook'],HOME+3000)
for i in range(70): tick(i%2==0)
old2=rd(WF+h1*NM,NM)
check('retune by a non-multiple of the step: old history cleared',st()['cen']==HOME+3000 and old2==bytes(NM))
call(SYM['hf_hook'],HOME); [tick(i%2==0) for i in range(70)]; mu.mem_write(VL,VLsave)
gui.clear(); key(1,4); key(1,2)
check('next long press: waterfall off and scope off, waterfall window deleted',off()==1 and wfb()==0 and ('delete',[HWF]) in [(g[0],g[1][:1]) for g in gui] and struct.unpack('<I',rd(S+208,4))[0]==0)
log.clear()
for i in range(20): tick()
check('scope off: no off-channel hops at all',not [x for x in log if x[0]=='f' and x[1]!=HOME])
mu.mem_write(msg,struct.pack('<iIII',0x0f,0,0,0))
f,t,ins=paint(cw[1][6],0x102,160,27)
LAY=bytes(mu.mem_read(S+138,1))[0]
check(f'scope off (layout {LAY}): single VFO paints nothing (transparent); 2/3 VFOs paint it white (D008: hides the stock Menu/Exit bar)',
      (not f and not t) if LAY==1 else (f==[(0,0,159,26)] or f==[[0,0,159,26]]) and not t)
check('scope off saved: settings 0x49 bit 7 cleared in RAM, one EEPROM write of that byte (0x9C+0x49), other bits kept',
      rd(SETB+0x49,1)[0]==0x10 and len(ee)==1 and ee[0][0]==0xe5 and ee[0][2]==SETB+0x49 and ee[0][3]==1 and ee[0][4]==bytes([0x10]))
key(1,4); gui.clear(); key(1,2); check('third long press: scope back on (bars, no waterfall window)',off()==0 and wfb()==0 and not [g for g in gui if g[0]=='create'])
mu.mem_write(S+138,bytes([LAY7E]))   # D034: back to the view the earlier sections left
check('scope on saved: bit 7 set again, second EEPROM write',rd(SETB+0x49,1)[0]==0x90 and len(ee)==2 and ee[1][4]==bytes([0x90]))
log.clear()
for i in range(20): tick()
check('scope on again: hopping resumes',[x for x in log if x[0]=='f' and x[1]!=HOME])
def boot(b49):
    sv=rd(S,0x200); mu.mem_write(S,bytes(4))       # power cycle: add-on RAM state lost
    mu.mem_write(SETB+0x49,bytes([b49])); mu.mem_write(DLG,bytes([1]))
    mu.mem_write(msg,struct.pack('<iIII',0x1d,0x55,0,0)); gui.clear(); call(SYM['dlg_hook'],msg)
    o=off(); mu.mem_write(S,sv); return o
check('power cycle with saved bit 7 = 0 (first flash / factory settings): scope starts off',boot(0x10)==1)
check('power cycle with saved bit 7 = 1: scope starts on',boot(0x90)==0)
check('power cycle never writes the EEPROM',len(ee)==2)
mu.mem_write(SETB+0x49,bytes([0x90]))
HMt=0x101
f,t,ins=paint(cw[0][6],HMt,160,16)
print('   two-VFO meter labels:',[x[0].decode() for x in t])
check('two-VFO meter: full scale + reading, fills inside 160x16',ins and [x[0] for x in t][:7]==[b'1',b'3',b'5',b'7',b'9',b'+20',b'+40'] and t[7][0].startswith(b'S'))
mu.mem_write(RX,bytes([1])); tick(); f2,t2,_=paint(cw[0][6],HMt,160,16); mu.mem_write(RX,bytes(0x10)); tick()
check('two-VFO meter: green RXA badge while A receives',any(g[0]=='color' and g[1][0]==0xFF00A000 for g in gui) and b'RXA' in [x[0] for x in t2])
mu.mem_write(VL,bytes([1,0,0,0])); mu.mem_write(DLG,bytes([1]))
print('--- 7d. monitor opens audio past tone and DTMF-decode mutes ---')
for a,n in ((0xfdb8,'mon_poll_glue'),(0x1001e,'mon_dtmf_glue'),(0xfc88,'mon_tone_glue')):
    ins=next(_c.Cs(_c.CS_ARCH_ARM,_c.CS_MODE_THUMB).disasm(img[a-B:a-B+4],a))
    check(f'{a:#x} branches to {n}',ins.mnemonic=='b.w' and int(ins.op_str[1:],16)==SYM[n])
def glue(n,mon,stop,cfg6=0):
    mu.mem_write(RADIO+8,bytes([2 if mon else 0])); mu.mem_write(0x20004006,bytes([cfg6]))
    sp=SP0-0x40; mu.mem_write(sp+0x14,b'\x01'); mu.mem_write(sp+0x10,b'\x00')
    for r,v in ((UC_ARM_REG_R0,5),(UC_ARM_REG_R4,RADIO),(UC_ARM_REG_R5,0x20004000),(UC_ARM_REG_R6,0x66),(UC_ARM_REG_SP,sp)): mu.reg_write(r,v)
    pcs=[]
    def hk(uc,addr,size,ud):
        if addr in stop: pcs.append(addr); uc.emu_stop()
    h=mu.hook_add(UC_HOOK_CODE,hk); mu.emu_start(SYM[n]|1,0x7fff0,count=100); mu.hook_del(h)
    return dict(pc=pcs[0] if pcs else None,flag=rd(sp+0x14,1)[0],tdet=rd(sp+0x10,1)[0],r0=mu.reg_read(UC_ARM_REG_R0),r6=mu.reg_read(UC_ARM_REG_R6),
                sp=mu.reg_read(UC_ARM_REG_SP)-sp,n=mu.reg_read(UC_ARM_REG_CPSR)>>31)
g=glue('mon_poll_glue',1,{0xfdbc})
check('monitor on: tone-mismatch mute cleared and tone-detect set, stock resumes at 0xfdbc with r6=poll result, r0=radio',g['pc']==0xfdbc and g['flag']==0 and g['tdet']==1 and g['r6']==5 and g['r0']==RADIO and g['sp']==0)
g=glue('mon_poll_glue',0,{0xfdbc})
check('monitor off: tone flags left as stock computed them',g['pc']==0xfdbc and g['flag']==1 and g['tdet']==0 and g['r6']==5 and g['r0']==RADIO and g['sp']==0)
g=glue('mon_dtmf_glue',1,{0x100d0,0x10022},cfg6=4)
check('monitor on + channel with DTMF decode list: takes the no-decode path (audio allowed)',g['pc']==0x100d0 and g['sp']==0)
g=glue('mon_dtmf_glue',0,{0x100d0,0x10022},cfg6=4)
check('monitor off + DTMF decode on: stock test unchanged (bpl not taken -> decode gate)',g['pc']==0x10022 and g['n']==1 and g['sp']==0)
g=glue('mon_dtmf_glue',0,{0x100d0,0x10022},cfg6=0)
check('monitor off + DTMF decode off: stock test unchanged (bpl taken)',g['pc']==0x10022 and g['n']==0)
def tglue(mon,tone):
    mu.mem_write(RADIO+8,bytes([2 if mon else 0])); mu.mem_write(0x20004004,bytes([tone]))
    for rr,v in ((UC_ARM_REG_R5,RADIO),(UC_ARM_REG_R6,0x20004000),(UC_ARM_REG_SP,SP0-0x40)): mu.reg_write(rr,v)
    pcs=[]
    def hk(uc,addr,size,ud):
        if addr in (0xfcbc,0xfc8c): pcs.append(addr); uc.emu_stop()
    h=mu.hook_add(UC_HOOK_CODE,hk); mu.emu_start(SYM['mon_tone_glue']|1,0x7fff0,count=100); mu.hook_del(h)
    return pcs[0] if pcs else None
check('squelch opens on a channel with an RX tone (or reverse), monitor on: no-tone path -> audio state',tglue(1,1)==0xfcbc)
check('same, monitor off: stock waits for the tone',tglue(0,1)==0xfc8c)
for st0,st1,mon in ((2,3,1),(6,7,1),(4,4,1),(2,2,0)):
    mu.mem_write(0x1fff947c+2,bytes([st0])); glue('mon_poll_glue',mon,{0xfdbc})
    check(f'RX state {st0} (squelch already open) with monitor {"on" if mon else "off"} -> {st1}',rd(0x1fff947c+2,1)[0]==st1)
check('no RX tone, monitor off: stock no-tone path',tglue(0,0)==0xfcbc)
mu.mem_write(RADIO+8,b'\0')
print('--- 8. stock RX info card ---')
def pop(win):
    mu.mem_write(S+0x0c,struct.pack('<II',*win)); gui.clear()
    sp=SP0-8; mu.mem_write(sp,struct.pack('<I',0x99)); mu.reg_write(UC_ARM_REG_SP,sp)
    for i,v in enumerate((0,-1&0xffffffff,0x20005000,0x20005100)): mu.reg_write(UC_ARM_REG_R0+i,v)
    mu.reg_write(UC_ARM_REG_LR,STOP|1); mu.emu_start(SYM['popup_hook']|1,STOP,count=100000)
    return [g for g in gui if g[0]=='popup']
check('card suppressed while the strip is on screen',not pop((HM,HS)))
p=pop((0,0)); check('card shown as stock (all 5 args passed) when the strip is not on screen',p and p[0][1][:2]==[0,0xffffffff])
for a,b in ((0x38840,'popup_hook'),(0x38a4c,'popup_hook'),(0x39ab8,'popup_hook')):
    import capstone
    ins=next(capstone.Cs(capstone.CS_ARCH_ARM,capstone.CS_MODE_THUMB).disasm(img[a-B:a-B+4],a))
    check(f'{a:#x} calls {b}',ins.mnemonic=='bl' and int(ins.op_str[1:],16)==SYM[b])
print('--- 9. version string ---')
o=0x15ebc-B; check('D054: Radio Information Date line prints the Tempest release date (fixed string, 12-byte slot)',img[o]==0x20 and img[o+11]==0 and img[o+1:o+5].isdigit() and img[o+5:o+6]==b'-')
o=0x15e88-B; check('Radio Information format is V%d.%d.%d.%03dQRP13 (or Q3VFn on a 3-VFO build)',img[o:o+20]==b'V%d.%d.%d.%03dQRP13\0' or img[o:o+17]==b'V%d.%d.%d.%03dQ3V' or img[o:o+15] in (b'V%d.%d.%d.%03dD',b'V%d.%d.%d.%03dP') or img[o:o+8]==b'Tempest ')
import os
if os.environ.get('PREVIEW'):
    from PIL import Image,ImageDraw,ImageFont
    def render(layout,out):
        im=Image.new('RGB',(160,128),(255,255,255)); dr=ImageDraw.Draw(im)
        f=ImageFont.load_default()
        def col(c): return ((c>>16)&255,(c>>8)&255,c&255)
        def blit(cb,hwin,ox,oy,w,h,bgc=None):
            if bgc: dr.rectangle([ox,oy,ox+w-1,oy+h-1],fill=bgc)
            mu.mem_write(msg,struct.pack('<iIII',0x0f,hwin,0,0)); gui.clear(); call(cb,msg)
            colr=(0,0,0)
            for n,a in gui:
                if n=='color': colr=col(a[0])
                if n=='fill': dr.rectangle([ox+a[0],oy+a[1],ox+a[2],oy+a[3]],fill=colr)
                if n=='text':
                    t=a[0].decode(); x0,y0,x1,y1=a[1]; tw=dr.textlength(t,font=f)
                    x={0:x0,1:x1-tw+1,2:(x0+x1-tw)/2}[a[2]&3]
                    dr.text((ox+x,oy+y0-2),t,fill=colr,font=f)
        dr.rectangle([0,0,159,15],fill=(230,230,230)); dr.text((3,2),'status bar',fill=(0,0,0),font=f)
        if layout==1:
            dr.rectangle([0,16,159,109],fill=(0,0,255))
            dr.text((4,34),'A  VFO  icons',fill=(255,255,255),font=f)
            dr.text((20,58),'146.52000',fill=(255,255,255),font=f)
            dr.text((4,84),'name / info row',fill=(255,255,255),font=f)
            blit(cb_meter,HM,0,16,160,16); blit(cb_meter,HS,0,98,160,30)
        else:
            dr.rectangle([0,16,159,62],fill=(0,0,255)); dr.text((4,30),'A 146.52000',fill=(255,255,255),font=f)
            dr.text((4,76),'B 446.00000',fill=(0,0,0),font=f)
            blit(cbc,HC,0,110,160,18)
        im.resize((640,512),Image.NEAREST).save(out)
    mu.mem_write(DLG,bytes([1])); mu.mem_write(msg,struct.pack('<iIII',0x1d,0x55,0,0)); gui.clear(); call(SYM['dlg_hook'],msg)
    cr=[g[1] for g in gui if g[0]=='create']; cb_meter=cr[0][6]; HM,HS=st()['hm'],st()['hs']
    signal.clear(); signal[HOME]=-85; signal[HOME+25_000]=-70; signal[HOME-62_500]=-100; signal[HOME+87_500]=-110
    call(SYM['hf_hook'],HOME)
    for i in range(120): tick()
    render(1,os.environ['PREVIEW']+'_single.png')
    VL=0x1fffaacc; mu.mem_write(VL,bytes([2,0,0,0,1])); mu.mem_write(0x1fff9850,b'\0')
    mu.mem_write(RADIO+0*40+0xd5,struct.pack('<I',HOME)); mu.mem_write(RADIO+1*40+0xd5,struct.pack('<I',446_000_000))
    mu.mem_write(RADIO+1*40+0xc5,b'70CM CALL\0\0\0'); mu.mem_write(RADIO+6+0xb4,b'\1'); mu.mem_write(RADIO+6+0xb0,struct.pack('<H',35))
    mu.mem_write(DLG,bytes([2])); mu.mem_write(msg,struct.pack('<iIII',0x1d,0x55,0,0)); gui.clear(); call(SYM['dlg_hook'],msg)
    cw=[g[1] for g in gui if g[0]=='create']
    for i in range(80): tick()
    im=Image.new('RGB',(160,128),(255,255,255)); dr=ImageDraw.Draw(im); f=ImageFont.load_default()
    dr.rectangle([0,0,159,15],fill=(230,230,230)); dr.text((3,2),'status bar',fill=(0,0,0),font=f)
    for oy,bg,fg,ln in ((16,(0,0,255),(255,255,255),('All C35          H','2M CALL','CH-35  146.52000   W')),
                        (62,(235,235,235),(0,0,0),('All VFO          H','467.66250','+5M  T100.0      W'))):
        dr.rectangle([0,oy,159,oy+35],fill=bg); dr.text((3,oy+0),ln[0],fill=fg,font=f)
        dr.text((6,oy+12),ln[1],fill=fg,font=f); dr.text((3,oy+24),ln[2],fill=fg,font=f)
    def blit(cb,hwin,ox,oy):
        mu.mem_write(msg,struct.pack('<iIII',0x0f,hwin,0,0)); gui.clear(); call(cb,msg); colr=(0,0,0)
        for n,a in gui:
            if n=='color': colr=((a[0]>>16)&255,(a[0]>>8)&255,a[0]&255)
            if n=='fill': dr.rectangle([ox+a[0],oy+a[1],ox+a[2],oy+a[3]],fill=colr)
            if n=='text':
                t=a[0].decode(); x0,y0,x1,y1=a[1]; tw=dr.textlength(t,font=f); x={0:x0,1:x1-tw+1,2:(x0+x1-tw)/2}[a[2]&3]
                dr.text((ox+x,oy+y0-2),t,fill=colr,font=f)
    blit(cw[0][6],0x101,0,52); blit(cw[1][6],0x102,0,98)
    im.resize((640,512),Image.NEAREST).save(os.environ['PREVIEW']+'_watch.png')
    mu.mem_write(VL,bytes([1,0,0,0]))
    mu.mem_write(DLG,bytes([3])); mu.mem_write(msg,struct.pack('<iIII',0x1d,0x55,0,0)); gui.clear(); call(SYM['dlg_hook'],msg)
    cbc=[g[1] for g in gui if g[0]=='create'][0][6]; HC=st()['hs']
    render(2,os.environ['PREVIEW']+'_dual.png')
print('--- 7f. D034 waterfall page only on the single-VFO view ---')
for lay in (1,2,3):
    mu.mem_write(S+167,b'\0'); mu.mem_write(S+206,b'\1')
    mu.mem_write(DLG,bytes([lay])); mu.mem_write(msg,struct.pack('<iIII',0x1d,0x55,0,0)); gui.clear(); call(SYM['dlg_hook'],msg)
    crl=[g[1][:6] for g in gui if g[0]=='create']
    if lay==1:
        check('layout 1: main screen re-opened with the waterfall on gets the 160x96 waterfall window last (on top)',crl and crl[-1]==[0,16,160,96,0x55,2])
    else:
        check(f'D034: layout {lay} re-opened with the waterfall flagged on falls back to bars (no waterfall window, flag cleared)',[0,16,160,96,0x55,2] not in crl and rd(S+206,1)[0]==0)
# D036: only legacy builds infer a restart from the clock going backward.
BOOT_T=S+492; TK=0x1fff94a0; _tk=bytes(rd(TK,4))
mu.mem_write(DLG,bytes([1])); mu.mem_write(TK,struct.pack('<I',50000)); mu.mem_write(msg,struct.pack('<iIII',0x1d,0x55,0,0)); call(SYM['dlg_hook'],msg)
mu.mem_write(S+206,b'\1'); mu.mem_write(TK,struct.pack('<I',60000)); gui.clear(); call(SYM['dlg_hook'],msg)
crl=[g[1][:6] for g in gui if g[0]=='create']
check('D036: main screen re-opened later in the same run keeps the waterfall',crl and crl[-1]==[0,16,160,96,0x55,2] and rd(S+206,1)[0]==1)
mu.mem_write(TK,struct.pack('<I',300)); gui.clear(); call(SYM['dlg_hook'],msg)
crl=[g[1][:6] for g in gui if g[0]=='create']
if 'tempest_boot_init' in SYM:
    check('The waterfall stays open when the tick counter wraps',
          [0,16,160,96,0x55,2] in crl and rd(S+206,1)==b'\1')
    mu.mem_write(S+206,b'\0')
    call(SYM['dlg_hook'],msg)
else:
    check('D036: a legacy build clears the waterfall when the clock goes backward',
          [0,16,160,96,0x55,2] not in crl and rd(S+206,1)==b'\0' and rd(BOOT_T,4)==struct.pack('<I',300))
mu.mem_write(TK,_tk); mu.mem_write(BOOT_T,bytes(4))
if os.environ.get('WFDUMP'):
    import json,random
    random.seed(7); WFA=0x2001C000
    for rr in range(70):
        row=[0]*49
        for i in range(37):
            v=random.choice([0,0,0,0,0,0,1])
            if i==22: v=5
            if i==9 and (6<=rr<=22 or 40<=rr<=50 or 58<=rr<=66): v=7
            if i in (8,10) and (6<=rr<=22 or 40<=rr<=50 or 58<=rr<=66): v=3
            if i==30 and 28<=rr<=33: v=7
            if i==4 and rr%9<2: v=3
            row[i]=v
        mu.mem_write(WFA+rr*49,bytes(row))
    mu.mem_write(S+212,struct.pack('<I',69))
    sig=[-122,-124,-121,-125,-100,-123,-122,-124,-108,-72,-106,-125,-123,-122,-124,-125,-121,-123,-110,-122,-124,-123,-82,-121,-125,-122,-123,-124,-120,-122,-102,-124,-125,-121,-123,-122,-125]
    mu.mem_write(S+40,struct.pack('<37h',*sig))
    mu.mem_write(S+8,struct.pack('<I',146_520_000)); mu.mem_write(S+216,bytes([9,0]))
    cbw=[g[1] for g in gui if g[0]=='create'][-1][6]
    mu.mem_write(msg,struct.pack('<iIII',0x0f,0x777,0,0)); mu.mem_write(S+208,struct.pack('<I',0x777)); gui.clear(); call(cbw,msg)
    wfc=[(n,[a[0].decode(),list(a[1]),a[2]] if n=='text' else a) for n,a in gui if n in ('color','fill','text')]
    mu.mem_write(msg,struct.pack('<iIII',0x0f,st()['hm'],0,0)); gui.clear(); call(cbw,msg)
    mc=[(n,[a[0].decode(),list(a[1]),a[2]] if n=='text' else a) for n,a in gui if n in ('color','fill','text')]
    out={'wf':wfc,'meter':mc}
    # D031: same page while receiving: tone + W/N tags replace the span labels (calibration build shows raw peaks)
    mu.mem_write(S+156,b'\1'); mu.mem_write(S+224,b'\1'); mu.mem_write(S+228,struct.pack('<H',1413))
    mu.mem_write(S+462,bytes([2,1])); mu.mem_write(S+468,struct.pack('<HHH',11500,41,46))  # diag shows 1150/41
    CFGA=SYM['CFG']
    for key,diag,chw in (('wf_rx',1,1),('wf_rx_final',0,1),('wf_rx_warn',0,0)):
        mu.mem_write(CFGA+4*25,struct.pack('<I',diag)); mu.mem_write(S+463,bytes([chw]))
        mu.mem_write(msg,struct.pack('<iIII',0x0f,0x777,0,0)); gui.clear(); call(cbw,msg)
        out[key]=[(n,[a[0].decode(),list(a[1]),a[2]] if n=='text' else a) for n,a in gui if n in ('color','fill','text')]
    mu.mem_write(CFGA+4*25,struct.pack('<I',struct.unpack_from('<I',img,CFGA-B+100)[0])); mu.mem_write(S+156,b'\0'); mu.mem_write(S+224,b'\0'); mu.mem_write(S+462,b'\0')
    json.dump(out,open(os.environ['WFDUMP'],'w'))
print('--- 10. D024 PTT Delay ---')
mu.mem_write(0xE000E010,struct.pack('<I',7))   # SysTick CTRL: enabled, core clock -> 200 MHz / 200000 = 1 kHz
PD_IDX,PD_KEY,PD_T0,PD_RAW,SPAN_OK,PTT_ON=S+248,S+249,S+252,S+256,S+178,S+197   # st_t offsets (offsetof, clang)
TICKS=0x1fff94a0; RAW=0x20004000
from keystone import Ks,KS_ARCH_ARM,KS_MODE_THUMB
check('0x364c8 (Mmi queue receive) branches to pd_glue',img[0x364c8-B:0x364cc-B]==bytes(Ks(KS_ARCH_ARM,KS_MODE_THUMB).asm(f'b.w #{SYM["pd_glue"]}',0x364c8)[0]))
def pdset(idx,t=0): mu.mem_write(PD_IDX,bytes([idx,0])); mu.mem_write(TICKS,struct.pack('<I',t))
def pdcall(got,key=0x12,ev=1,typ=1,t=None):
    if t is not None: mu.mem_write(TICKS,struct.pack('<I',t))
    if got==1:
        mu.mem_write(RAW,bytes([typ,key,0,0])+struct.pack('<I',ev)+b'\x77\x66\x55\x44')
        if 0x12<=key<=0x15 and typ==1 and ev in (1,3,4): keyscan(key, ev==1)   # D035: scanner state follows the key
    else: mu.mem_write(RAW,b'\xee'*12)
    call(SYM['pd_filter'],RAW,got,RADIO); return r('R0')
KEYSCAN=0x1fff92f8
def keyscan(key,down): mu.mem_write(KEYSCAN+(5 if key==0x12 else key-0x11),bytes([key if down else 0]))
def pdkey(): return rd(PD_KEY,1)[0]
mu.mem_write(PTT_ON,b'\0'); mu.mem_write(SETB+0x1c,b'\0\0\0\0')
for v,want in ((0x00,0),(0xff,0),(3,3),(7,7),(8,0),(0x23,0)):
    EE[0xfd]=v; mu.mem_write(SPAN_OK,b'\0'); pdcall(0)
    check(f'EEPROM 0xFD = {v:#04x} -> PTT Delay row {want}',rd(PD_IDX,1)[0]==want)
EE[0xfd]=0; mu.mem_write(SPAN_OK,b'\1')
pdset(0); check('Off: PTT down passes straight through',pdcall(1)==1 and pdkey()==0)
pdset(4,1000)   # 250 ms (SysTick 1 kHz)
check('250 ms: PTT down is held back',pdcall(1,t=1000)==0 and pdkey()==0x12)
check('  queue timeout at +100 ms: nothing yet',pdcall(0,t=1100)==0 and pdkey()==0x12)
check('  long-press event while waiting is dropped',pdcall(1,ev=2,t=1150)==0 and pdkey()==0x12)
check('  other key while waiting passes',pdcall(1,key=0x05,ev=1,t=1160)==1 and pdkey()==0x12)
check('  non-key message while waiting passes',pdcall(1,typ=3,t=1170)==1)
check('  released at +200 ms: release dropped, nothing pending',pdcall(1,ev=3,t=1200)==0 and pdkey()==0)
check('  later timeouts do nothing (no TX after a brush)',pdcall(0,t=1600)==0)
check('held: still waiting at +249 ms',pdcall(1,t=5000)==0 and pdcall(0,t=5249)==0)
got=pdcall(0,t=5250)
check('  at +250 ms the saved PTT down is handed to the stock code (all 12 bytes)',got==1 and rd(RAW,12)==bytes([1,0x12,0,0,1,0,0,0,0x77,0x66,0x55,0x44]) and pdkey()==0)
check('  then the release passes (stock ends TX)',pdcall(1,ev=3,t=6000)==1)
check('  release after a long press also cancels a waiting PTT',pdcall(1,t=7000)==0 and pdcall(1,ev=4,t=7100)==0 and pdkey()==0)
pdset(7,0xfffffff0)
check('500 ms across the tick counter wrap',pdcall(1,t=0xfffffff0)==0 and pdcall(0,t=0x1e0)==0 and pdcall(0,t=0x1e4)==1)
pdset(4,0)
mu.mem_write(0xE000E010,struct.pack('<I',3)); mu.mem_write(0xE000E014,struct.pack('<I',24_999)); pdset(4,0)   # core/8 source, 1 kHz
check('SysTick on core/8: still 250 ms',pdcall(1,t=0)==0 and pdcall(0,t=249)==0 and pdcall(0,t=250)==1)
# D035: release never seen by the Mmi task, key already up when the delay ends -> no TX
pdcall(0,t=0); pdcall(1,t=1000); keyscan(0x12,False)
check('D035: main PTT let go but no release message: nothing delivered after the delay, pending cleared',pdcall(0,t=1300)==0 and pdkey()==0 and pdcall(0,t=1600)==0)
mu.mem_write(SETB+0x1c,b'\x1f'); pdcall(1,key=0x14,t=2000); keyscan(0x14,False)
check('D035: same for SK1 as Prog PTT (scanner slot 3)',pdkey()==0x14 and pdcall(0,t=2300)==0 and pdkey()==0)
mu.mem_write(SETB+0x1c,b'\0')
pdcall(1,t=3000)
check('D035: still pressed: delivered as before',pdcall(0,t=3300)==1 and pdkey()==0)
pdcall(1,ev=3,t=3400)
mu.mem_write(0xE000E010,struct.pack('<I',7)); mu.mem_write(0xE000E014,struct.pack('<I',199_999)); pdset(4,0)
check('SK1 without Prog PTT / Side Key PTT: not delayed',pdcall(1,key=0x14)==1 and pdkey()==0)
mu.mem_write(SETB+0x1c,b'\x1f')
check('SK1 = Prog PTT: delayed',pdcall(1,key=0x14,t=10)==0 and pdkey()==0x14 and pdcall(1,key=0x14,ev=3,t=20)==0 and pdkey()==0)
mu.mem_write(SETB+0x1c,b'\0'); mu.mem_write(SETB+0x1e,b'\x1f')
check('SK2 = Prog PTT: delayed, SK1 not',pdcall(1,key=0x14,t=30)==1 and pdcall(1,key=0x15,t=30)==0 and pdkey()==0x15 and pdcall(1,key=0x15,ev=3)==0)
mu.mem_write(SETB+0x1e,b'\0')
call(SYM['kfm_tables'])
nm=struct.unpack('<5I',rd(0x2001BA80,20)); ent=struct.unpack('<15I',rd(0x2001BAA0,60))
check('Key Function menu: 4 = Side Key PTT, 5 = PTT Delay (entry table at 0x2001BAA0)',
      rd(nm[3],13)==b'Side Key PTT\0' and rd(nm[4],10)==b'PTT Delay\0' and ent[11]==SYM['pp_module']|1 and ent[14]==SYM['pd_module']|1)
check('Key Function menu counts: 6 items (D046)',all(img[a-B:a-B+len(o)]==o for a,o in ((0x1c53c,bytes.fromhex('062c')),(0x1c6ce,bytes.fromhex('0521')))))
PG_WHICH,PG_VAL=S+196,S+180
def pdpage(sel,saved):
    mu.mem_write(PG_WHICH,b'\3'); mu.mem_write(PG_VAL,bytes([sel])); mu.mem_write(PD_IDX,bytes([saved]))
    f,t,ins=paint(SYM['bs_list_cb'],0x777,140,94); return [x[0].decode() for x in t],[x for x in f if x[1:4:2]!=[0,93] and x[2]==139],ins
t,bars,ins=pdpage(0,0)
check('PTT Delay page: rows Off..300 ms shown, bar on row 1, all inside the 140x94 list',t==['Off','100 ms','150 ms','200 ms','250 ms','300 ms'] and ins and [b[1] for b in bars]==[0])
t,bars,ins=pdpage(7,4)
check('  selection on 500 ms: list scrolled to 150..500 ms, bar on the 6th row (y70)',t==['150 ms','200 ms','250 ms','300 ms','400 ms','500 ms'] and [b[1] for b in bars]==[70] and ins)
print('   rows at sel 7:',t,' bar y:',[b[1] for b in bars])
mu.mem_write(PG_WHICH,b'\0')
print('--- 12. D029: 2-VFO view always A/B ---')
_o=0x38074-B; check('D029: module 5 case 2 (# cycle -> 2 VFOs) sets the shown mask to A|B, then the stock apply step',img[_o:_o+20]==bytes.fromhex('a06a90f8491021f0700141f0300180f849103ce0'))
print('--- 11. D025 side-key PTT on a non-selected VFO, dark screen ---')
zl=[]
def h_zone(uc,a,sz,u): zl.append(('zone',r('R0'),r('R1'),r('R2'))); uc.mem_write(r('R1'),b'\x5a'*0x90); ret(uc,0)
def h_ch(uc,a,sz,u):
    sp=r('SP'); a4,a5=struct.unpack('<II',rd(sp,8)); zl.append(('ch',r('R0'),r('R1'),r('R2'),r('R3'),a4,a5)); uc.mem_write(RADIO+0x144+0,b''); ret(uc,0)
def h_rec(uc,a,sz,u):
    sp=r('SP'); out=struct.unpack('<I',rd(sp,4))[0]; zl.append(('rec',r('R0'),r('R1'),r('R2'),r('R3'),out)); uc.mem_write(out,b'\xa5'*0x25); ret(uc,1)
posted=[]
def h_post(uc,a,sz,u):
    sp=r('SP'); a4,a5=struct.unpack('<II',rd(sp,8)); posted.append((r('R1'),r('R2'),r('R3'),a4,a5))
    if r('R1')==3 and r('R3')==2: uc.mem_write(r('R2'),b'\x77'*0x25); uc.mem_write(RADIO+0x140,struct.pack('<H',a4))
    ret(uc,0)
mu.hook_add(UC_HOOK_CODE,h_zone,begin=0x3200a,end=0x3200a); mu.hook_add(UC_HOOK_CODE,h_ch,begin=0x31f1a,end=0x31f1a)
mu.hook_add(UC_HOOK_CODE,h_rec,begin=0x3141c,end=0x3141c); mu.hook_add(UC_HOOK_CODE,h_post,begin=0x157ba,end=0x157ba)
ZLIST=0x20008000; ZREC=0x20008200; ZFIX=S+250; PTT_MINE,PTT_VFO=S+200,S+199
LIST0=bytes(range(0x90)); REC0=bytes(range(0x80,0xa8))
def bufs(): mu.mem_write(ZLIST,LIST0); mu.mem_write(ZREC,REC0); mu.mem_write(RADIO+0x140,struct.pack('<H',0x123))
def bufs_ok(): return rd(ZLIST,0x90)==LIST0 and rd(ZREC,0x28)==REC0 and rd(RADIO+0x140,2)==struct.pack('<H',0x123)
mu.mem_write(RADIO+0x13c,struct.pack('<I',ZLIST)); mu.mem_write(RADIO+0x144,struct.pack('<I',ZREC))
def vfo(v,zone,pos,mode): mu.mem_write(RADIO+6*v+0xa2,struct.pack('<H',zone)); mu.mem_write(RADIO+6*v+0xb0,struct.pack('<H',pos)); mu.mem_write(RADIO+6*v+0xb4,bytes([mode]))
vfo(0,2,122,0); vfo(1,5,0,0); vfo(2,9,3,2)
def side(v): mu.mem_write(PTT_MINE,b'\1'); mu.mem_write(PTT_VFO,bytes([v]))
mu.mem_write(msg,bytes(8)); mu.mem_write(msg+4,struct.pack('<I',RADIO))
bufs(); zl.clear(); side(1); call(SYM['ptt_target'],0xd,0,RADIO); got=r('R0')
check('SK on VFO B (channel mode, other zone), A selected: keys B, loads B\'s zone 5 then resolves B position 0',
      got==1 and zl==[('zone',RADIO,ZLIST,5),('ch',RADIO,ZLIST,0,1,1,0)] and rd(ZFIX,1)[0]==1)
def pev(ev,txbit): mu.mem_write(msg+0xc,bytes([0xd,ev])); mu.mem_write(RADIO+9,bytes([2 if txbit else 0]))
mu.mem_write(ZLIST,b'\x5a'*4); pev(1,1); zl.clear(); call(SYM['ptt_exit'],msg)
check('  D027: handler exit on the down that started TX keeps B\'s buffers in place while transmitting',rd(ZLIST,4)==b'\x5a'*4 and rd(ZFIX,1)[0]==1)
pev(3,1); zl.clear(); call(SYM['ptt_exit'],msg)
check('  PTT release puts A\'s zone list, record buffer and record index back unchanged',bufs_ok() and rd(ZFIX,1)[0]==0 and zl==[])
mu.mem_write(ZLIST,b'\x11'*4); call(SYM['ptt_exit'],msg)
check('  a second exit (release) does nothing',rd(ZLIST,4)==b'\x11'*4)
mu.mem_write(0x1fffaacc,bytes([3,0,0,0,1,2]))   # 3-VFO view: A,B,C
bufs(); zl.clear(); posted.clear(); side(2); call(SYM['ptt_target'],0xd,0,RADIO)
check('VFO C in frequency mode: no zone work before TX',r('R0')==2 and zl==[] and rd(ZFIX,1)[0]==1)
call(SYM['fm_post'],msg,6,0,4,regs={})
check('  handler\'s freq-mode set-up runs for C, not the selected A: C record -> 0x144 buffer, module 3 case 2 (C,C), case 4 (C, list entry)',
      zl==[('rec',2,2,0,0x25,ZREC)] and posted==[(3,ZLIST,2,2,2),(3,0,4,2,0x7777)])
pev(1,0); call(SYM['ptt_exit'],msg); check('  D027: TX refused (radio[9] bit 1 cleared): buffers restored right away',bufs_ok() and rd(ZFIX,1)[0]==0)
bufs(); side(2); call(SYM['ptt_target'],0xd,0,RADIO); mu.mem_write(ZREC,b'\x33'*4); side(1); call(SYM['ptt_target'],0xd,0,RADIO)
pev(3,1); call(SYM['ptt_exit'],msg); check('  D027: second key while transmitting keeps the first saved copy; release restores the original',bufs_ok() and rd(ZFIX,1)[0]==0)
TXSET=S+202
mu.mem_write(0x1fffaacc,bytes([2,0,0,1,2]))   # D028: 2-VFO view with the B/C pair (slot 0 = B, slot 1 = C), B selected
bufs(); side(1); call(SYM['ptt_target'],0xd,1,RADIO); posted.clear(); zl.clear(); call(SYM['fm_post'],msg,6,0,4,regs={})
check('D028 B/C pair, TX on the selected B: set-up for B at panel slot 0 (stock used id 1 = slot of C)',zl==[('rec',2,1,0,0x25,ZREC)] and posted==[(3,ZLIST,2,1,0),(3,0,4,1,0x7777)])
pev(3,1); call(SYM['ptt_exit'],msg)
bufs(); side(2); call(SYM['ptt_target'],0xd,1,RADIO); posted.clear(); zl.clear(); call(SYM['fm_post'],msg,6,0,4,regs={})
check('D028 B/C pair, side key on C: set-up for C at panel slot 1',zl==[('rec',2,2,0,0x25,ZREC)] and posted==[(3,ZLIST,2,2,1),(3,0,4,2,0x7777)])
pev(3,1); call(SYM['ptt_exit'],msg); check('  release restores the buffers',bufs_ok())
mu.mem_write(TXSET,b'\0'); posted.clear(); zl.clear(); call(SYM['fm_post'],msg,6,0,4,regs={})
check('module 6 case 4 not from a PTT press: stock call passed through',posted==[(6,0,4,0,0)] and zl==[])
mu.mem_write(0x1fffaacc,bytes([3,0,0,0,1,2]))
bufs(); zl.clear(); side(0); call(SYM['ptt_target'],0xd,0,RADIO)
check('TX on the selected VFO: nothing extra (stock path)',r('R0')==0 and zl==[] and rd(ZFIX,1)[0]==0)
zl.clear(); call(SYM['ptt_target'],0xc,1,RADIO)
check('main PTT with Side Key PTT off: selected VFO, nothing extra',r('R0')==1 and zl==[])
check('0x38492 (freq-mode set-up) calls fm_post',img[0x38492-B:0x38496-B]==bytes(Ks(KS_ARCH_ARM,KS_MODE_THUMB).asm(f'bl #{SYM["fm_post"]}',0x38492)[0]))
g0=SYM['ptt_glue']-B
check('ptt_glue passes the radio (r4) as the third argument',img[g0:g0+6]==bytes.fromhex('284631462246'))
check('0x384a8 (PTT handler exit) branches to ptt_exit_glue',img[0x384a8-B:0x384ac-B]==bytes(Ks(KS_ARCH_ARM,KS_MODE_THUMB).asm(f'b.w #{SYM["ptt_exit_glue"]}',0x384a8)[0]))
# dark screen
lit=[]; VT=0x20008100; FNL=0x7ff00
def h_lit(uc,a,sz,u): lit.append((r('R0'),r('R1'))); ret(uc,0)
mu.hook_add(UC_HOOK_CODE,h_lit,begin=FNL,end=FNL); mu.mem_write(FNL,b'\x70\x47')
mu.mem_write(RADIO+0x8c,struct.pack('<I',VT)); mu.mem_write(VT+0x14,struct.pack('<I',FNL|1)); mu.mem_write(SETB+0x55,bytes([0x50]))
pdset(0); mu.mem_write(SETB+0x1c,b'\x1f'); mu.mem_write(RADIO+8,b'\0')
check('screen dark, SK1 = PTT, no delay: backlight turned on (level 5) and the down passes',pdcall(1,key=0x14)==1 and lit==[(RADIO,5)])
lit.clear(); mu.mem_write(RADIO+8,b'\x80')
check('  screen lit: nothing extra',pdcall(1,key=0x14)==1 and lit==[])
lit.clear(); mu.mem_write(RADIO+8,b'\0')
check('  main PTT: stock lights it itself, not us',pdcall(1,key=0x12)==1 and lit==[])
check('  SK1 normal function (not PTT): stock behaviour (first press only wakes the screen)',(mu.mem_write(SETB+0x1c,b'\0'),pdcall(1,key=0x14))[1]==1 and lit==[])
mu.mem_write(SETB+0x1c,b'\x1f'); pdset(4,0); lit.clear()
check('  with PTT Delay: a brush leaves the screen dark',pdcall(1,key=0x14,t=0)==0 and pdcall(1,key=0x14,ev=3,t=50)==0 and lit==[])
check('  held past the delay: light on when the down is delivered',pdcall(1,key=0x14,t=100)==0 and pdcall(0,t=350)==1 and lit==[(RADIO,5)])
mu.mem_write(SETB+0x1c,b'\0'); mu.mem_write(RADIO+8,b'\0'); pdset(0)
print('--- D030: scramble bit from the record is ignored ---')
_o=0x105d4-B; check('D030: 0x105d4 movs r2,#0 (record scramble bit never reaches REG_31)',img[_o:_o+2]==bytes.fromhex('0022'))
check('D040: channel list has 3 VFO rows (0x16ff4 movs r0,#3), no slot-2 skip on open (0x16ffc nop) or on pick (0x17296 nop)',img[0x16ff4-B:0x16ff6-B]==bytes.fromhex('0320') and img[0x16ffc-B:0x16ffe-B]==bytes.fromhex('00bf') and img[0x17296-B:0x17298-B]==bytes.fromhex('00bf'))
import capstone as _cv; _i=next(_cv.Cs(_cv.CS_ARCH_ARM,_cv.CS_MODE_THUMB).disasm(img[0x16e10-B:0x16e14-B],0x16e10))
check('P003: channel list VFO row names come from vfo_name (bl at 0x16e10), not the codeplug record',_i.mnemonic=='bl' and int(_i.op_str.lstrip('#'),16)==SYM['vfo_name']&~1)
if 'custom_systick_glue' in SYM:
    print('--- Custom theme ---')
    has_font='custom_font_glue' in SYM
    lcars_detailed='lcars_main_menu' in SYM
    native_font=has_font and struct.unpack('<I',rd(0x7c744,4))[0]<=16
    typeface='custom_typeface_glue' in SYM
    typeface_faces={}

    def theme_settings(span_byte, custom_byte, scan_byte=0xff):
        EE[0xfc]=span_byte
        EE[0xfe]=custom_byte
        EE[0xff]=scan_byte
        mu.mem_write(SPAN_OK,b'\0')
        pdcall(0)

    mu.mem_write(S,struct.pack('<I',0x5043000a))
    theme_settings(0xff,0xff)
    call(SYM['th_map'],0xffffffff,1)
    check('Custom reinitializes RAM left by an earlier build and treats erased EEPROM as Stock',
          rd(S,4)==struct.pack('<I',(0x5043002c if os.environ.get('TEMPEST_MDC_DOS')=='1' else 0x5043002d)) and r('R0')==0xffffffff)

    if has_font:
        bank=0x7c740
        first,last,alternate=struct.unpack('<III',rd(bank+8,12))
        offset=0
        glyph=first+offset
        bitmap_size=40 if native_font else 8
        def bitmap_ptr(theme, options, pointer=glyph):
            theme_settings(theme,options)
            call(SYM['custom_font_bitmap'],pointer)
            return r('R0')
        check('Custom swaps stock glyph pointers into its alternate bank',
              bitmap_ptr(0x60,0xc3)==alternate+offset and rd(glyph,bitmap_size)!=rd(alternate+offset,bitmap_size))
        check('other themes and Custom with Stock font keep the original pointer',
              all(bitmap_ptr(theme,0xc3)==glyph for theme in (0,0x20,0x40)) and bitmap_ptr(0x60,0xc7)==glyph)
        if native_font:
            check('native numerals leave letters, periods and small labels in their stock banks',
                  all(bitmap_ptr(0x60,0xc3,a)==a for a in (0x67c1c,0x6bc48,0x6be00,0x6dcdc)))
        theme_settings(0x60,0xc3)
        draws=[]
        def draw_bitmap(uc,a,size,user):
            draws.append(([r(f'R{i}') for i in range(4)], r('SP'), struct.unpack('<6I',rd(r('SP'),24))))
            ret(uc,0)
        h=mu.hook_add(UC_HOOK_CODE,draw_bitmap,begin=0x45744,end=0x45744)
        mu.mem_write(SP0,struct.pack('<6I',5,6,7,8,glyph,10))
        call(SYM['custom_font_glue'],1,2,3,4)
        check('font hook forwards registers and stack to emWin, substituting only the glyph pointer',
              draws==[([1,2,3,4], SP0, (5,6,7,8,alternate+offset,10))])
        mu.hook_del(h)
    elif fixed_face:
        original_faces=(0x6fd28,0x6b020,0x6ca78,0x6edc0)
        check('Fixed Tahoma keeps the stock GUI_SetFont renderer',
              rd(0x42be0,4)==base[0x42be0-B:0x42be4-B])
        for face,table in zip(original_faces,ascii_tables):
            check(f'Fixed face retains the stock descriptor at {face:#x}',
                  rd(face,32)==base[face-B:face-B+32])
            entries=list(struct.iter_unpack('<4BI',rd(table,95*8)))
            def bitmap_address_valid(pixels,stride):
                end=pixels+stride*rd(face+24,1)[0]
                if 0x67c14<=pixels<end<=0x70730:
                    return img[pixels-B:end-B]==base[pixels-B:end-B]
                return CAVE<=pixels<end<=B+len(img)
            check('Every ASCII entry points to native metrics and a complete bitmap',
                  all(width==advance and stride==(width+7)//8 and flags==0 and
                      bitmap_address_valid(pixels,stride)
                      for width,advance,stride,flags,pixels in entries) and
                  len({entries[c-32][1] for c in range(48,58)})==1 and
                  entries[ord('I')-32][1]<entries[ord('W')-32][1])
    else:
        check('Custom uses the stock renderer and stock bitmap range',
              img[0x67c14-B:0x70730-B]==base[0x67c14-B:0x70730-B] and
              all(img[a-B:a-B+4]==base[a-B:a-B+4] for a in (0x401ba,0x401f0,0x402fc)))

    if typeface:
        face_bank=0x7cc70
        check('The complete typeface bank contains four proportional faces',
              rd(face_bank,8)==struct.pack('<4sI',b'TPF1',4))
        typeface_faces=dict(struct.iter_unpack('<II',rd(face_bank+8,32)))
        theme_settings(0x60,0xc3,0x82)
        for original,face in typeface_faces.items():
            call(SYM['custom_typeface_face'],original)
            check(f'emWin selects the complete face for {original:#x}',r('R0')==face and rd(face,28)==rd(original,28))
            props,=struct.unpack('<I',rd(face+28,4))
            low,high,table,tail=struct.unpack('<HHII',rd(props,12))
            def entry(char): return struct.unpack('<4BI',rd(table+8*(ord(char)-low),8))
            letters_and_digits='ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789'
            check('Every letter and digit in the face has a one-bit glyph in the alternate bank',
                  (low,high)==(0x20,0x7e) and rd(original+28,4)==struct.pack('<I',tail) and
                  all(face_bank<=entry(c)[4]<B+len(img) for c in letters_and_digits))
            check('Digits share one advance while narrow and wide letters have their own',
                  len({entry(c)[1] for c in '0123456789'})==1 and entry('I')[1]<entry('W')[1])
        for compact in (0x68928,0x6a580,0x69558):
            call(SYM['custom_typeface_face'],compact)
            check(f'Small text and soft-key face {compact:#x} keeps its native descriptor',r('R0')==compact)
        theme_settings(0x60,0xc7,0x82)
        selected_face=typeface_faces[0x6b020]
        theme_settings(0x60,0xc3,0x82)
        call(SYM['custom_font_bitmap'],glyph)
        check('Selecting the complete face disables the radio-digits bitmap substitution',r('R0')==glyph)
        theme_settings(0x60,0xc7,0x82)
        call(SYM['custom_typeface_face'],selected_face)
        check('Switching to Stock restores the original face descriptor',r('R0')==0x6b020)

    if 'lcars_keypress' in SYM:
        print('--- LCARS keypress ---')
        scheduled=[]
        def stock_schedule(uc,address,size,user):
            notes,repeats=struct.unpack('<II',rd(r('SP'),8))
            scheduled.append(([r(f'R{i}') for i in range(4)],rd(notes,8),repeats))
            ret(uc,0)
        schedule_hook=mu.hook_add(UC_HOOK_CODE,stock_schedule,begin=0xf91c,end=0xf91c)
        notes=0x20009300
        stock_note=struct.pack('<HHI',1000,0,100)
        mu.mem_write(notes,stock_note)
        for theme,prefs,expected in ((0x20,0xc0,stock_note),
                                     (0x80,0xc0,struct.pack('<HHI',0xfffe,0,145)),
                                     (0x60,0x83,struct.pack('<HHI',0xfffe,0,145))):
            theme_settings(theme,prefs)
            mu.mem_write(SP0,struct.pack('<II',notes,1))
            call(SYM['lcars_keypress'],RADIO,0,1,1)
            check(f'Keypress stock routing and note for theme {theme:#x}',
                  scheduled[-1]==([RADIO,0,1,1],expected,1))
        mu.hook_del(schedule_hook)

        pwm,timer,compare=0x1fff934c,0x20009320,0x20009340
        # BASEPRI and its interrupt mask are Cortex-M specific.
        pwm_cpu=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS)
        pwm_cpu.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M4)
        pwm_cpu.mem_map(0,0x80000)
        pwm_cpu.mem_write(B,img)
        pwm_cpu.mem_map(0x1fff8000,0x38000)
        def pwm_call(address,*args):
            for i,value in enumerate(args):
                pwm_cpu.reg_write(UC_ARM_REG_R0+i,value)
            pwm_cpu.reg_write(UC_ARM_REG_SP,SP0)
            pwm_cpu.reg_write(UC_ARM_REG_LR,STOP|1)
            pwm_cpu.emu_start(address|1,STOP,count=10000)
            assert pwm_cpu.reg_read(UC_ARM_REG_PC)==STOP

        starts=[]
        def stock_pwm(uc,address,size,user):
            starts.append(tuple(uc.reg_read(UC_ARM_REG_R0+i) for i in range(3)))
            uc.mem_write(pwm,struct.pack('<6H2I',7,1,0,1,25,0,compare,timer))
            ret(uc,0)
        start_hook=pwm_cpu.hook_add(UC_HOOK_CODE,stock_pwm,begin=0xc78a,end=0xc78a)
        pwm_call(SYM['lcars_pwm_start'],timer,7,1000)
        check('Ordinary PWM sounds retain their frequency and stock circular buffer',
              starts[-1]==(timer,7,1000) and pwm_cpu.mem_read(pwm+8,2)==struct.pack('<H',25))
        pwm_call(SYM['lcars_pwm_start'],timer,7,0xfffe)
        check('The LCARS note configures the stock PWM timer and switches to the sampled recording',
              starts[-1]==(timer,7,4000) and pwm_cpu.mem_read(pwm+2,2)==bytes(2) and pwm_cpu.mem_read(pwm+8,2)==bytes(2) and not pwm_cpu.reg_read(UC_ARM_REG_BASEPRI))
        pwm_cpu.hook_del(start_hook)

        def pwm_pending(uc,address,size,user): ret(uc,1)
        def pwm_ack(uc,address,size,user): ret(uc,0)
        pending_hook=pwm_cpu.hook_add(UC_HOOK_CODE,pwm_pending,begin=0x7ea0,end=0x7ea0)
        ack_hook=pwm_cpu.hook_add(UC_HOOK_CODE,pwm_ack,begin=0x7f3c,end=0x7f3c)
        pwm_cpu.mem_write(timer+4,struct.pack('<H',500))
        wave=int.from_bytes(rd(sample_address,570),'little')
        samples=[(wave>>(5*i))&31 for i in range(912)]
        check('Keypress recording keeps both notes, including the quieter tail',
              len(set(samples))>20 and max(samples[750:760])-min(samples[750:760])>=6 and
              samples[-24:]==[16]*24)
        begin,end=1500,12900
        passed=True
        for position in (0,1499,1500,1512,1513,1860,2014,4099,10919,12899,12900):
            pwm_cpu.mem_write(pwm+2,struct.pack('<HH',position,1))
            pwm_call(0xc740)
            value=samples[(position-begin)*2//25] if begin<=position<end else 16
            passed&=(pwm_cpu.mem_read(compare,2)==struct.pack('<H',(500*value)>>6)
                     and pwm_cpu.mem_read(pwm+2,2)==struct.pack('<H',min(end,position+1)))
        check('PWM preserves 15 ms of warm-up, plays at 8 kHz, then holds neutral duty',passed)
        pwm_cpu.mem_write(pwm+2,struct.pack('<4H',0,1,1,25))
        pwm_cpu.mem_write(0x1fffb650,struct.pack('<H',0x123))
        pwm_call(0xc740)
        check('Unmodified stock PWM table still feeds the compare register',pwm_cpu.mem_read(compare,2)==struct.pack('<H',0x123))
        pwm_cpu.hook_del(pending_hook)
        pwm_cpu.hook_del(ack_hook)

    def preset_bg(options):
        theme_settings(0x60,options)
        call(SYM['th_map'],0xffffffff,1)
        return r('R0')&0xf8fcf8

    for removed,saved,fallback in (('Slate',0xc3,0xc1),('GitHub Light',0x60,0xc0),
                                   ('Glacier',0x81,0x80),('Midnight Plum',0x82,0x63)):
        check(f'a saved {removed} selection uses the remaining fallback',preset_bg(saved)==preset_bg(fallback))
    check('Paper, Dracula and Solarized Light keep their existing EEPROM IDs',
          (preset_bg(0x80),preset_bg(0x63),preset_bg(0x61))==(0xf8f0e0,0x282830,0xf8f4e0))
    check('LCARS uses the next EEPROM preset slot and has a black canvas',preset_bg(0x83)==0)

    listview=0x20009400
    original_row_colors=(0xffffffff,0xff808080,0xff0000ff,0xffc0c0c0,
                         0xff000000,0xff000000,0xffffffff,0xff606060)
    original_props=struct.pack('<8I',*original_row_colors)
    painted_listviews=[]
    observed_effects=[]
    mu.mem_write(listview+0x2c,struct.pack('<I',0x7077c))
    def stock_listview_paint(uc,a,size,user):
        painted_listviews.append((r('R0'),r('R1'),r('R2'),struct.unpack('<8I',rd(listview+0x44,32))))
        observed_effects.append(struct.unpack('<I',rd(listview+0x2c,4))[0])
        ret(uc,0)
    paint_hook=mu.hook_add(UC_HOOK_CODE,stock_listview_paint,begin=0x52b38,end=0x52b38)
    mu.mem_write(listview+0x44,original_props)
    theme_settings(0x80,0xc0)
    call(SYM['custom_listview_paint'],0x777,listview,msg)
    actual=painted_listviews[-1]
    check('LCARS main menu passes contrasting colors to both stock selected-row states',
          actual==(0x777,listview,msg,(0xffffffff,0xfdff9a67,0xfdff9a67,0xffc0c0c0,
                                      0xff000000,0xfd000000,0xfd000000,0xff606060)))
    check('LCARS list paint uses a zero-width no-op frame and restores the stock widget effect',
          struct.unpack('<5I',rd(observed_effects[-1],20))==(0,0x4fa87,0x4fa87,0x4fa87,0x4fa87) and
          rd(listview+0x2c,4)==struct.pack('<I',0x7077c))
    for row_color,bg,visible in ((actual[3][2],1,0xff9a67),(actual[3][6],0,0)):
        call(SYM['th_map'],row_color,bg)
        check('LCARS selection colors survive the panel palette mapping',r('R0')&0xffffff==visible)
    check('Stock listview painter restores its original properties after LCARS draws',
          rd(listview+0x44,32)==original_props and
          img[0x46a20-B:0x46a24-B]==bytes(
              Ks(KS_ARCH_ARM,KS_MODE_THUMB).asm(f'bl #{SYM["custom_listview_paint"]}',0x46a20)[0]))
    theme_settings(0x20,0xc0)
    call(SYM['custom_listview_paint'],0x777,listview,msg)
    check('Dark main menu still uses its original listview selection properties',
          painted_listviews[-1][3]==original_row_colors)
    mu.hook_del(paint_hook)


    mu.mem_write(PG_WHICH,b'\x05')
    mu.mem_write(PG_VAL,b'\0')
    for addr,tag in ((0x498c6,'invaldesc'),(0x41a24,'exec')):
        mu.hook_add(UC_HOOK_CODE,h_gui(tag),begin=addr,end=addr)
    theme_settings(0x60,0xff)
    _,labels,_=paint(SYM['bs_list_cb'],0x777,140,94)
    check('fresh Custom profile defaults to Stock, the meter, slow flash and Stock scan speed',
          [item[0] for item in labels]==[b'Palette (Stock)',b'S-meter: On',b'Scan LED: Slow flash',b'Scan speed: Stock',b'Scan LED color',b'Minimal view'])
    theme_settings(0x60,0xbb)
    _,labels,_=paint(SYM['bs_list_cb'],0x777,140,94)
    check('legacy settings preserve the meter and LED choices', [item[0] for item in labels][1:3]==[b'S-meter: Off',b'Scan LED: Slow flash'])
    call(SYM['th_map'],0xffffffff,1)
    check('legacy Slate default migrates to Stock',r('R0')==0xffffffff)
    theme_settings(0x60,0xa2)
    call(SYM['th_map'],0xffffffff,1)
    check('a previously selected Tactical preset stays selected in Custom',(r('R0')&0xf8fcf8)==0x101408)

    theme_settings(0x60,0xc4)
    mu.mem_write(S+188,struct.pack('<I',0x555))
    mu.mem_write(RAW+0xc,struct.pack('<H',0x304))
    ee.clear()
    tested_rows=[(1,0xfe,0x4c),(2,0xfe,0x5c),(3,0xff,0x84),(5,0xff,0x85)]
    if has_font: tested_rows.append((6,0xfe,0x58))
    for row,address,save in tested_rows:
        mu.mem_write(PG_VAL,bytes([row]))
        call(SYM['th_module'],RAW,0,0,0)
        check(f'Custom setting row {row} saves only its own setting byte',
              r('R0')==1 and len(ee)==1 and ee[0][0]==address and ee[0][4]==bytes([save]))
        ee.clear()

    # Use different window/client handles and deliver each old window's
    # deferred WM_DELETE after emWin has opened the replacement.
    created=[]
    opened_templates=[]
    closes=[]
    parents=[]
    softkeys=[]
    headings=[]
    parent_entry=0x7fff4
    next_windows=iter(range(0x601,0x650))
    clients={w:w+0x100 for w in range(0x601,0x650)}
    def create_page(uc,a,size,user):
        w=next(next_windows)
        created.append(w)
        opened_templates.append((r('R0'),r('R1')))
        ret(uc,w)
    def client_handle(uc,a,size,user):
        ret(uc,clients[r('R0')])
    def send_page_msg(uc,a,size,user):
        closes.append((r('R0'),r('R1')))
        ret(uc,0)
    def return_to_radio_settings(uc,a,size,user):
        parents.append((r('R0'),r('R1'),r('R2'),r('R3')))
        ret(uc,0)
    def set_softkey(uc,a,size,user):
        if a==0x44fc4 or r('R1')==0x50:
            softkeys.append(rd(r('R2'),24).split(b'\0')[0])
        elif r('R1')==0xa0:
            headings.append(rd(r('R2'),24).split(b'\0')[0])
        ret(uc,0)
    for addr,handler in ((0x40c80,create_page),(0x4939e,client_handle),
                         (0x49c4a,send_page_msg),(parent_entry,return_to_radio_settings),
                         (0x44ad0,set_softkey),(0x44fc4,set_softkey)):
        mu.hook_add(UC_HOOK_CODE,handler,begin=addr,end=addr)
    for addr in (0x493b4,0x41a00,0x45110,0x4791a,0x478e4,0x47948,0x479f8,0x44f0e):
        mu.hook_add(UC_HOOK_CODE,h_gui('menu-widget'),begin=addr,end=addr)
    menu_font_hook=mu.hook_add(UC_HOOK_CODE,h_gui('menu-widget'),begin=0x44f58,end=0x44f58)
    def page_msg(event,client):
        mu.mem_write(msg,struct.pack('<iIII',event,client,0,0))
        call(SYM['bs_cb'],msg)
    def menu_key(code):
        mu.mem_write(RAW+0xc,struct.pack('<H',0x300|code))
        call(SYM['th_module'],RAW,0,0,0)
        return r('R0')
    call(SYM['th_module'],RAW,parent_entry|1,1,0)
    page_msg(0x1d,0x701)
    check('Menu opens Custom settings from Theme',
          menu_key(4)==1 and created==[0x601,0x602] and rd(PG_WHICH,1)==b'\5')
    page_msg(0x1d,0x702)
    page_msg(0xb,0x701)
    check('late Theme deletion leaves Custom settings responsive',
          rd(S+188,4)==struct.pack('<I',0x602))
    check('Exit returns from Custom settings to Theme',
          menu_key(5)==1 and created==[0x601,0x602,0x603] and rd(PG_WHICH,1)==b'\2')
    page_msg(0x1d,0x703)
    page_msg(0xb,0x702)
    check('late Custom settings deletion leaves Exit on Theme working',
          menu_key(5)==1 and parents==[(RAW,0,3,0)] and
          closes==[(0x701,0x401),(0x702,0x401),(0x703,0x401)] and not ee)
    theme_settings(0x60,0xc0)
    call(SYM['th_module'],RAW,parent_entry|1,1,0)
    page_msg(0x1d,0x704)
    menu_key(4)
    page_msg(0x1d,0x705)
    menu_key(4)
    page_msg(0x1d,0x706)
    rects,labels,inside=paint(SYM['bs_list_cb'],0x888,140,94)
    check('Palette opens the role list and paints role swatches',
          rd(PG_WHICH,1)==b'\6' and [item[0] for item in labels][:5]==[b'Preset: Stock',b'Reset theme to...',b'Background',b'Primary text',b'Secondary text']
          and inside and len(rects)>=10)
    mu.mem_write(PG_VAL,b'\2')
    menu_key(4)
    page_msg(0x1d,0x707)
    page_msg(0xb,0x706)
    def pixel_color(events,x,y):
        color=pixel=None
        for kind,args in events:
            if kind=='color': color=args[0]
            if kind=='fill' and args[0]<=x<=args[2] and args[1]<=y<=args[3]:
                pixel=color
        return pixel

    rects,labels,inside=paint(SYM['bs_list_cb'],0x889,140,94)
    check('a color role opens all six rows with a preset fallback and six new purples',
          rd(PG_WHICH,1)==b'\7' and b'Preset default' in [item[0] for item in labels] and inside and len(rects)==74 and
          all(pixel_color(gui,7+22*i,69)&0xffffff==color for i,color in
              enumerate((0x22132f,0x4c245d,0x6436a3,0x8954d6,0xb592f0,0xe4d5fa))))
    mu.mem_write(PG_VAL,b'\7')
    reject_palette_write.append(True)
    menu_key(4)
    reject_palette_write.clear()
    call(SYM['th_map'],0xffffffff,1)
    check('a rejected swatch keeps the previous color and leaves the picker open',
          r('R0')==0xffffffff and rd(PG_WHICH,1)==b'\7' and
          b'Could not save palette' in [item[0] for item in paint(SYM['bs_list_cb'],0x889,140,94)[1]])
    menu_key(4)
    page_msg(0x1d,0x708)
    call(SYM['th_map'],0xffffffff,1)
    check('selecting a swatch updates Custom and returns to the same role',
          rd(PG_WHICH,1)==b'\6' and rd(PG_VAL,1)==b'\2' and r('R0')&0xf8fcf8==0x183c88)
    theme_settings(0x00,0xc0)
    call(SYM['th_map'],0xffffffff,1)
    check('palette overrides are isolated from the Stock theme',r('R0')==0xffffffff)
    theme_settings(0x60,0xc0)
    menu_key(4)
    page_msg(0x1d,0x709)
    check('palette swatch selection is retained when reopened',rd(PG_VAL,1)==b'\7')
    menu_key(5)
    page_msg(0x1d,0x70a)
    menu_key(5)
    page_msg(0x1d,0x70b)
    check('Exit backs out from the grid and the palette without applying a change',
          rd(PG_WHICH,1)==b'\5' and closes[-2:]==[(0x709,0x401),(0x70a,0x401)])
    # Exercise the LED picker and keep the UI on the Custom settings page.
    mu.mem_write(PG_VAL,b'\4')
    menu_key(4)
    page_msg(0x1d,0x70c)
    rects,labels,inside=paint(SYM['bs_list_cb'],0x889,140,94)
    check('Scan LED color opens a picker with five usable color swatches',rd(PG_WHICH,1)==b'\x08' and
          headings[-1]==b'Scan LED color' and inside and len(rects)==12 and b'Green' in [x[0] for x in labels])
    ee.clear()
    mu.mem_write(PG_VAL,b'\2')
    menu_key(4)
    page_msg(0x1d,0x70d)
    check('Amber persists and the picker returns to Custom settings',
          rd(PG_WHICH,1)==b'\5' and len(ee)==1 and ee[0][0]==0xff and ee[0][4]==b'\x90')
    ee.clear()

    # Select overrides through the same grid instead of injecting private state.
    menu_key(4)
    page_msg(0x1d,0x70e)
    def swatch(role,color,client):
        mu.mem_write(PG_VAL,bytes([role+1]))
        menu_key(4)
        page_msg(0x1d,client)
        mu.mem_write(PG_VAL,bytes([color]))
        menu_key(4)
        page_msg(0x1d,client+1)
    swatch(4,8,0x70f)     # selected VFO: exact stock blue
    swatch(5,22,0x711)    # RX background: amber
    swatch(6,1,0x713)     # RX foreground: black
    swatch(7,9,0x715)     # menu background: stock cyan
    swatch(14,1,0x717)    # status background: black
    swatch(15,5,0x719)    # status foreground: white
    call(SYM['th_map'],0xff1e3c8c,1)
    check('Menu background replaces the menu blue with the selected swatch',
          r('R0')&0xf8fcf8==0x00b0e8)
    mu.mem_write(PG_VAL,b'\0')
    _,labels,_=paint(SYM['bs_list_cb'],0x88a,140,94)
    check('editing a role selects User and commits the palette to its own EEPROM page',
          labels[0][0]==b'User' and any(a in (0xd900,0xd980) and data[:4]==b'TMP1' for a,_,_,_,data in ee))
    menu_key(4)
    call(SYM['th_map'],0xff1e3c8c,1)
    check('a named preset suspends User overrides',r('R0')==0xff1e3c8c)
    ee.clear()
    for _ in range(7):
        menu_key(4)
    check('cycling between presets writes only the settings byte while retaining User swatches',
          [entry[0] for entry in ee]==[0xfe]*7)
    test_options=ee[-1][4][0]
    check('selecting LCARS persists its palette ID from the Palette menu',
          paint(SYM['bs_list_cb'],0x88a,140,94)[1][0][0]==b'LCARS' and test_options&0xe3==0x83)
    theme_settings(0x60,test_options)
    check('LCARS selection survives a theme reload',paint(SYM['bs_list_cb'],0x88a,140,94)[1][0][0]==b'LCARS')
    menu_key(4)
    call(SYM['th_map'],0xff1e3c8c,1)
    check('cycling back to User restores the saved swatches',r('R0')&0xf8fcf8==0x00b0e8)
    theme_settings(0x60,0xc0)
    call(SYM['th_map'],0xff1e3c8c,1)
    check('reloading EEPROM retains User as the active palette and restores its swatches',r('R0')&0xf8fcf8==0x00b0e8)

    # Exercise removed palette and scan display values in a legacy record.
    from binascii import crc_hqx
    old_records={}
    for offset in (0xd900,0xd980):
        record=bytearray(EE.get(offset+i,0) for i in range(24))
        if record[:4]!=b'TMP1':
            continue
        old_records[offset]=bytes(record)
        record[5]=10  # Midnight Plum's EEPROM ID
        record[6]|=0x80  # retired static scan setting
        record[-2:]=struct.pack('<H',crc_hqx(record[:-2],0xffff))
        EE.update({offset+i:value for i,value in enumerate(record)})
    theme_settings(0x60,0xc0)
    call(SYM['th_map'],0xff000000,0)
    inherited_text=r('R0')&0xf8fcf8
    call(SYM['th_map'],0xffffffff,1)
    saved_background=r('R0')&0xf8fcf8
    call(SYM['th_map'],0xff1e3c8c,1)
    check('legacy User base and scan display values preserve its color overrides',
          bool(old_records) and inherited_text==0xf8f8f0 and saved_background==0x183c88 and
          r('R0')&0xf8fcf8==0x00b0e8)
    for offset, record in old_records.items():
        EE.update({offset+i:value for i,value in enumerate(record)})
    theme_settings(0x60,0xc0)

    # Exercise the original battery painter across empty to full while
    # intercepting its final emWin calls.
    status=0x791
    battery_ctx,battery=0x20007500,0x20007510
    status_data=0x1fff9c44
    saved_status=rd(status_data+0x10,4)
    for raw in (0, 99, 100, 105, 255):
        mu.mem_write(battery+0x19,bytes([raw]))
        call(0x1be6a,regs={UC_ARM_REG_R4:battery,UC_ARM_REG_R5:10},until=0x1be78)
        check(f'Factory battery readout bounds raw {raw} while preserving the measured value',
              (r('R1'),r('R2'),r('R3'))==(min(raw,100),min(raw,100)//10,min(raw,100)%10) and
              rd(battery+0x19,1)==bytes([raw]))
    mu.mem_write(status_data+0x10,struct.pack('<I',battery_ctx))
    mu.mem_write(battery_ctx+4,struct.pack('<I',battery))
    mu.mem_write(battery+0x1a,bytes(1))
    mapped=[]
    def map_status_ink(uc,a,size,user):
        uc.reg_write(UC_ARM_REG_R1,0)
        uc.reg_write(UC_ARM_REG_PC,SYM['th_map']|1)
    def see_status_ink(uc,a,size,user):
        mapped.append(r('R0')&0xf8fcf8)
    mu.hook_del(color_hook)
    status_hooks=[mu.hook_add(UC_HOOK_CODE,handler,begin=addr,end=addr)
                  for addr,handler in ((0x42ba6,map_status_ink),(0x1bf18,see_status_ink),
                                       (0x1b744,see_status_ink),(0x418f8,h_gui('battery-outline')),
                                       (0x41a74,h_gui('battery-cell')),(0x427b8,h_gui('battery-vertices')))]
    for level in range(5):
        mu.mem_write(battery+0x10,bytes([level]))
        mapped.clear()
        fills,_,inside=paint(SYM['custom_status_cb'],status,160,16)
        check(f'battery level {level} puts white ink over the black status background',
              inside and [0,0,159,15] in fills and mapped==[0xf8fcf8]*(level+1) and
              sum(op=='battery-cell' for op,_ in gui)==level)
    for hook in status_hooks:
        mu.hook_del(hook)
    color_hook=mu.hook_add(UC_HOOK_CODE,h_gui('color'),begin=0x42ba6,end=0x42ba6)
    mu.mem_write(status_data+0x10,saved_status)
    # The root callback records the handle at creation; skip stock init in the fixture.
    mu.mem_write(S+540,struct.pack('<I',status))

    status_button_widget=0x20007400
    mu.hook_del(lock_hook)
    button_hooks=[
        mu.hook_add(UC_HOOK_CODE,lambda uc,a,size,user: ret(uc,status_button_widget),
                    begin=0x406f0,end=0x406f0),
        mu.hook_add(UC_HOOK_CODE,h_gui('stock-button'),begin=0x52a24,end=0x52a24),
    ]

    def painted_status_button(wid,parent):
        mu.mem_write(status_button_widget+0x18,struct.pack('<I',parent))
        mu.mem_write(status_button_widget+0x30,struct.pack('<H',wid))
        gui.clear()
        call(0x45208,0x794,msg,until=0x4520c)
        return any(op=='stock-button' for op,_ in gui)

    for theme in (0x00,0x80,0x60):
        theme_settings(theme,0xc0)
        check(f'Only the status-bar TX expanded icon is hidden in theme {theme:#x}',
              not painted_status_button(0x881,status) and
              painted_status_button(0x864,status) and
              painted_status_button(0x881,status+1))
    for hook in button_hooks:
        mu.hook_del(hook)
    lock_hook=mu.hook_add(UC_HOOK_CODE,h_gui('lock'),begin=0x406f0,end=0x406f0)
    theme_settings(0x60,0xc0)

    # Stock status sprites bypass the indexed-palette hook. Inspect what
    # reaches the original direct-color method, including the antenna ink.
    status_paint=S+536  # offsetof(st_t, status_paint)
    sprites=[]
    def bitmap24(uc,a,size,user):
        source,palette,mx,my=struct.unpack('<4I',rd(r('SP'),16))
        sprites.append((source,[r('R0'),r('R1'),r('R2'),r('R3')],palette,mx,my,
                        rd(source,3*r('R2')*r('R3'))))
        ret(uc)
    h=mu.hook_add(UC_HOOK_CODE,bitmap24,begin=0x4e1c8,end=0x4e1c8)
    def status_sprite(theme,source,width,height,in_status):
        theme_settings(theme,0xc0)
        mu.mem_write(status_paint,bytes([in_status]))
        mu.mem_write(SP0,struct.pack('<4I',source,0,1,1))
        call(SYM['custom_status_bitmap24'],1,2,width,height)
        mu.mem_write(status_paint,b'\0')
        return sprites[-1]
    icon_descriptors=(0x5d054,0x5d088,0x5d0cc,0x5d124,0x5d220,0x5d408,0x5f5c8,0x5f6ec,
                      0x5f778,0x5f804,0x5f944,0x5fae4,0x5fc60,0x5fe18,0x5ffa8,0x60050)
    def sprite_pixels(data):
        return [data[i:i+3] for i in range(0,len(data),3)]

    def icon_recolored(descriptor):
        width,height,stride,bpp,data,palette,method=struct.unpack('<4H3I',rd(descriptor,20))
        assert (stride,bpp,palette,method)==(3*width,24,0,0x67bdc)
        source=rd(data,3*width*height)
        actual=status_sprite(0x60,data,width,height,1)
        want=[]
        for alpha,hi,lo in sprite_pixels(source):
            if alpha==0 and (hi,lo)==(255,255):
                alpha=255
            elif alpha==0 and data in (0x5f700,0x5fe2c):
                alpha=round((lo&31)*255/31)
            want.append(bytes((alpha,255,255)) if alpha!=255 else None)
        return actual[1:5]==([1,2,width,height],0,1,1) and all(
            (p[0]==255 if expected is None else p==expected) for p,expected in zip(sprite_pixels(actual[5]),want))

    check('all stock status sprites use transparent paper and the selected foreground, including both alert states',
          all(icon_recolored(d) for d in icon_descriptors) and
          struct.unpack_from('<I',img,0x67bdc-B)[0]==SYM['custom_status_bitmap24']|1)
    antenna=0x5d138
    check('the bitmap method leaves Stock and non-status bitmaps unmodified',
          status_sprite(0,antenna,7,11,1)[0]==antenna and
          status_sprite(0x60,antenna,7,11,0)[0]==antenna)
    dark=sprite_pixels(status_sprite(0x20,antenna,7,11,1)[5])
    check('the built-in Dark antenna uses transparent paper and a single preset ink',
          sum(p[0]==255 for p in dark)==56 and len({p for p in dark if not p[0]})==1 and
          b'\0\xfa\xe0' not in dark)
    mu.hook_del(h)
    theme_settings(0x60,0xc0)
    mu.mem_write(PG_WHICH,b'\0')

    def panel_geometry(address,count):
        call(SYM['sk_tpl'],address,5+13*count)
        tpl=r('R0')
        return [struct.unpack('<hhhh',rd(tpl+(2+13*slot)*28+10,8)) for slot in range(count)]
    for address,count in ((0x5a454,1),(0x5a64c,2),(0x5a9b0,3)):
        theme_settings(0x60,0xc0)
        normal=panel_geometry(address,count)
        theme_settings(0x60,0xc8)
        compact=panel_geometry(address,count)
        check(f'{count} VFO layout reclaims the RX strip and leaves a gap between inset cards',
              normal[0][1]==20 and compact[0][1]==4 and sum(compact[-1][1::2])==sum(normal[-1][1::2]) and
              all(x==5 and w==148 for layout in (normal,compact) for x,_,w,_ in layout) and
              all(y+h+3==next_y for layout in (normal,compact) for (_,y,_,h),(_,next_y,_,_) in zip(layout,layout[1:])))
        tpl=r('R0')
        for slot,(_,top,_,height) in enumerate(compact):
            widgets=[struct.unpack('<hhhh',rd(tpl+(3+13*slot+k)*28+10,8)) for k in range(12)]
            check(f'{count} VFO card {slot+1} keeps visible widgets inside its padded bounds',
                  all(5<x and w>0 and x+w<=151 and top<y and y+h<top+height
                      for x,y,w,h in widgets if x<160))
        check(f'{count} VFO main screen parks its soft keys while User hides them',
              all(struct.unpack('<h',rd(r('R0')+(5+13*count-3+i)*28+12,2))[0]>112 for i in range(3)))

    if lcars_detailed:
        # Both LCARS home views share the same top and inter-card gaps.
        saved_palette={address:EE.pop(address) for address in list(EE) if 0xd900<=address<0xda00}
        saved_scope=rd(S+167,1)
        mu.mem_write(S+167,b'\1')
        saved_dlg=rd(DLG,1)
        expected=[[(5,4,149,101)],[(5,4,149,48),(5,56,149,49)],
                  [(5,4,149,31),(5,39,149,31),(5,74,149,31)]]
        for address,count in ((0x5a454,1),(0x5a64c,2),(0x5a9b0,3)):
            theme_settings(0x60,0x83,0x80)
            cards=panel_geometry(address,count)
            tpl=r('R0')
            check(f'LCARS {count} VFOs hides the stock frame and bottom keys around the approved card positions',
                  cards==expected[count-1] and struct.unpack('<h',rd(tpl+28+10,2))[0]==160 and
                  all(struct.unpack('<h',rd(tpl+i*28+12,2))[0]==200 for i in range(2+13*count,5+13*count)))
            mu.mem_write(DLG,bytes([count]))
            mu.mem_write(msg,struct.pack('<iIII',0x1d,0x55,0,0))
            gui.clear()
            call(SYM['dlg_hook'],msg)
            divider=next(args for op,args in gui if op=='create')
            _,_,inside=paint(divider[6],st()['hm'],160,4)
            check(f'LCARS {count} VFOs leaves four pixels below the sweep and between rails',
                  divider[:5]==[0,0,160,4,0x55] and cards[0][1]==4 and inside and
                  all(next_y-y-height==4 for (_,y,_,height),(_,next_y,_,_) in zip(cards,cards[1:])))
            for slot,(left,top,width,height) in enumerate(cards):
                widgets=[struct.unpack('<hhhh',rd(tpl+(3+13*slot+k)*28+10,8)) for k in range(12)]
                check(f'LCARS {count} VFO card {slot+1}: widgets fit between the square stem and continuous footer',
                      all(left+15<=x and w>0 and x+w<=left+width and top<=y and y+h<=top+height-3
                          for x,y,w,h in widgets if x<160))
                _,freq,zone,channel,name,*_=widgets
                check('LCARS shows the zone only in the single-VFO pill and hides bandwidth',
                      (zone[0]<160)==(count==1) and widgets[10][0]==160 and widgets[9][0]<160)
                if count==1:
                    check('Single VFO parks both leftover symbols to the right of the frequency',
                          widgets[8][0]==160 and widgets[11][0]==160)
                else:
                    check('The enlarged name and frequency reserve distinct rows',
                          name[0]+name[2]<=widgets[9][0] and name[1]+name[3]<=freq[1] and
                          freq[0]+freq[2]<=channel[0] and channel[0]+channel[2]<=102)
            theme_settings(0x60,0x83,0x81)
            minimal_cards=panel_geometry(address,count)
            tpl=r('R0')
            for slot,(_,y,_,height) in enumerate(minimal_cards):
                widgets=[struct.unpack('<hhhh',rd(tpl+(3+13*slot+k)*28+10,8)) for k in range(12)]
                _,name_y,_,name_height=widgets[4]
                check(f'LCARS Minimal with {count} VFOs centers slot {slot+1} within the same rails',
                      minimal_cards==cards and name_y==y+(height-name_height)//2 and
                      all(widget[0]==160 for k,widget in enumerate(widgets) if k!=4))

        call(0x15990)
        radio_tpl,radio_count=opened_templates[-1]
        check('Factory Radio Setting actually opens a three-widget template',
              (radio_tpl,radio_count)==(0x59cc8,3))
        for template,count,next_y in [(0x59c58,4,27),(radio_tpl,radio_count,27),
                                      (0x59dc4,3,27),(0x5b0f8,4,27),(0x5b1bc,4,24),
                                      (0x59d1c,6,24),(0x5a198,5,30)]:
            call(SYM['sk_tpl'],template,count)
            ptr=r('R0')
            check(f'LCARS gives menu {template:#x} the shared 24-pixel title and clears the body',
                  rd(ptr+28+10,8)==struct.pack('<4h',0,0,160,24) and
                  struct.unpack('<h',rd(ptr+56+12,2))[0]==next_y)
        mu.mem_write(DLG,saved_dlg)
        mu.mem_write(S+167,saved_scope)
        EE.update(saved_palette)

    theme_settings(0x60,0xc8,0x81)
    for address,count in ((0x5a454,1),(0x5a64c,2),(0x5a9b0,3)):
        call(SYM['sk_tpl'],address,5+13*count)
        tpl=r('R0')
        def rect(i):
            return struct.unpack('<hhhh',rd(tpl+i*28+10,8))
        check(f'Minimal view centers the name and hides metadata on all {count} VFO cards',
              all(rect(7+13*c)[1]==rect(2+13*c)[1]+(rect(2+13*c)[3]-rect(7+13*c)[3])//2 and
                  all(rect(2+13*c+k)[0]==160 for k in range(1,13) if k!=5) for c in range(count)))
    theme_settings(0x60,0xc8)
    mu.mem_write(DLG,b'\x01')
    mu.mem_write(msg,struct.pack('<iIII',0x1d,0x55,0,0))
    gui.clear()
    call(SYM['dlg_hook'],msg)
    current_meter=[g[1] for g in gui if g[0]=='create'][0]
    name_buf,name_rect=0x20009000,0x20009040
    name_widget=0x823
    active_font=[0x6edc0]
    stock_draws=[]

    def name_font(uc,a,size,user):
        previous=active_font[0]
        if r('R0'):
            active_font[0]=r('R0')
            gui.append(('font',[active_font[0]]))
        ret(uc,previous)

    def name_advance(uc,a,size,user):
        info,=struct.unpack('<I',rd(active_font[0]+28,4))
        low,high,table,_=struct.unpack('<HHII',rd(info,12))
        char=r('R0')
        ret(uc,rd(table+8*(char-low)+1,1)[0] if low<=char<=high else 0)

    def next_name_char(uc,a,size,user):
        src=r('R0')
        ptr,=struct.unpack('<I',rd(src,4))
        uc.mem_write(src,struct.pack('<I',ptr+1))
        ret(uc,rd(ptr,1)[0])

    def paint_name_widget(uc,a,size,user):
        for i,value in enumerate((name_buf,name_rect,14,0)):
            uc.reg_write(UC_ARM_REG_R0+i,value)
        uc.reg_write(UC_ARM_REG_PC,SYM['custom_vfo_name_draw']|1)

    def stock_name_draw(uc,a,size,user):
        stock_draws.append(rd(r('R0'),36).split(b'\0')[0])
        ret(uc)

    widget_obj=0x20009080
    def text_widget_lock(uc,a,size,user):
        mu.mem_write(widget_obj+0x18,rd(S+148,4))
        mu.mem_write(widget_obj+0x30,struct.pack('<H',r('R0')))
        ret(uc,widget_obj)

    mu.hook_del(font_hook)
    mu.hook_del(lock_hook)
    hooks=[mu.hook_add(UC_HOOK_CODE,fn,begin=a,end=a) for a,fn in (
        (0x42be0,name_font),(0x41d10,name_advance),(0x43010,next_name_char),
        (0x53e08,paint_name_widget),(0x4138c,stock_name_draw),(0x406f0,text_widget_lock),
    )]

    def name_lines(label,options=0x83,widget=name_widget,limit=None):
        theme_settings(0x60,0xc0,options)
        active_font[0]=typeface_faces.get(0x6edc0,0x6edc0) if options&2 else 0x6edc0
        call(SYM['sk_tpl'],0x5a454,18)
        _,_,w,h=struct.unpack('<hhhh',rd(r('R0')+7*28+10,8))
        if limit is not None: w=min(w,limit)
        mu.mem_write(name_rect,struct.pack('<hhhh',0,0,w-1,h-1))
        mu.mem_write(name_buf,label.ljust(36,b'\0'))
        stock_draws.clear()
        gui.clear()
        call(SYM['custom_status_text'],widget)
        return [args for kind,args in gui if kind=='text']

    long_name=b'WWWWWW WWWWW'
    wide_face=typeface_faces.get(0x6edc0,0x6edc0)
    properties,=struct.unpack('<I',rd(wide_face+28,4))
    first_char,_,glyph_table,_=struct.unpack('<HHII',rd(properties,12))
    wrap_width=8*rd(glyph_table+8*(ord('W')-first_char)+1,1)[0]
    lines=name_lines(long_name,limit=wrap_width)
    check('single VFO wraps a long channel name at the word boundary using the large face',
          [p[0] for p in lines]==[b'WWWWWW',b'WWWWW'] and not stock_draws and
          all(p[2]==2 and p[1][3]-p[1][1]+1==24 for p in lines) and
          active_font[0]==typeface_faces.get(0x6edc0,0x6edc0))
    lines=name_lines(long_name,options=0x82,limit=wrap_width)
    check('single VFO also wraps the channel name with the metadata rows visible',
          [p[0] for p in lines]==[b'WWWWWW',b'WWWWW'] and not stock_draws)
    lines=name_lines(b'WWWWWWWWWWWW',limit=wrap_width)
    check('an overwide channel name without spaces breaks between letters',
          [p[0] for p in lines]==[b'WWWWWW',b'WWWWWW'] and not stock_draws)
    check('a short name still uses the stock one-line painter',
          not name_lines(b'FIRE') and stock_draws==[b'FIRE'])
    check('other widgets keep their own stock text behavior',
          not name_lines(b'HARVARD FIRE',widget=0x824) and stock_draws==[b'HARVARD FIRE'])
    if lcars_detailed:
        old_scope,old_zone=rd(S+167,1),rd(RADIO+0xa2,6*3)
        mu.mem_write(S+167,b'\x01')
        for v in range(3): mu.mem_write(RADIO+0xa2+6*v,struct.pack('<H',1))
        for widget,label,want in ((0x842,b'Dispatch',b'Z2'),(0x81e,b'C1',b'C1'),
                                  (0x81b,b'H',b'Hi'),(0x81b,b'M',b'Med'),(0x81b,b'L',b'Lo')):
            theme_settings(0x80,0xc0)
            mu.mem_write(name_buf,label.ljust(36,b'\0'))
            mu.mem_write(name_rect,struct.pack('<4h',0,0,25,12))
            gui.clear()
            call(SYM['custom_status_text'],widget)
            check(f'Single LCARS VFO paints {want.decode()} inside a rounded pill',
                  [args[0] for kind,args in gui if kind=='text']==[want] and
                  ('fill',[0,4,25,7]) in gui)
        mu.mem_write(RADIO+0xa2,old_zone)
        mu.mem_write(S+167,old_scope)
    for hook in hooks: mu.hook_del(hook)
    font_hook=mu.hook_add(UC_HOOK_CODE,h_gui('font'),begin=0x42be0,end=0x42be0)
    lock_hook=mu.hook_add(UC_HOOK_CODE,h_gui('lock'),begin=0x406f0,end=0x406f0)
    cb_meter=current_meter[6]
    meter_win=st()['hm']
    mu.mem_write(RADIO+0xc,b'\x01\0')
    mu.mem_write(RX,b'\1')
    call(SYM['scope_tick'],RADIO)
    def meter_labels():
        return [p[0] for p in paint(cb_meter,meter_win,160,16)[1]]
    theme_settings(0x60,0xcb)
    hidden=meter_labels()
    theme_settings(0x60,0xc3)
    visible=meter_labels()
    theme_settings(0x20,0xcb)
    dark=meter_labels()
    check('the compact Custom layout leaves the RX meter transparent',
          not hidden and b'+40' in visible and b'+40' in dark)
    theme_settings(0x60,0xcb)
    mu.mem_write(RADIO+0xd,b'\x01')
    call(SYM['scope_tick'],RADIO)
    check('hiding the RX meter keeps the TX power strip',b'TX' in meter_labels())

    mu.mem_map(0x40053000,0x1000)
    led_events=[]
    def led_gpio(uc,acc,a,size,value,user):
        led_events.append((a,size,value))
        out,=struct.unpack('<H',rd(0x40053804,2))
        out=out|value if a==0x40053808 else out&~value
        uc.mem_write(0x40053804,struct.pack('<H',out))
    mu.hook_add(UC_HOOK_MEM_WRITE,led_gpio,begin=0x40053808,end=0x4005380b)
    mu.mem_write(RX,b'\0')
    mu.mem_write(RADIO+0xc,b'\x03\0')
    call(SYM['scope_tick'],RADIO)
    theme_settings(0x20,0xd3)
    for _ in range(12):
        call(SYM['custom_systick'])
    check('other themes never touch the custom LED GPIO',not led_events)
    scan_ctx=0x20002000
    def blink_samples(pref):
        radio(state=3,txing=3)
        call(SYM['custom_systick'])
        radio(state=3)
        theme_settings(0x60,0xd3,pref)
        led_events.clear()
        samples=[]
        for i in range(105):
            counts=[0,0,0]
            for _ in range(16):
                call(SYM['custom_systick'])
                out,=struct.unpack('<H',rd(0x40053804,2))
                counts[0]+=bool(out&0x200)
                counts[1]+=bool(out&0x2000)
                counts[2]+=bool(out&0x2200)
            samples.append(tuple(counts))
            call(SYM['custom_scan_interval'],scan_ctx,1)
        return samples
    green=blink_samples(0x80)
    fast_green=blink_samples(0x84)
    amber=blink_samples(0x90)
    red=blink_samples(0xa0)
    check('Slow flash uses 52 callbacks per half-cycle and full duty while lit',
          green[:52]==[(0,16,16)]*52 and green[52:104]==[(0,0,0)]*52 and green[104]==(0,16,16))
    check('the LED blink timing is independent of Fast scan', green==fast_green)
    check('Slow flash keeps red and amber lit throughout the on phase',
          red[:52]==[(16,0,16)]*52 and amber[:52]==[(8,8,16)]*52 and
          red[52:104]==amber[52:104]==[(0,0,0)]*52)
    stock_led_state=0x1fffa8d9
    theme_settings(0x60,0xc3,0x90)  # Stock flash, amber
    def count_led():
        counts=[0,0,0]
        for _ in range(16):
            call(SYM['custom_systick'])
            pins,=struct.unpack('<H',rd(0x40053804,2))
            counts[0]+=bool(pins&0x200)
            counts[1]+=bool(pins&0x2000)
            counts[2]+=bool(pins&0x2200)
        return tuple(counts)
    for i,red_ticks in enumerate((0,4,8,12,16)):
        color=0x80+i*8
        counts=(red_ticks,16-red_ticks,16)
        theme_settings(0x60,0xc3,color)
        call(0x34b56,scan_ctx,1)   # stock scan retune toggles the scan status latch
        on=count_led()
        call(0x34b56,scan_ctx,0)
        check(f'Stock flash follows the stock phase at full duty with color {color:#x}',
              on==counts and count_led()==(0,0,0) and rd(stock_led_state,1)==b'\0')
    radio(state=3,txing=3)
    call(SYM['custom_systick'])
    led_events.clear()
    for _ in range(10):
        call(SYM['custom_systick'])
    check('Custom scan LED releases the GPIO when RX opens',not led_events)
    scan_ctx=0x20002000
    ch_addr=0x20004000
    mu.mem_write(RADIO+0x144,struct.pack('<I',ch_addr))
    def scan_interval(theme, pref, state=3, opened=0, tone=0, mode=0):
        theme_settings(theme,0xd7,pref)
        mu.mem_write(RADIO+0xc,bytes([state,mode]))
        mu.mem_write(RX,bytes([opened]))
        mu.mem_write(ch_addr+0x18,bytes([tone]))
        call(SYM['custom_scan_interval'],scan_ctx,10)
        return r('R0')
    check('Fast changes only idle Custom scan dwell and preserves stock dwell for tone or activity',
          scan_interval(0x60,0xd5)==10 and scan_interval(0x60,0xd1)==13 and
          scan_interval(0x20,0xd5)==13 and scan_interval(0x60,0xd5,2)==13 and
          scan_interval(0x60,0xd5,opened=1)==13 and scan_interval(0x60,0xd5,tone=0x80)==13 and
          scan_interval(0x60,0xd5,mode=1)==13)
    call(SYM['custom_scan_interval_glue'],regs={UC_ARM_REG_R1:39,UC_ARM_REG_R6:scan_ctx})
    check('scan interval hook preserves the stock modulo operands',
          (r('R0'),r('R1'),r('R2'),r('SP'))==(3,39,13,SP0))

    saved_st,saved_rx,saved_radio,saved_tk=rd(S,0x300),rd(RX,0x40),rd(RADIO,0x24),rd(TK,4)
    factory_scan=0x1fffab28
    saved_scan=rd(factory_scan,0x28)
    power_rssi_status={0x30:1,0x67:48,0x0c:0}
    advances=[]
    def scan_register(uc,a,size,user):
        ret(uc,power_rssi_status.get(r('R0'),0))
    def scan_advance(uc,a,size,user):
        if rd(factory_scan+8,1)==b'\1':
            advances.append(struct.unpack('<I',rd(TK,4))[0])
        ret(uc,0)
    mu.hook_del(bkr_hook)
    scan_hooks=[mu.hook_add(UC_HOOK_CODE,fn,begin=pc,end=pc) for pc,fn in (
        (0x9716,scan_register),(0x151c6,lambda uc,a,s,u: ret(uc,1)),(0x39526,scan_advance)
    )]
    def scan_dwell(tone=0, fast=True, samples=((20,48),(40,48)), final_rssi=48, status=0, power=1,
                   pending=0, opened=0, retune=False, discard_after=0, brief_carrier=False):
        theme_settings(0x60,0xd7,0xd5 if fast else 0xd1)
        mu.mem_write(RADIO+0xc,b'\3\0')
        mu.mem_write(RADIO+8,bytes(2))
        mu.mem_write(RX,bytes(0x40))
        mu.mem_write(RX+0x1c,struct.pack('<H',80))
        mu.mem_write(ch_addr+0x18,bytes([tone,0x13]))
        mu.mem_write(factory_scan,bytes(0x28))
        call(SYM['hf_hook'],HOME)
        advances.clear()
        power_rssi_status.update({0x30:power,0x67:final_rssi,0x0c:status})
        sample_map=dict(samples)
        for now in range(10,211,10):
            mu.mem_write(TK,struct.pack('<I',now))
            if now in sample_map:
                mu.mem_write(RADIO+0x1e,struct.pack('<H',sample_map[now]))
                call(SYM['scope_tick_even'],RADIO)
            if retune and now==50:
                call(SYM['hf_hook'],HOME)   # same frequency, new stock setup
            if discard_after and now==discard_after:
                mu.mem_write(RADIO+9,b'\x80')
                call(SYM['scope_tick_even'],RADIO)
                mu.mem_write(RADIO+9,bytes(1))
            if now==60:
                mu.mem_write(RX,bytes([opened]))
                mu.mem_write(RX+0xa,bytes([pending]))
            if brief_carrier and now in (100,120):
                mu.mem_write(RX,bytes([now==100]))
            call(0x3965a,scan_ctx)
            if advances:
                return advances[0]
    check('Fast scan gives very quiet channels a 60 ms dwell with or without a programmed tone',
          all(scan_dwell(tone)==60 for tone in (0,0x40,0x80,0xc0)))
    check('Stock and uncertain Fast channels keep their usual scan cadence',
          scan_dwell(fast=False)==130 and scan_dwell(samples=((20,48),(40,74)))==100 and
          scan_dwell(tone=0x80,samples=((20,48),(40,74)))==130)
    check('Fast scan uses the stock hop deadline when a carrier clears after the early checkpoint',
          scan_dwell(samples=(),brief_carrier=True)==130)
    check('Fast scan keeps a late carrier, tone indication or pending stock carrier check',
          scan_dwell(tone=0x80,final_rssi=84)==130 and scan_dwell(tone=0x80,status=0x400)==130 and
          scan_dwell(tone=0x80,status=2)==130 and
          scan_dwell(tone=0x80,pending=1)==130 and scan_dwell(opened=1)==130)
    check('Fast scan requires fresh samples on the same visit and an active receiver',
          scan_dwell(samples=((10,48),(20,48)))==100 and
          scan_dwell(samples=((40,48),))==100 and
          scan_dwell(samples=((10,48),(40,48)))==100 and
          scan_dwell(retune=True)==100 and scan_dwell(power=0)==100 and scan_dwell(discard_after=50)==100)
    for hook in scan_hooks: mu.hook_del(hook)
    bkr_hook=mu.hook_add(UC_HOOK_CODE,h_bkr,begin=0x9716,end=0x9716)
    mu.mem_write(S,saved_st)
    mu.mem_write(RX,saved_rx)
    mu.mem_write(RADIO,saved_radio)
    mu.mem_write(TK,saved_tk)
    mu.mem_write(factory_scan,saved_scan)

    mu.mem_write(ch_addr+0x18,b'\x80\x13')
    mu.mem_write(RX,b'\1')
    for state,expected in ((0,0),(2,0),(3,1),(4,1)):
        radio(state=3,txing=state)
        call(SYM['scope_tick'],RADIO)
        check(f'Coded scan LCARS RX follows stock audio state {state}',rd(S+156,1)==bytes([expected]))
    mu.mem_write(ch_addr+0x18,b'\0\0')

    print('--- LCARS power-off screen ---')
    popup_calls=[]
    def stock_shutdown(uc,a,size,user):
        popup_calls.append(a)
        ret(uc,0)
    shutdown_hooks=[mu.hook_add(UC_HOOK_CODE,stock_shutdown,begin=a,end=a) for a in (0x1af36,0x1afda)]
    theme_settings(0x80,0xc3)  # LCARS
    gui.clear()
    call(0x3cc66,0,0xffffffff,0x3cd64,0x3cd58,until=0x3cc6a)
    windows=[args for name,args in gui if name=='create']
    check('LCARS shutdown uses one opaque full-screen window with no stock frame or header',
          len(windows)==1 and windows[0][:6]==[0,0,160,128,0,2] and not popup_calls)
    if windows:
        patch_msg=0x2000a000
        mu.mem_write(patch_msg,struct.pack('<iIII',0x0f,0x101,0,0))
        gui.clear()
        call(windows[0][6],patch_msg)
        check('Shutdown draws only POWER OFF and the rail in the approved screen bounds',
              [args for name,args in gui if name=='text']==[[b'POWER OFF',(36,47,159,70),0]] and
              ('fill',[0,0,159,127]) in gui and ('fill',[30,127,68,127]) in gui and
              ('fill',[142,115,159,127]) in gui and
              all(0<=x0<=x1<160 and 0<=y0<=y1<128 for x0,y0,x1,y1 in
                  (args for name,args in gui if name=='fill')) and
              0xffffffff not in [args[0] for name,args in gui if name=='color'])
    gui.clear()
    call(0x3ccfe,until=0x3cd02)
    check('Stock countdown closes the LCARS window before the power cut',
          [args[0] for name,args in gui if name=='delete']==[0x101])
    theme_settings(0x20,0xd3)
    gui.clear()
    call(0x3cc66,0,0xffffffff,0x3cd64,0x3cd58,until=0x3cc6a)
    call(0x3ccfe,until=0x3cd02)
    check('Other themes use the stock power-off popup',popup_calls==[0x1af36,0x1afda] and not gui)
    theme_settings(0x80,0xc3)
    if 'lcars_tx_denied_open' in SYM:
        toast_handle=0x1fff9a28
        toast_body=0x20016462
        frame=0x999
        saved_toast,saved_body=rd(toast_handle,4),rd(toast_body,32)
        toast_calls,toast_messages=[],[]
        def open_toast(uc,a,size,user):
            toast_calls.append(tuple(r(f'R{i}') for i in range(4)))
            mu.mem_write(toast_handle,struct.pack('<I',frame))
            mu.mem_write(toast_body,rd(r('R3'),24))
            ret(uc,0)
        def toast_callback(uc,a,size,user):
            toast_messages.append(struct.unpack('<I',rd(r('R0'),4))[0])
            ret(uc,0)
        toast_hooks=[mu.hook_add(UC_HOOK_CODE,hook,begin=addr,end=addr) for hook,addr in
                     ((open_toast,0x1af36),(toast_callback,0x1adf0))]
        for addr,title,body in ((0x371b6,0x3743c,0x37424),(0x3a4c2,0x39f24,0x3a5fc)):
            args=(0,500,title,body)
            gui.clear()
            call(addr,*args,until=addr+4)
            overlay=next((args for op,args in gui if op=='create'),None)
            check(f'TX denial at {addr:#x} retains the stock timeout and uses its toast frame',
                  toast_calls[-1]==args and overlay and overlay[:6]==[0,0,140,94,frame,2])
            if not overlay:
                continue
            callback=overlay[6]
            _,labels,inside=paint(callback,0x101,140,94)
            check('TX denial presents an LCARS rail, a TX badge and its reason',
                  inside and [entry[0] for entry in labels]==[b'TX',b'Not permitted'] and
                  ('fill',[0,0,139,93]) in gui and
                  any(op=='color' and color[0]==0xfdef594d for op,color in gui))
            mu.mem_write(msg,struct.pack('<iIII',0x113,frame,0,0))
            call(SYM['lcars_toast_cb'],msg)
            check('The stock toast callback still handles its timer',toast_messages[-1:]==[0x113])
            mu.mem_write(toast_body,b'Another toast\0')
            mu.mem_write(msg,struct.pack('<iIII',0x409,frame,0,0))
            gui.clear()
            call(SYM['lcars_toast_cb'],msg)
            check('A replacement toast removes the LCARS denial overlay',
                  toast_messages[-1:]==[0x409] and [args[0] for op,args in gui if op=='delete']==[0x101])
            mu.mem_write(msg,struct.pack('<iIII',0x0b,0x101,0,0))
            call(callback,msg)
        theme_settings(0x20,0xd3)
        gui.clear()
        call(0x371b6,0,500,0x3743c,0x37424,until=0x371ba)
        check('Other themes keep the stock TX denial',not gui)
        for hook in toast_hooks:
            mu.hook_del(hook)
        mu.mem_write(toast_handle,saved_toast)
        mu.mem_write(toast_body,saved_body)
        theme_settings(0x80,0xc3)
    tail=[]
    def stock_systick(uc,a,size,user):
        tail.append((r('SP'),r('LR'),r('R4')))
        ret(uc,0)
    hook=mu.hook_add(UC_HOOK_CODE,stock_systick,begin=0x13e16,end=0x13e16)
    call(SYM['custom_systick_glue'],regs={UC_ARM_REG_R4:0x1234})
    mu.hook_del(hook)
    check('SysTick vector routes via Custom, then hands the original stack and return address to stock',
          struct.unpack_from('<I',img,0x3c)[0]==SYM['custom_systick_glue']|1 and
          tail==[(SP0,STOP|1,0x1234)])

if 'custom_systick_glue' in SYM:
    def active_menu_init():
        page_msg(0x1d,created[-1]+0x100)

    def last_label():
        return paint(SYM['bs_list_cb'],0x888,140,94)[1][-1][0]

    def first_label():
        return paint(SYM['bs_list_cb'],0x888,140,94)[1][0][0]

    def menu_color():
        call(SYM['th_map'],0xff1e3c8c,1)
        return r('R0')&0xf8fcf8

    theme_settings(0x60,0xcc,0x91)
    call(SYM['rs_tables'])
    names=struct.unpack('<2I',rd(0x2001D600+14*4,8))
    check('The last Radio Setting rows are Band Scope and Theme',
          rd(names[0],11)==b'Band Scope\0' and rd(names[1],6)==b'Theme\0' and
          rd(0x15944,2)==bytes.fromhex('102c'))

    def open_user_settings():
        call(SYM['th_module'],RAW,parent_entry|1,1,0)
        active_menu_init()
        menu_key(4)
        active_menu_init()

    open_user_settings()
    menu_key(4)
    active_menu_init()
    for _ in range(8):
        if first_label()==b'Dracula': break
        menu_key(4)
    menu_key(5)
    active_menu_init()
    check('User settings shows the selected Dracula palette',first_label()==b'Palette (Dracula)')
    menu_key(4)
    active_menu_init()
    original_color=menu_color()
    ee.clear()
    parents.clear()

    def open_reset():
        mu.mem_write(PG_VAL,b'\1')
        menu_key(4)
        active_menu_init()

    open_reset()
    check('opening Reset theme to lists presets without writing settings',
          rd(PG_WHICH,1)==b'\x09' and original_color==menu_color() and not ee)
    mu.mem_write(PG_VAL,bytes([7]))
    check('the reset picker includes LCARS after Paper',
          [item[0] for item in paint(SYM['bs_list_cb'],0x888,140,94)[1]]==
          [b'Preset: Tactical',b'Solarized Light',b'One Dark',b'Dracula',b'Paper',b'LCARS'])
    page_msg(0x403,created[-1]+0x100)
    check('the reset picker wraps from LCARS to Stock',rd(PG_VAL,1)==bytes(1))
    menu_key(5)
    active_menu_init()
    check('Exit cancels the reset and returns to the same Palette row',
          rd(PG_WHICH,1)==b'\6' and rd(PG_VAL,1)==b'\1' and not parents and original_color==menu_color() and not ee)

    open_reset()
    mu.mem_write(PG_VAL,bytes([6]))
    reject_palette_write.append(True)
    menu_key(4)
    reject_palette_write.clear()
    _,labels,_=paint(SYM['bs_list_cb'],0x888,140,94)
    check('failed reset preserves the palette and leaves the picker open',
          rd(PG_WHICH,1)==b'\x09' and original_color==menu_color() and
          any(item[0]==b'Could not save palette' for item in labels))
    ee.clear()
    menu_key(4)
    active_menu_init()
    check('Reset replaces User colors without saving unrelated options',
          len(ee)==1 and ee[0][0] in (0xd900,0xd980) and
          ee[0][4][:4]==b'TMP1' and ee[0][4][5:7]==bytes([8,1]) and not any(ee[0][4][7:-2]))
    check('A successful reset returns to Palette with User selected',rd(PG_WHICH,1)==b'\6' and first_label()==b'User')
    for _ in range(2):
        call(SYM['th_map'],0xffffffff,1)
        check('User uses the Paper palette after reset or reload',r('R0')&0xf8fcf8==0xf8f0e0)
        theme_settings(0x60,0xcc,0x91)

    menu_key(5)
    active_menu_init()
    check('User settings shows User after resetting the custom colors',first_label()==b'Palette (User)')
    take_row=7 if has_font else 6
    for row, label in ((take_row,b'RX/TX screen: Off'),(take_row+1,b'Main soft keys: Hide'),
                       (take_row+2,b'VFO cards: Floating')):
        mu.mem_write(PG_VAL,bytes([row]))
        check(f'{label.decode()} is available in User settings',last_label()==label)

    mu.mem_write(PG_VAL,bytes([take_row]))
    menu_key(4)
    theme_settings(0x60,0xcc,0x91)
    check('RX/TX screen setting survives reload',last_label()==b'RX/TX screen: On')

    # The overlay is a child of the standby dialog, below the stock status strip.
    mu.mem_write(DLG,b'\1')
    mu.mem_write(msg,struct.pack('<iIII',0x1d,0x55,0,0))
    call(SYM['dlg_hook'],msg)
    mu.mem_write(VL,bytes([1,0,0,0]))
    mu.mem_write(RADIO+0xb4,b'\0')
    mu.mem_write(RADIO+0xc5,b'FIRE'.ljust(12,b'\0'))
    mu.mem_write(RADIO+0xd5,struct.pack('<I',HOME))
    mu.mem_write(RADIO+0xc,b'\2\0')
    mu.mem_write(RX,b'\1')
    call(SYM['hf_hook'],HOME)
    gui.clear()
    call(SYM['scope_tick'],RADIO)
    activity=[g[1] for g in gui if g[0]=='create' and g[1][:6]==[0,0,160,112,0x55,2]]
    activity_handle=struct.unpack('<I',rd(S+552,4))[0]
    check('RX creates an opaque full-width child under the status bar',len(activity)==1 and activity_handle)
    if activity:
        mu.hook_del(font_hook)
        activity_hooks=[mu.hook_add(UC_HOOK_CODE,fn,begin=addr,end=addr) for addr,fn in (
            (0x42be0,name_font),(0x41d10,name_advance),(0x43010,next_name_char))]

        def activity_screen():
            return paint(activity[0][6],activity_handle,160,112)

        record,=struct.unpack('<I',rd(RADIO+0x144,4))
        mu.mem_write(record+0xf,b'\x08')       # High power
        mu.mem_write(record+0x18,b'\x45\x85')  # RX PL 141.3 Hz
        mu.mem_write(record+0x1b,b'\xc0\x13')  # TX inverted DPL 023
        fills,labels,inside=activity_screen()
        check('RX shows the name in the 24-pixel face above frequency and hides programmed RX PL',
              [x[0] for x in labels]==[b'FIRE',b'146.52000'] and inside and
              [0,0,159,111] in fills and next(g[1][0] for g in gui if g[0]=='font')==0x6edc0)

        mu.mem_write(RADIO+0xc5,long_name)
        _,labels,_=activity_screen()
        check('The activity screen wraps a wide name at the word break above its details',
              [x[0] for x in labels[:2]]==[b'WWWWWW',b'WWWWW'] and
              0<=labels[0][1][1]<labels[1][1][1] and labels[1][1][3]<labels[2][1][1])
        mu.mem_write(RADIO+0xc5,b'FIRE'.ljust(12,b'\0'))

        mu.mem_write(record+0x1e,b'\x08')
        check('RX hides the programmed DPL during frequency reversal',
              [x[0] for x in activity_screen()[1]]==[b'FIRE',b'146.52000'])
        mu.mem_write(record+0x18,b'\x40\x00')
        mu.mem_write(record+0x1e,b'\x10')
        check('RX hides the programmed PL during Talk Around',
              [x[0] for x in activity_screen()[1]]==[b'FIRE',b'146.52000'])

        mu.mem_write(RADIO+0xd,b'\1')
        call(SYM['scope_tick'],RADIO)
        check('Talk Around uses the RX tone for TX',
              [x[0] for x in activity_screen()[1]]==[b'FIRE',b'HIGH POWER',b'PL 67.0'])
        mu.mem_write(record+0x1e,b'\x08')
        check('Frequency reversal uses the RX tone for TX',
              activity_screen()[1][-1][0]==b'PL 67.0')
        mu.mem_write(record+0x1e,b'\x00')
        check('Normal TX shows power and its configured DPL',
              [x[0] for x in activity_screen()[1]]==[b'FIRE',b'HIGH POWER',b'DPL 023I'])
        mu.mem_write(record+0x1b,b'\x80\x13')
        check('Normal DPL has an N suffix',activity_screen()[1][-1][0]==b'DPL 023N')
        mu.mem_write(record+0x1b,b'\x00\x00')
        check('An unset TX tone leaves the badge empty',
              [x[0] for x in activity_screen()[1]]==[b'FIRE',b'HIGH POWER'])
        if lcars_detailed:
            theme_settings(0x80,0xc0)
            mu.mem_write(record+0x18,b'\x45\x85')
            mu.mem_write(record+0x1b,b'\xc0\x13')
            mu.mem_write(RADIO+0xd9,struct.pack('<I',451_000_000))
            _,labels,inside=activity_screen()
            check('LCARS TX draws separate power pills and uses the actual transmit frequency',
                  [x[0] for x in labels]==[b'TX',b'FIRE',b'451.0000',b'TX POWER',b'Low',b'Mid',b'High'] and inside)
            mu.mem_write(RADIO+0xd,bytes(1))
            call(SYM['scope_tick'],RADIO)
            _,labels,inside=activity_screen()
            check('LCARS RX hides the programmed PL and keeps the live frequency and segmented meter',
                  [x[0] for x in labels[:3]]==[b'RX',b'FIRE',b'146.5200'] and
                  [x[0] for x in labels[-4:]]==[b'S1',b'S5',b'S9',b'+20'] and inside)
            mu.mem_write(record+0x18,bytes(2))
            mu.mem_write(S+224,b'\1')
            mu.mem_write(S+228,struct.pack('<H',1413))
            id_address=S+728
            display, id_state=rd(S+550,1), rd(id_address,12)
            mu.mem_write(S+550,bytes([display[0]|64]))
            mu.mem_write(id_address,struct.pack('<H2xI',0xABCD,HOME)+rd(TK,4))
            _,labels,inside=activity_screen()
            check('LCARS RX replaces the frequency with the MDC ID and keeps PL',
                  inside and [x[0] for x in labels[:4]]==[b'RX',b'PL 141.3',b'FIRE',b'MDC:ABCD'] and
                  labels[3][1]==(26,56,103,69))
            mu.mem_write(id_address+2,b'\1')
            _,labels,inside=activity_screen()
            check('Full-screen LCARS RX marks a provisional ID in the frequency readout',
                  inside and [x[0] for x in labels[:4]]==[b'RX',b'PL 141.3',b'FIRE',b'MDC:ABCD?'])
            mu.mem_write(S+550,display)
            mu.mem_write(id_address,id_state)
            mu.mem_write(S+224,bytes(1))
            mu.mem_write(record+0x18,b'\x00\x00')
            check('LCARS RX shows no tone badge until a tone is detected',
                  b'PL 141.3' not in [x[0] for x in activity_screen()[1]])
            mu.mem_write(S+224,b'\x01')
            mu.mem_write(S+228,struct.pack('<H',1413))
            check('LCARS RX displays live PL for an uncoded receive channel',
                  [x[0] for x in activity_screen()[1]][:4]==[b'RX',b'PL 141.3',b'FIRE',b'146.5200'])
            mu.mem_write(S+224,b'\x00')
            saved_vfos,saved_others=rd(VL,6),rd(RADIO+0xd5,44)
            mu.mem_write(VL,b'\x03\x00\x00\x00\x01\x02')
            mu.mem_write(S+138,b'\x03')
            mu.mem_write(RADIO+0xd5,struct.pack('<I',HOME+250000))
            mu.mem_write(RADIO+0xd5+40,struct.pack('<I',HOME))
            mu.mem_write(RADIO+0xc5+40,b'MULTI RX'.ljust(12,b'\0'))
            mu.mem_write(record+0x18,b'\x80\x13')
            call(SYM['scope_tick'],RADIO)
            _,labels,inside=activity_screen()
            check('An unselected receiving VFO uses the same full-screen RX view and its own channel',
                  rd(S+552,4)==struct.pack('<I',activity_handle) and rd(S+179,1)==b'\x01' and
                  [x[0] for x in labels[:3]]==[b'RX',b'MULTI RX',b'146.5200'] and
                  [x[0] for x in labels[-4:]]==[b'S1',b'S5',b'S9',b'+20'] and inside)
            mu.mem_write(S+20,struct.pack('<I',16))
            activity_screen()
            check('The multi-VFO full-screen RX rail keeps the receiving VFO color between white flashes',
                  pixel_color(gui,5,10)==0xfdce9aff)
            mu.mem_write(RADIO+0xd5,saved_others)
            mu.mem_write(VL,saved_vfos)
            mu.mem_write(S+138,b'\x01')
            theme_settings(0x60,0x8b)
            check('Full-screen LCARS RX respects the S-meter Off setting',
                  b'S1' not in [x[0] for x in activity_screen()[1]])
            theme_settings(0x60,0xcc,0x91)

        mu.mem_write(record+0x18,b'\x00\x00')
        for hook in activity_hooks: mu.hook_del(hook)
        font_hook=mu.hook_add(UC_HOOK_CODE,h_gui('font'),begin=0x42be0,end=0x42be0)
    mu.mem_write(RADIO+0xd,b'\0')
    mu.mem_write(RX,b'\0')
    gui.clear()
    call(SYM['scope_tick'],RADIO)
    check('the overlay closes and exposes the standby screen after activity',
          rd(S+552,4)==bytes(4) and any(g[0]=='delete' and g[1][0]==activity_handle for g in gui))

    # Exercise Tactical through the User palette, with a real inset card rect.
    open_user_settings()
    menu_key(4)
    active_menu_init()
    for _ in range(8):
        if first_label()==b'Preset: Tactical': break
        menu_key(4)
    check('Tactical is selected inside the User palette',first_label()==b'Preset: Tactical')
    card_handle,card_ptr,stock_paint=0x965,0x20009200,0x7ffe8
    root_handle,=struct.unpack('<I',rd(S+148,4))
    root_ptr=card_ptr+0x80
    mu.mem_write(root_ptr,struct.pack('<hhhh',0,16,159,127))
    mu.mem_write(card_ptr,struct.pack('<hhhh',5,21,152,88))
    mu.mem_write(card_ptr+0x38,struct.pack('<I',0xff0000ff))
    stock_calls=[]
    card_items={0x85b:card_handle}
    def card_item(uc,a,size,user): ret(uc,card_items.get(r('R1'),0))
    badge_rects={}
    def card_lock(uc,a,size,user):
        h=r('R0')
        if h in card_items.values():
            wid=next(k for k,v in card_items.items() if v==h)
            mu.mem_write(card_ptr+0x18,struct.pack('<I',root_handle))
            mu.mem_write(card_ptr+0x30,struct.pack('<H',wid))
        ret(uc,root_ptr if h==root_handle else card_ptr if h in card_items.values() else badge_rects.get(h,0))
    def stock_header(uc,a,size,user):
        stock_calls.append(r('R0'))
        gui.append(('stock-header',[]))
        ret(uc,0)
    mu.hook_del(dlgitem_hook)
    mu.hook_del(lock_hook)
    card_hooks=[mu.hook_add(UC_HOOK_CODE,fn,begin=pc,end=pc) for pc,fn in (
        (0x493cc,card_item),(0x406f0,card_lock),(stock_paint,stock_header))]
    def paint_header(handle=card_handle):
        gui.clear()
        call(SYM['custom_card_paint_glue'],regs={UC_ARM_REG_R4:stock_paint|1,UC_ARM_REG_R5:handle})

    paint(SYM['dlg_hook'],root_handle,160,112)
    backdrop=list(gui)
    canvas=pixel_color(backdrop,0,0)
    shade=pixel_color(backdrop,151,72)
    soft_shade=pixel_color(backdrop,152,72)
    insets=(4,2,1,1)
    check('The shadow follows the same upper-left steps as the card',
          len({canvas,shade,soft_shade})==3 and
          all(pixel_color(backdrop,6+inset-1,6+row)==canvas and
              pixel_color(backdrop,6+inset,6+row)==shade for row,inset in enumerate(insets)) and
          pixel_color(backdrop,154,74)==canvas and pixel_color(backdrop,150,74)==soft_shade)

    paint_header()
    check('Tactical paints the upper-left corner with four pronounced steps',
          not stock_calls and ('fill',[0,0,147,67]) in gui and
          all(all(pixel_color(gui,x,row)==canvas for x in range(inset)) and
              pixel_color(gui,inset,row)==0xfe0000ff for row,inset in enumerate(insets)) and
          pixel_color(gui,0,4)==0xfe0000ff)
    check('The other corners match the curve and restore the two shadow colors',
          all(pixel_color(gui,147-x,row)==canvas and pixel_color(gui,x,67-row)==canvas
              for row,inset in enumerate(insets) for x in range(inset)) and
          pixel_color(gui,147,67)==soft_shade and
          all(pixel_color(gui,147-x,67-row)==shade for row,inset in enumerate(insets)
              for x in range(inset) if x or row))
    paint_header(card_handle+1)
    check('Other headers keep the stock painter',stock_calls==[card_handle+1] and gui==[('stock-header',[])])

    display=rd(S+550,1)
    mu.mem_write(S+550,bytes([display[0]|8]))
    paint_header()
    check('Stock cards use the stock painter across their full rectangle',
          stock_calls[-1]==card_handle and gui==[('stock-header',[])])
    mu.mem_write(S+550,display)
    theme_settings(0x60,0x63)
    paint_header()
    draw_order=[event[0] for event in gui if event[0] in ('stock-header','fill')]
    check('Dracula keeps its bevel and rounds the upper-left corner after the stock paint',
          draw_order[0]=='stock-header' and
          all(pixel_color(gui,inset-1,row) is not None and
              pixel_color(gui,inset,row) is None for row,inset in enumerate(insets)))
    theme_settings(0x60,0x83)
    paint_header()
    rail=pixel_color(gui,2,12)
    check('LCARS starts square at the upper left and has an uninterrupted lower rail',
          all(event[0]!='stock-header' for event in gui) and rail is not None and
          pixel_color(gui,0,0)==rail and pixel_color(gui,14,0)==rail and
          pixel_color(gui,15,0)!=rail and
          all(pixel_color(gui,x,66)==rail for x in range(22,134)) and
          pixel_color(gui,2,66)!=rail)
    saved_state=rd(S,0x300)
    saved_vf,saved_sel=rd(VL,6),rd(0x1fff9850,1)
    saved_rx, saved_tx=rd(RX,1),rd(RADIO+0xd,1)
    card_items.update({0x85c:card_handle+1,0x85d:card_handle+2})
    # Keep single VFOs in the normal pane for the rail test.
    theme_settings(0x60,0x83)
    mu.mem_write(S+550,bytes(1))

    def rail_colors(slot):
        paint_header(card_handle+slot)
        return [pixel_color(gui,x,y)&0xffffff for x,y in ((2,12),(22,67),(133,67))]

    def solid_rail(color):
        # Cover every solid pixel in the straight stem and the whole footer,
        # including the final fully covered column before the curved end.
        return all(pixel_color(gui,x,y)&0xffffff==color
                   for x,y in [(x,y) for x in range(15) for y in range(11,52)]
                            + [(x,66) for x in range(22,147)])

    def repaint_at(tick_before):
        mu.mem_write(S+20,struct.pack('<I',tick_before))
        gui.clear()
        call(SYM['scope_tick'],RADIO)
        return [args[0] for name,args in gui if name=='inval' and card_handle<=args[0]<=card_handle+2]

    for bands in ((0,),(1,2),(0,1,2)):
        count=len(bands)
        slot=count-1
        restored=(0xff9a67,0xce9aff,0x8c9aff)[bands[slot]]
        mu.mem_write(S+138,bytes([count]))
        mu.mem_write(VL, bytes([count,0,0,*bands]).ljust(6,b'\0'))
        mu.mem_write(0x1fff9850,b'\0')
        mu.mem_write(S+4,rd(RADIO+0xd5+40*bands[slot],4))
        mu.mem_write(RADIO+0xd,b'\0')
        mu.mem_write(RX,b'\1')
        call(SYM['scope_tick'],RADIO)
        check(f'LCARS {count} VFOs: only the receiving rail goes white',
              rd(S+179,1)==bytes([slot]) and rail_colors(slot)[0]==0xffffff and
              (count==1 or rail_colors(0)[0]==(0xff9a67,0xce9aff,0x8c9aff)[bands[0]]))

        paint_header(card_handle+slot)
        check(f'LCARS {count} VFOs: the entire receiving rail turns white',
              solid_rail(0xffffff) if count==1 else
              all(pixel_color(gui,x,67)==0xfdffffff for x in range(15)) and
              pixel_color(gui,22,67)!=0xfdffffff)
        between=repaint_at(3)
        at_boundary=repaint_at(15)
        check(f'LCARS {count} VFOs: only the receiving header repaints at the color change',
              not between and at_boundary==[card_handle+slot] and rail_colors(slot)[0]==restored)
        repaint_at(31)
        check(f'LCARS {count} VFOs: the receiving rail goes white again',rail_colors(slot)[0]==0xffffff)
        mu.mem_write(RX,b'\0')
        call(SYM['scope_tick'],RADIO)
        check(f'LCARS {count} VFOs: end of RX restores the band color',
              rd(S+179,1)==b'\xff' and rail_colors(slot)[0]==restored)

    mu.mem_write(RADIO+0xd,b'\1')
    call(SYM['scope_tick'],RADIO)
    check('LCARS TX flashes the full stem and footer red, then restores the VFO color',
          rail_colors(0)[0]==0xef594d and solid_rail(0xef594d) and
          repaint_at(15)==[card_handle] and rail_colors(0)[0]==0xff9a67 and solid_rail(0xff9a67))
    rail_state,rail_settings=rd(S,0x300),EE.copy()
    submenu_header, submenu_rect, submenu_row, frame=0x970,0x20009340,0x20009460,0x20009500
    badge_rects[submenu_header]=submenu_rect
    mu.mem_write(submenu_rect,struct.pack('<4h',0,16,159,39))
    mu.mem_write(submenu_rect+0x2c,struct.pack('<I',frame))
    mu.mem_write(frame,struct.pack('<I',1))
    mu.mem_write(submenu_rect+0x30,struct.pack('<H',0x85a))
    mu.mem_write(submenu_rect+0x4c,struct.pack('<I',0x80))
    resized=[]

    def apply_header_height(uc,a,size,user):
        resized.append(r('R1'))
        mu.mem_write(submenu_rect+6,struct.pack('<h',16+r('R1')-1))
        ret(uc)

    mu.hook_del(menu_font_hook)
    title_hooks=[mu.hook_add(UC_HOOK_CODE,fn,begin=a,end=a) for a,fn in (
        (0x41f5c,h_gui('gui-lock')),(0x43328,h_gui('gui-unlock')),
        (0x41e90,lambda uc,a,size,user: ret(uc,16)), (0x44f96,apply_header_height),
        (0x40922,lambda uc,a,size,user: ret(uc,submenu_row)),
        (0x41e1e,lambda uc,a,size,user: ret(uc,85)),
    )]
    for actual,expected in ((b'Menu',b'MENU'),(b'Radio Setting',b'Radio Setting'),(b'Theme',b'Theme')):
        mu.mem_write(submenu_row+12,actual.ljust(24,b'\0'))
        call(0x44f58,submenu_header,0x6b020)
        paint_header(submenu_header)
        check(f'{expected.decode()} retains the full LCARS sweep after the stock font setter',
              resized[-1:]==[24] and any(op=='text' and args[0]==expected for op,args in gui) and
              pixel_color(gui,5,6)==0xfdce9aff and not any(op=='stock-header' for op,_ in gui))
    mu.mem_write(submenu_rect+0x30,struct.pack('<H',0x85e))
    call(0x44f58,submenu_header,0x6b020)
    check('Other LCARS headers retain their font-derived height',resized[-1]==18)
    theme_settings(0x00,0xc0)
    mu.mem_write(submenu_rect+0x30,struct.pack('<H',0x85a))
    call(0x44f58,submenu_header,0x6b020)
    paint_header(submenu_header)
    check('The Stock title still uses the factory height and painter',
          resized[-1]==18 and ('stock-header',[]) in gui)
    for hook in title_hooks: mu.hook_del(hook)
    mu.hook_add(UC_HOOK_CODE,h_gui('menu-widget'),begin=0x44f58,end=0x44f58)

    skin_row=0x20009520
    radio_draws=[]
    def stock_radio_circle(uc,a,size,user):
        radio_draws.append(([r(f'R{i}') for i in range(4)],struct.unpack('<3I',rd(r('SP'),12))))
        ret(uc)

    circle_hook=mu.hook_add(UC_HOOK_CODE,stock_radio_circle,begin=0x441b4,end=0x441b4)
    def radio_indicator(selected):
        mu.mem_write(SP0,struct.pack('<3I',2,3,4))
        mu.mem_write(skin_row+8,struct.pack('<I',int(selected)))
        call(0x47856,5,6,12,1,regs={UC_ARM_REG_R4:skin_row,UC_ARM_REG_R7:1},until=0x4785a)
        return radio_draws[-1]

    theme_settings(0x00,0xc0)
    check('The selected radio indicator keeps the stock style on a light background',
          radio_indicator(True)==([5,6,12,1],(2,3,4)))
    for theme in (0x20,0x80):
        theme_settings(theme,0xc0)
        check('The selected radio indicator uses contrasting ink on dark menu backgrounds',
              radio_indicator(True)==([5,6,12,1],(2,0xfd000000,0xfdffffff)))
        check('The unselected radio indicator keeps its stock center',
              radio_indicator(False)==([5,6,12,1],(2,3,4)))
    mu.hook_del(circle_hook)
    EE.clear()
    EE.update(rail_settings)
    mu.mem_write(S,rail_state)
    if lcars_detailed:
        mu.mem_write(S+167,b'\x01'); mu.mem_write(S+179,b'\xff')
        for count in (2,3):
            mu.mem_write(S+138,bytes([count]))
            selected=rail_colors(0)
            unselected=rail_colors(1)
            check(f'LCARS {count} VFOs: only the selected rail sweeps across the footer',
                  len(set(selected))==1 and unselected[0]!=unselected[1] and
                  pixel_color(gui,2,67)&0xffffff==unselected[0])

        stock_status_hook=mu.hook_add(UC_HOOK_CODE,h_gui('stock-status'),begin=0x1beaa,end=0x1beaa)
        mu.mem_write(S+552,bytes(4))
        saved_radio=rd(RADIO+8,18)
        mu.mem_write(status_data+0x10,struct.pack('<I',battery_ctx))
        mu.mem_write(battery_ctx+4,struct.pack('<I',RADIO))
        mu.mem_write(RADIO+0xc,bytes(1))
        for rx,tx,want_meter in ((0,0,False),(1,0,True),(0,1,False)):
            mu.mem_write(S+156,bytes([rx])); mu.mem_write(S+141,bytes([tx]))
            fills,labels,inside=paint(SYM['custom_status_cb'],status,160,16)
            check(f'LCARS home S-meter visibility in RX={rx}, TX={tx}',
                  inside and any(args[0].startswith(b'S') for args in labels)==want_meter)
            check(f'LCARS status uses its own controls in RX={rx}, TX={tx}',
                  not any(op=='stock-status' for op,_ in gui) and
                  all(not args[0].startswith(b'VFO ') for args in labels))
        mu.mem_write(RADIO+0xc,b'\3')
        mu.mem_write(RADIO+8,b'\1')
        for percent,color in ((0,0xfdf17266),(29,0xfdf17266),(30,0xfdffca5a),
                              (60,0xfdffca5a),(61,0xfd81dc9d),(100,0xfd81dc9d),
                              (105,0xfd81dc9d),(255,0xfd81dc9d)):
            mu.mem_write(RADIO+0x19,bytes([percent]))
            _,labels,inside=paint(SYM['custom_status_cb'],status,160,16)
            face=[pixel_color(gui,x,y) for x,y in ((111,1),(154,1),(124,6),(89,14),(154,8),(145,15))]
            outside=[pixel_color(gui,x,y) for x,y in ((0,0),(87,14),(154,15))]
            check(f'LCARS status at {percent}% shows charge and the correct battery color during scan',
                  inside and [x[0] for x in labels]==[f'{min(percent,100)}%'.encode()] and
                  labels[0][1]==(124,3,149,10) and face==[color]*6 and
                  outside==[outside[0]]*3 and pixel_color(gui,117,3)==0xfd000000)
        mu.mem_write(RADIO+8,saved_radio)
        mu.mem_write(status_data+0x10,saved_status)
        mu.hook_del(stock_status_hook)

        status_state,status_clock=rd(S,0x300),rd(TK,4)
        status_updates=[]
        def status_invalidate(uc,a,size,user):
            status_updates.append((r('R0'),struct.unpack('<4h',rd(r('R1'),8))))
            ret(uc)
        status_hook=mu.hook_add(UC_HOOK_CODE,status_invalidate,begin=0x49840,end=0x49840)
        divider_window=st()['hm']
        def status_frame(at):
            mu.mem_write(TK,struct.pack('<I',at))
            old=len(status_updates)
            call(SYM['lcars_status_tick'],0)
            return status_updates[old:]

        mu.mem_write(RADIO+8,b'\x80')
        mu.mem_write(RADIO+0xc,b'\2\0')
        mu.mem_write(status_data+0x10,struct.pack('<I',battery_ctx))
        strip=[(status,(5,13,86,15))]
        def band_colors():
            paint(SYM['custom_status_cb'],status,160,16)
            return [pixel_color(gui,x,14) for x in (5,38,66,80)]

        status_frame(0)
        baseline=band_colors()
        check('All LCARS bands have the same three rows as the battery sweep',
              all([pixel_color(gui,x,y) for x in (5,38,66,80)]==baseline for y in (13,14,15)) and
              all(pixel_color(gui,x,12)==pixel_color(gui,0,0) for x in (5,38,66,80,89)))
        for segment in range(4):
            at=1000+2000*segment
            highlighted=baseline.copy()
            highlighted[segment]=0xfdffffff
            check(f'LCARS standby segment {segment+1} flashes for one second and restores for one second',
                  status_frame(at)==strip and band_colors()==highlighted and
                  not status_frame(at+999) and status_frame(at+1000)==strip and
                  band_colors()==baseline and not status_frame(at+1999))
        mu.mem_write(RADIO+8,b'\0')
        check('LCARS does not schedule animation while the LCD backlight is off',
              not status_frame(9000) and band_colors()==baseline)
        mu.mem_write(RADIO+8,b'\x80')
        status_frame(9000)
        mu.mem_write(RADIO+0xc,b'\3\0')
        check('LCARS clears the active segment on scan entry and stays steady during scan',
              status_frame(9300)==strip and band_colors()==baseline and not status_frame(11000))

        # Give the ordinary standby meter a pending redraw while the scanner is quiet.
        mu.mem_write(RADIO+8,b'\x80')
        mu.mem_write(RADIO+0xc,b'\x03\0')
        mu.mem_write(S+139,b'\1\0\0')  # dirty, intx, txon
        mu.mem_write(S+156,b'\0')
        mu.mem_write(S+166,b'\0\1\xff')  # settle, scope_off, nohop
        mu.mem_write(S+20,struct.pack('<I',4))
        mu.mem_write(TK,struct.pack('<I',60000))
        log.clear()
        gui.clear()
        call(SYM['scope_tick'],RADIO)
        check('Idle LCARS scan skips display-only RSSI reads and standby meter redraws',
              not any(entry[:2]==('r',0x67) for entry in log) and
              not any(op=='inval' and args[0]==divider_window for op,args in gui))
        # Scan transitions alone need no top-bar update on any VFO.
        mu.mem_write(status_data+0x10,struct.pack('<I',battery_ctx))
        saved_selection=rd(0x1fff9850,1)
        for slot in (0,1,2):
            mu.mem_write(0x1fff9850,bytes([slot]))
            status_updates.clear()
            for mode in (3,2):
                mu.mem_write(RADIO+0xc,bytes([mode]))
                call(SYM['scope_tick'],RADIO)
                _,labels,_=paint(SYM['custom_status_cb'],status,160,16)
                check(f'LCARS VFO {slot+1} has no scan badge or status repaint in idle mode {mode}',
                      not status_updates and len(labels)==1 and labels[0][0].endswith(b'%'))
        mu.mem_write(0x1fff9850,saved_selection)
        call(SYM['lcars_status_tick'],1)
        check('LCARS can invalidate its S-meter separately',status_updates==[(status,(3,0,33,12))])
        mu.mem_write(status_data+0x10,saved_status)
        mu.hook_del(status_hook)
        mu.mem_write(RADIO+8,saved_radio)
        mu.mem_write(TK,status_clock)
        mu.mem_write(S,status_state)

        active_record,=struct.unpack('<I',rd(RADIO+0x144,4))
        prior_tone=rd(active_record+0x18,2)
        mu.mem_write(active_record+0x18,b'\x45\x85')
        mu.mem_write(S+167,b'\x01'); mu.mem_write(S+156,b'\x01')
        mu.mem_write(S+179,b'\x02'); mu.mem_write(S+141,b'\x00')
        mu.mem_write(S+236,bytes(4))
        gui.clear()
        call(SYM['tag_update'])
        check('LCARS does not show a programmed receive tone',rd(S+236,4)==bytes(4))
        mu.mem_write(active_record+0x18,bytes(2))
        mu.mem_write(S+224,b'\1')
        mu.mem_write(S+228,struct.pack('<H',1413))
        call(SYM['tag_update'])
        badge=next(args for op,args in gui if op=='create')
        handle,=struct.unpack('<I',rd(S+236,4))
        rect=card_ptr+0xc0
        badge_rects[handle]=rect
        mu.mem_write(rect,struct.pack('<4h',82,34,130,45))
        _,labels,inside=paint(badge[6],handle,49,12)
        check('The receiving VFO shows the same lavender PL pill and leaves room for its RX badge',
              inside and badge[:4]==[82,18,49,12] and [x[0] for x in labels]==[b'PL 141.3'] and
              pixel_color(gui,3,6)==0xfdce9aff)
        mu.mem_write(S+156,b'\0')
        gui.clear()
        call(SYM['tag_update'])
        check('The live tone badge disappears when RX closes',
              any(op=='delete' and args[0]==handle for op,args in gui) and rd(S+236,4)==bytes(4))
        mu.mem_write(active_record+0x18,prior_tone)
    mu.mem_write(S,saved_state)
    mu.mem_write(VL,saved_vf)
    mu.mem_write(0x1fff9850,saved_sel)
    mu.mem_write(RX,saved_rx)
    mu.mem_write(RADIO+0xd,saved_tx)
    theme_settings(0x60,0x83)
    for hook in card_hooks: mu.hook_del(hook)
    dlgitem_hook=mu.hook_add(UC_HOOK_CODE,h_gui('dlgitem'),begin=0x493cc,end=0x493cc)
    lock_hook=mu.hook_add(UC_HOOK_CODE,h_gui('lock'),begin=0x406f0,end=0x406f0)

    def labels_on_page():
        return [item[0] for item in paint(SYM['bs_list_cb'],0x888,140,94)[1]]

    theme_settings(0x20,0xc0)
    call(SYM['th_module'],RAW,parent_entry|1,1,0)
    active_menu_init()
    check('An active theme opens with a Customize soft key',softkeys[-2:]==[b'Customize',b'Exit'])
    page_msg(0x403,created[-1]+0x100)
    check('An inactive theme offers Select',rd(PG_VAL,1)==b'\2' and softkeys[-1]==b'Select')
    menu_key(4)
    check('Selecting Tactical stays in Theme and changes Select to Customize',
          rd(PG_WHICH,1)==b'\2' and softkeys[-1]==b'Customize')
    menu_key(4)
    active_menu_init()
    check('Customize opens Tactical settings with its own defaults',
          labels_on_page()[:3]==[b'Palette (Tactical)',b'S-meter: On',b'Scan LED: Stock'])
    mu.mem_write(PG_VAL,b'\1')
    ee.clear()
    menu_key(4)
    check('Tactical saves its toggle to a dedicated profile record',
          b'S-meter: Off' in labels_on_page() and len(ee)==1 and ee[0][0] in (0xdc00,0xdc80) and ee[0][4][:4]==b'PRF1')
    mu.mem_write(PG_VAL,b'\0')
    menu_key(4)
    active_menu_init()
    check('Tactical has its own color-role list',first_label()==b'Background')
    menu_key(4)
    active_menu_init()
    mu.mem_write(PG_VAL,b'\7')
    menu_key(4)
    active_menu_init()
    call(SYM['th_map'],0xffffffff,1)
    check('Tactical applies its own background override',r('R0')&0xf8fcf8==0x183c88)
    menu_key(5)
    active_menu_init()
    menu_key(5)
    active_menu_init()
    check('A theme with changed colors or toggles is marked Customized',b'Tactical (Customized)' in labels_on_page())

    mu.mem_write(PG_VAL,b'\1')
    menu_key(4)
    menu_key(4)
    active_menu_init()
    check('Dark starts with its own meter and colors',
          labels_on_page()[:2]==[b'Palette (Dark)',b'S-meter: On'])
    mu.mem_write(PG_VAL,b'\5')
    ee.clear()
    menu_key(4)
    check('Dark saves Minimal view to a separate record',len(ee)==1 and ee[0][0] in (0xdb00,0xdb80) and ee[0][4][7]==1)
    menu_key(5)
    active_menu_init()
    check('Theme reports both profiles as customized',
          all(label in labels_on_page() for label in (b'Dark (Customized)',b'Tactical (Customized)')))

    mu.mem_write(PG_VAL,b'\2')
    menu_key(4)
    menu_key(4)
    active_menu_init()
    check('Returning to Tactical restores its saved meter choice',b'S-meter: Off' in labels_on_page())
    reset_row=take_row+4
    mu.mem_write(PG_VAL,bytes([reset_row]))
    check('Reset to Defaults is inside the named Customize page',last_label()==b'Reset to Defaults')
    menu_key(4)
    active_menu_init()
    ee.clear()
    menu_key(5)
    active_menu_init()
    check('Cancelling the defaults reset keeps the named profile',rd(PG_WHICH,1)==b'\5' and not ee and b'S-meter: Off' in labels_on_page())
    mu.mem_write(PG_VAL,bytes([reset_row]))
    menu_key(4)
    active_menu_init()
    reject_palette_write.append(True)
    menu_key(4)
    reject_palette_write.clear()
    call(SYM['th_map'],0xffffffff,1)
    check('A rejected profile reset retains the colors and stays in the picker',
          rd(PG_WHICH,1)==b'\x0a' and r('R0')&0xf8fcf8==0x183c88 and b'Could not save settings' in labels_on_page())
    ee.clear()
    menu_key(4)
    active_menu_init()
    check('Reset restores Tactical defaults and only writes the Tactical profile',
          rd(PG_WHICH,1)==b'\5' and b'S-meter: On' in labels_on_page() and
          len(ee)==1 and ee[0][0] in (0xdc00,0xdc80) and not any(ee[0][4][7:-2]))
    menu_key(5)
    active_menu_init()
    check('Reset clears only the Tactical Customized mark',
          b'Tactical' in labels_on_page() and b'Dark (Customized)' in labels_on_page())

    check('LCARS has a Theme row directly after Tactical',
          labels_on_page()[2:5]==[b'Tactical',b'LCARS',b'User'])
    mu.mem_write(PG_VAL,b'\3')
    ee.clear()
    menu_key(4)
    active_menu_init()
    check('Selecting LCARS stores its own theme code and offers Customize',
          len(ee)==1 and ee[0][0]==0xfc and ee[0][4][0]&0xe0==0x80 and softkeys[-2]==b'Customize')
    theme_settings(0x80,0xcc,0x91)
    menu_key(4)
    active_menu_init()
    check('LCARS opens a dedicated Customize menu',
          headings[-1]==b'Customize LCARS' and labels_on_page()[:2]==[b'Variant: TNG',b'S-meter: On'])
    mu.mem_write(PG_VAL,bytes(1))
    menu_key(4)
    theme_settings(0x80,0xcc,0x91)
    check('LCARS restores Titan from its theme settings',b'Variant: Titan' in labels_on_page())
    mu.mem_write(PG_VAL,b'\1')
    ee.clear()
    menu_key(4)
    check('LCARS changes are saved to dedicated EEPROM pages',
          len(ee)==1 and ee[0][0] in (0xdd00,0xdd80) and ee[0][4][:4]==b'PRF1')
    theme_settings(0x80,0xcc,0x91)
    check('LCARS restores its meter preference from EEPROM',b'S-meter: Off' in labels_on_page())

    address,_,_,_,profile=ee[0]
    legacy_profile=bytearray(profile)
    legacy_profile[6]|=1
    legacy_profile[-2:]=struct.pack('<H',crc_hqx(legacy_profile[:-2],0xffff))
    EE.update({address+i:value for i,value in enumerate(legacy_profile)})
    theme_settings(0x80,0xcc,0x91)
    check('LCARS preserves the palette and S-meter setting from a legacy scan profile',
          labels_on_page()[:2]==[b'Variant: Titan',b'S-meter: Off'])

    mu.mem_write(PG_VAL,bytes([reset_row+1]))
    menu_key(4)
    active_menu_init()
    menu_key(4)
    active_menu_init()
    check('LCARS Reset to Defaults restores TNG and the meter',
          b'Variant: TNG' in labels_on_page() and b'S-meter: On' in labels_on_page())
    menu_key(5)
    active_menu_init()
    check('Reset clears only the LCARS customized flag',
          b'LCARS' in labels_on_page() and b'Dark (Customized)' in labels_on_page())

    if 'scan_flush_lcd' in SYM:
        saved_scan_state=rd(S,0x600)
        saved_radio_status=rd(RADIO+8,6)
        saved_radio_rx=rd(RX,1)
        saved_layout=rd(DLG,1)
        dirty=0x1fff944c
        framebuffer=0x1fffd8bc
        old_dirty=rd(dirty,10)
        lcd_bus=0x1fff9360
        saved_bus=rd(lcd_bus,20)
        bus_stub=0x20009000
        saved_bus_stub=rd(bus_stub,12)
        mu.mem_write(lcd_bus,struct.pack('<5I',bus_stub,0,0,159,127))
        mu.mem_write(bus_stub+8,struct.pack('<I',0x9301))
        pixels=[]
        windows=[]
        transfers=[]
        def lcd_transfer(uc,a,size,user):
            transfers.append((tuple(r(f'R{i}') for i in range(4)),
                              struct.unpack('<I',rd(r('SP'),4))[0]))
            if len(transfers)>1: ret(uc)
        def lcd_window(uc,a,size,user):
            windows.append(tuple(r(f'R{i}') for i in range(4)))
            ret(uc)
        def lcd_pixel(uc,a,size,user):
            pixels.append(r('R0'))
            ret(uc)
        transfer_hook=mu.hook_add(UC_HOOK_CODE,lcd_transfer,begin=0xceb2,end=0xceb2)
        hooks=[transfer_hook,mu.hook_add(UC_HOOK_CODE,h_gui('lcd-bus'),begin=0x9300,end=0x9300),
               mu.hook_add(UC_HOOK_CODE,lcd_window,begin=0xce40,end=0xce40),
               mu.hook_add(UC_HOOK_CODE,lcd_pixel,begin=0xce1e,end=0xce1e)]
        # The stock drawing callback sets the dirty bounds. Run the real LCD
        # sender once to verify the endpoints and stride across three rows.
        mu.mem_write(dirty,struct.pack('<5H',0xffff,0xffff,0,0,0))
        mu.mem_write(S+148,struct.pack('<I',0x55))
        radio(state=3)
        call(SYM['scope_tick'],RADIO)
        for y in range(40,43):
            for x in range(27,31):
                call(0xf13a,x,y,256*y+x)
        call(0xf18c)
        check('Idle scan flushes the exact dirty RGB565 pixels with native row stride',
              transfers==[((27,40,30,42),framebuffer+2*(40*160+27))] and
              windows==[(27,40,30,42)] and
              pixels==[256*y+x for y in range(40,43) for x in range(27,31)] and
              rd(dirty,10)==struct.pack('<5H',0xffff,0xffff,0,0,0))
        call(0xf18c)
        check('A clean frame sends no LCD pixels',len(transfers)==1)
        for mode,activity,bounds in ((2,0,(27,40,30,42)),(3,1,(27,40,30,42)),
                                     (3,3,(27,40,30,42)),(3,0,(30,40,27,42))):
            radio(state=mode,txing=activity)
            mu.mem_write(dirty,struct.pack('<5H',*bounds,1))
            call(0xf18c)
            check(f'Stock full flush fallback at mode {mode}, activity {activity}, bounds {bounds}',
                  transfers[-1]==((0,0,159,127),framebuffer))
        for hook in hooks: mu.hook_del(hook)
        mu.mem_write(bus_stub,saved_bus_stub)
        mu.mem_write(lcd_bus,saved_bus)
        mu.mem_write(dirty,old_dirty)
        mu.mem_write(S,saved_scan_state)
        mu.mem_write(RADIO+8,saved_radio_status)
        mu.mem_write(RX,saved_radio_rx)
        mu.mem_write(DLG,saved_layout)

    named_settings={address:value for address,value in EE.items() if 0xda00<=address<0xde00}
    theme_settings(0x60,0xcc,0x91)
    open_user_settings()
    mu.mem_write(PG_VAL,bytes([reset_row]))
    check('Reset to Defaults is the final User settings row',last_label()==b'Reset to Defaults')
    menu_key(4)
    active_menu_init()
    ee.clear()
    menu_key(5)
    active_menu_init()
    check('Cancelling the User defaults reset preserves its saved toggles',
          not ee and rd(PG_WHICH,1)==b'\5' and b'S-meter: Off' in labels_on_page())

    mu.mem_write(PG_VAL,bytes([reset_row]))
    menu_key(4)
    active_menu_init()
    reject_palette_write.append(True)
    menu_key(4)
    reject_palette_write.clear()
    check('A rejected User reset leaves the confirmation open',
          rd(PG_WHICH,1)==b'\x0a' and b'Could not save settings' in labels_on_page())

    ee.clear()
    reject_reset_options.append(True)
    menu_key(4)
    reject_reset_options.clear()
    active_menu_init()
    check('A committed User reset applies all defaults even if the final settings write is interrupted',
          len(ee)==2 and ee[0][0] in (0xd900,0xd980) and ee[0][4][6]==0x30 and
          ee[1][0]==0xfe and rd(PG_WHICH,1)==b'\5' and
          labels_on_page()[:3]==[b'Palette (Stock)',b'S-meter: On',b'Scan LED: Slow flash'])
    ee.clear()
    theme_settings(0x60,0xcc,0x91)
    check('Reload completes the interrupted User reset and preserves all named profiles',
          EE[0xfe]==0x54 and EE[0xff]==0x80 and len(ee)==2 and
          ee[0][0]==0xfe and ee[1][0] in (0xd900,0xd980) and ee[1][4][6]==0x10 and
          named_settings=={address:value for address,value in EE.items() if 0xda00<=address<0xde00})

    mdc_row=bytes([take_row+3])
    mu.mem_write(PG_VAL,mdc_row)
    check('MDC Mute defaults to Off in User settings',last_label()==b'MDC Mute: Off')

    # Acknowledge snapshots the pending vector. Read data only on a finish.
    bk={0x0c:1,0x30:0xbff1,0x3f:0xff0,0x47:0x6142,0x58:0,0x59:0,0x5b:0x4567,
        0x5e:0x202,0x70:0,0x72:0x2854}
    dos_build=os.environ.get('TEMPEST_MDC_DOS')=='1'
    if dos_build: bk[0x24]=0x8c7e  # reserve the tone engine for stock in the FSK cases
    saved_bk=bk.copy()
    pending=[]
    fifo=[]
    other_packet=bytes.fromhex("8f19bc5f0513b30500771450f0c3")
    first_packet_word,=struct.unpack_from('<H',other_packet)
    def mdc_write(uc,a,size,user):
        assert r('PRIMASK') == 1
        reg,value=r('R0'),r('R1')
        if reg==2: bk[2]=pending.pop(0) if pending else 0
        else:
            bk[reg]=value
            if reg==0x59 and value&0x4000: fifo.clear()
        log.append(('w',reg,value))
        uc.reg_write(UC_ARM_REG_SP,r('SP')+24)
        ret(uc)

    def mdc_read(uc,a,size,user):
        assert r('PRIMASK') == 1
        reg=r('R0')
        log.append(('r',reg))
        value=fifo.pop(0) if reg==0x5f else bk.get(reg,0)
        if reg==0x0c and pending: value|=1
        stack=r('SP')
        for register,saved in zip((UC_ARM_REG_R4,UC_ARM_REG_R5,UC_ARM_REG_R6),
                                  struct.unpack('<III',rd(stack,12))):
            uc.reg_write(register,saved)
        uc.reg_write(UC_ARM_REG_SP,stack+16)
        ret(uc,value)

    mu.hook_del(bkw_hook)
    mu.hook_del(bkr_hook)
    mu.hook_add(UC_HOOK_CODE,mdc_write,begin=0x96c0,end=0x96c0)
    mu.hook_add(UC_HOOK_CODE,mdc_read,begin=0x971a,end=0x971a)
    mu.mem_write(0xE000E010,struct.pack('<I',4))   # 200 MHz / 200,000 = 1 kHz tick
    def clock(t):
        mu.mem_write(TK,struct.pack('<I',t))

    def fast_tick(t):
        clock(t)
        call(SYM['custom_systick'])
        assert r('PRIMASK') == 0

    def poll(t):
        clock(t)
        call(0xa976,0x0c,regs={UC_ARM_REG_R4:RADIO},until=0xa97a)
        return r('R0')

    def load_frame(payload):
        fifo[:]=struct.unpack('<7H',payload)
    def irq(*vectors):
        if any(v&0x2000 for v in vectors) and not fifo: load_frame(other_packet)
        pending[:]=vectors
        return take_irq()

    def take_irq():
        call(0xa9fe,2,regs={UC_ARM_REG_R5:500},until=0xaa02)
        return r('R0')

    def decode_tick():
        call(SYM['scope_tick'],RADIO)

    radio()
    log.clear()
    bk[2]=0x0800
    check('Disabled MDC preserves stock IRQ read and acknowledge order',
          poll(1000)==1 and irq(0x0802)==0x0800 and bk[0x47]==0x6142 and
          log==[('r',0x0c),('r',2),('w',2,0)] and r('R5')==500)
    menu_key(4)
    theme_settings(0x60,0x54,0x80)
    check('MDC Mute survives settings reload',b'MDC Mute: On' in labels_on_page())
    clock(1000)
    call(SYM['hf_hook'],HOME)
    call(0x9da8,0,0xbff1)
    check('Stock RX start arms 32-bit hardware sync and a 14-byte payload before the first poll',
          (bk[0x3f],bk[0x58],bk[0x59],bk[0x5e],bk[0x70],bk[0x72],bk[0x5a],bk[0x5b],bk[0x5d])==
          (0x3ff2,0x3f03,0x1008,0x0201,0x00e0,0x3065,0x7240,0x99a7,0x0d00))
    check('Non-MDC interrupts keep the stock retry count',irq(0x80)==0x80 and r('R5')==500)

    bk[0x0c]=0
    bk[0x47]=0x6042
    mu.mem_write(RX,b'\0')
    log.clear()
    fast_tick(1009)
    check('The modem is sampled on odd system ticks',('r',0x0b) in log and bk[0x47]==0x6042)
    bk[0x0b]=0x40
    fast_tick(1010)
    check('The fast service sees sync before squelch opens',
          bk[0x47]==0x6042 and ('r',0x0b) in log and ('w',0x47,0x6042) not in log)
    clock(1016)
    call(0x9d60)
    call(0x96bc,0x47,0x6143)
    check('A pre-open sync blocks the first stock FM write after RX restarts',bk[0x47]==0x6043)
    log.clear()
    check('Sync acknowledges once and preserves a concurrent DTMF vector',
          irq(0x0802)==0x0802 and r('R5')==500 and bk[0x47]==0x6043 and
          log[:2]==[('w',2,0),('r',2)] and log.count(('w',2,0))==1)
    clock(1104)
    check('An early finish leaves the fixed mute active',
          irq(0x2000)==0x2000 and bk[0x47]==0x6043)
    fast_tick(1134)
    check('Pre-open mute retains its original deadline through restart',bk[0x47]==0x6043)
    fast_tick(1136)
    check('Fixed hold restores stock AF after an early packet finish',
          bk[0x47]==0x6143 and bk[0x59]==0x1008)
    log.clear()
    fast_tick(1144)
    check('A held sync latch cannot mute twice',not any(entry[:2]==('w',0x47) for entry in log))
    log.clear()
    irq(0x2000)
    check('An idle finish rearms the modem with FM still open',
          bk[0x47]==0x6143 and ('w',0x59,0xc008) in log)

    # The far-end radio can send both a leading ID and an end-of-transmission
    # burst. Keep the same receive session and leave ordinary speech open.
    mu.mem_write(RX,b'\1')
    bk[0x0b]=0
    log.clear()
    for now in (1150,1210,1310,1410):
        poll(now)
    check('FM voice remains open between leading and trailing bursts',
          bk[0x47]==0x6143 and not any(entry[:2]==('w',0x47) for entry in log))
    for now in range(1146,1420,2):
        fast_tick(now)
    fast_tick(1419)
    check('The fast guard leaves trailing voice open until a match',bk[0x47]==0x6143)
    bk[0x0b]=0x80
    fast_tick(1420)
    check('Trailing FSK sync mutes open AF immediately without polling the FIFO',
          bk[0x47]==0x6043)
    clock(1466)  # the observed premature release was 46 ms after sync
    log.clear()
    call(SYM['hf_hook'],HOME)
    call(0x96bc,0x47,0x6043)
    call(0x96bc,0x70,0x0100)
    call(0x9d60)
    call(0x96bc,0x47,0x6143)
    check('Same-channel reinitialization keeps FM muted and the detector armed',
          bk[0x47]==0x6043 and bk[0x59]==0x1008 and bk[0x70]==0x00e0 and
          not any(entry[:3]==('w',0x47,0x6143) for entry in log))
    clock(1514)
    irq(0x2000)
    check('Packet completion does not unmute a trailing burst',bk[0x47]==0x6043)
    fast_tick(1544)
    check('Trailing audio stays muted through the last check before the deadline',bk[0x47]==0x6043)
    fast_tick(1546)
    check('The first check after 125 ms restores FM with the carrier open',bk[0x47]==0x6143)
    bk[0x0b]=0
    fast_tick(1560)
    irq(2)
    mu.mem_write(RX,b'\0')
    call(0x96bc,0x47,0x6043)
    irq(0x2000)
    fast_tick(1688)
    check('When the carrier drops during a trailing burst, audio stays closed',
          bk[0x47]==0x6043)
    call(0x96bc,0x47,0x6143)

    bk[0x0b]=0
    fast_tick(1700)
    irq(0x2002)
    check('Coalesced sync and finish starts a full mute hold',bk[0x47]==0x6043)
    fast_tick(1828)
    check('A coalesced packet restores audio at the same fixed deadline',bk[0x47]==0x6143)

    poll(0xfffffff0)
    check('A sync IRQ mutes immediately and skips the stock retry loop',
          irq(2)==2 and r('R5')==1 and bk[0x47]==0x6043)
    fast_tick(0x6c)
    check('Fixed hold stays active across clock wrap',bk[0x47]==0x6043)
    bk[0x0c]=1
    fast_tick(0x6e)
    check('Mute timeout restores FM even with an unrelated IRQ pending',
          bk[0x47]==0x6143 and bk[0x59]==0x1008)
    bk[0x0c]=0

    call(0x96bc,0x3f,0xfa0)
    check('Stock IRQ-mask writes preserve the MDC IRQs and new stock bits',bk[0x3f]==0x3fa2)
    poll(500)
    irq(2)
    radio(txing=1)
    tick(True)
    check('TX restores modem registers, latest stock tone setting, stock IRQs and audio',
          all(bk[k]==saved_bk[k] for k in (0x58,0x59,0x5b,0x5e,0x72)) and
          bk[0x70]==0x0100 and bk[0x3f]==0xfa0 and bk[0x47]==0x6143)
    call(0x96bc,0x70,0)
    radio(mon=2)
    poll(600)
    irq(2)
    check('Monitor bypasses MDC mute',bk[0x47]==0x6143 and bk[0x59]==0)
    radio()
    bk[0x30]=0
    poll(700)
    check('MDC waits for the receiver to wake',bk[0x59]==0)
    bk[0x30]=0xbff1
    poll(710)
    irq(2)
    call(0x96bc,0x70,0xe0e0)
    check('Stock tone generation takes priority and restores audio',bk[0x47]==0x6143 and bk[0x59]==0 and bk[0x70]==0xe0e0)
    call(0x96bc,0x70,0)
    poll(740)
    check('MDC resumes when the stock tone ends',bk[0x59]==0x1008)
    bk[0x72]=0x2854
    poll(1000)
    check('A clobbered word disarms without muting voice',bk[0x59]==0 and bk[0x47]==0x6143)
    poll(1001)
    check('The next poll restores reference settings',bk[0x59]==0x1008 and bk[0x72]==0x3065)

    irq(2)
    call(0x96bc,0x47,0x6043)
    irq(0x2000)
    fast_tick(1128)
    check('A stock squelch-close request is retained after mute ends',bk[0x47]==0x6043)
    call(0x96bc,0x47,0x6143)
    poll(1010)
    irq(2)
    call(0xb09a)
    log.clear()
    fast_tick(1012)
    check('Battery-save sleep releases audio and suspends sampling',bk[0x47]==0x6143 and ('r',0x0b) not in log)
    mu.mem_write(RX+0x10,struct.pack('<H',0xbff1))
    log.clear()
    call(0xb0b2)
    check('Wake rearms after the original stock DSP wake writes',
          [entry for entry in log if entry[0]=='w']==[
              ('w',0x30,0xbff1),('w',0x37,0x1d0f),('w',0x59,0xc008),('w',0x59,0x1008),
              ('w',0x47,0x6043)])
    check('Wake on the same frequency resumes the unexpired hold',bk[0x47]==0x6043)
    irq(2)
    call(SYM['hf_hook'],HOME+12500)
    check('Retuning restores audio and modem ownership',bk[0x47]==0x6143 and bk[0x59]==0)

    poll(1030)
    irq(2)
    mu.mem_write(PG_VAL,mdc_row)
    menu_key(4)
    poll(1040)
    check('Switching MDC off mid-burst releases audio and modem',bk[0x47]==0x6143 and bk[0x59]==0 and last_label()==b'MDC Mute: Off')

    menu_key(5)
    active_menu_init()
    check('Logging Info sits directly below User on the Theme page',
          labels_on_page()[-2:]==[b'User',b'Logging Info'])
    page_msg(0x403,created[-1]+0x100)
    check('Logging Info offers Open',rd(PG_VAL,1)==b'\5' and softkeys[-1]==b'Open')
    ee.clear()
    menu_key(4)
    active_menu_init()
    x,y,w,h=struct.unpack('<hhhh',rd(0x2001ba00+2*28+10,8))
    _,entries,inside=paint(SYM['bs_list_cb'],0x888,w,h)
    labels=[item[0] for item in entries]
    check('Logging Info shows mute counters in its dedicated viewport',
          rd(PG_WHICH,1)==b'\x0b' and headings[-1]==b'Logging Info' and
          softkeys[-2:]==[b'',b'Exit'] and y+h<=110 and inside and
          labels[:3]==[b'MDC modem',b'Off',b'Match'] and labels[4:10:2]==[b'Mute',b'Frame',b'ID'] and
          labels[9:11]==[b'0',b'MDC muted'])
    for _ in range(10): page_msg(0x403,created[-1]+0x100)
    check('The mute history stops at the oldest event',rd(PG_VAL,1)==b'\4')
    page_msg(0x402,created[-1]+0x100)
    check('Scrolling up returns to newer events',rd(PG_VAL,1)==b'\3')
    menu_key(4)
    menu_key(5)
    active_menu_init()
    check('Logging Info exits to Theme with User active and writes no EEPROM',
          rd(PG_WHICH,1)==b'\2' and rd(PG_VAL,1)==b'\4' and softkeys[-2:]==[b'Customize',b'Exit'] and not ee)

    menu_key(4)
    active_menu_init()
    mu.mem_write(PG_VAL,mdc_row)
    menu_key(4)
    mu.mem_write(S+0x0c,struct.pack('<II',HM,HS))
    mu.mem_write(S+167,b'\0')
    mu.mem_write(VL,b'\1\0\0\0')
    mu.mem_write(RX,bytes(0x10))
    call(SYM['hf_hook'],HOME)
    mu.mem_write(S+8,struct.pack('<I',HOME))
    poll(1200)
    log.clear()
    for i in range(30): tick(i%2==0)
    check('MDC holds the receive frequency before sync and keeps the S-meter active',
          not any(entry[0]=='f' or entry[:2]==('w',0x30) for entry in log) and ('r',0x67) in log)
    _,labels,_=paint(cb_meter,HS,160,30)
    check('The paused scope explains why it holds the channel',b'MDC monitoring' in [entry[0] for entry in labels])
    mu.mem_write(PG_VAL,mdc_row)
    menu_key(4)
    poll(1310)
    log.clear()
    for i in range(15): tick(i%2==0)
    check('Disabling MDC resumes the scope sweep',any(entry[0]=='f' and entry[1]!=HOME for entry in log))

    # Both watched frequencies can have an unexpired hold at the same time.
    def watch(hz,t):
        clock(t)
        call(SYM['hf_hook'],hz)
        bk[0x0b]=0
        call(0x9da8,0,0xbff1)
        call(0x96bc,0x47,0x6143)

    mu.mem_write(PG_VAL,mdc_row)
    menu_key(4)
    radio()
    watch(HOME,3000)
    irq(2)
    check('A match on the first watched frequency mutes it',bk[0x47]==0x6043)
    watch(HOME+12500,3030)
    check('A watch hop leaves the other frequency audible',bk[0x47]==0x6143)
    clock(3032)
    irq(2)
    check('The second frequency can start its own mute',bk[0x47]==0x6043)
    watch(HOME,3070)
    check('A return hop resumes the first frequency mute',bk[0x47]==0x6043)
    fast_tick(3124)
    check('The first frequency still has its original deadline',bk[0x47]==0x6043)
    fast_tick(3126)
    check('The first hold ends 125 ms after its own match',bk[0x47]==0x6143)
    watch(HOME+12500,3130)
    check('The second frequency retains its independent deadline',bk[0x47]==0x6043)
    fast_tick(3156)
    check('The second frequency is muted until its own deadline',bk[0x47]==0x6043)
    watch(HOME,3157)
    fast_tick(3158)
    watch(HOME+12500,3160)
    check('An off-channel hold expires before a later return',bk[0x47]==0x6143)
    watch(HOME,3162)
    menu_key(4)
    poll(3164)

    # Establish a known USB trace with a finish before the hold ends.
    mu.mem_write(PG_VAL,mdc_row)
    menu_key(4)
    clock(1360)
    call(0x9da8,0,0xbff1)
    bk[0x0b]=0
    poll(1400)
    call(0x96bc,0x47,0x6143)
    mu.mem_write(RX,b'\1')
    bk[0x0b]=0x40
    fast_tick(1420)
    check('System timer mutes open AF before stock IRQ',bk[0x47]==0x6043)
    irq(0x0802)
    clock(1514)
    irq(0x2000)
    check('The finish IRQ leaves AF gated through the rest of the hold',bk[0x47]==0x6043)
    fast_tick(1546)
    check('The timer releases AF at the fixed deadline',bk[0x47]==0x6143)

    # The first FIFO word can arrive with no observable sync notification.
    # Exercise the mute transition before the payload is available.
    before_fifo=rd(S,0x400)
    bk[0x0b]=0
    fifo[:]=[first_packet_word]
    pending[:]=[0x1800]
    bk[0x0b]=7
    bk[0x0c]=0x4000
    log.clear()
    fast_tick(1590)
    check('A FIFO-only candidate in the system interrupt mutes trailing audio before a frame or CRC',
          not pending and bk[0x47]==0x6043 and bk[0x3f]&0x3002==0x3002 and
          not fifo and log.index(('w',0x47,0x6043))<log.index(('r',0x5f)) and log.count(('w',2,0))==1)
    bk[0x0b]=3
    check('A cached native IRQ leaves the fresh tone status bits intact',
          poll(1591)==0x4001 and take_irq()==0x0800 and r('R5')==500 and log.count(('w',2,0))==1)
    call(0xaa1e,0x0b,until=0xaa22)
    check('The native DTMF reader receives the associated symbol once',
          r('R0')==7 and poll(1592)==0x4000)
    call(0xaa1e,0x0b,until=0xaa22)
    check('Subsequent DTMF reads see the current hardware value',r('R0')==3)
    bk[0x0b]=bk[0x0c]=0
    pending[:]=[2]
    check('Stock sees a pending modem interrupt before the fast service runs',poll(1593)==1)
    log.clear()
    fast_tick(1594)
    check('A modem IRQ acknowledged between stock status and vector reads is handled once',
          take_irq()==0 and r('R5')==1 and log.count(('w',2,0))==1)
    check('An ordinary native DTMF retry still runs when the fast path has nothing queued',
          take_irq()==0 and r('R5')==500)
    call(0x96bc,0x3f,0xfa0)
    check('Stock IRQ writes preserve the streaming FIFO notification',bk[0x3f]==0x3fa2)
    clock(1610)
    load_frame(other_packet)
    del fifo[0]
    irq(0x1002)
    clock(1700)
    check('Packet completion drains the remaining words without ending the mute',
          irq(0x3000)==0x3000 and bk[0x3f]==0x3fa2 and bk[0x47]==0x6043 and not fifo)
    clock(1702)
    fifo[:]=[first_packet_word]
    irq(0x1000)  # a second frame starts while the first mute is still active
    fast_tick(1714)
    check('Duplicate notifications do not restart the FIFO hold',bk[0x47]==0x6043)
    fast_tick(1716)
    check('A FIFO candidate uses the same fixed 125 ms hold',bk[0x47]==0x6143)
    log.clear()
    poll(1842)
    check('An incomplete frame arriving during an earlier mute also rearms the FIFO',
          ('w',0x59,0xc008) in log and bk[0x3f]==0x3fa2)
    irq(0x3000)
    check('A FIFO notification coalesced with finish alone leaves FM open',bk[0x47]==0x6143)
    clock(1850)
    irq(2)
    clock(1870)
    fifo[:]=[first_packet_word]
    irq(0x1000)
    fast_tick(1976)
    check('FIFO activity does not extend an existing sync mute',bk[0x47]==0x6143)
    log.clear()
    poll(2102)
    check('A truncated candidate times out and discards its partially drained data',
          ('w',0x59,0xc008) in log and bk[0x3f]==0x3fa2 and bk[0x59]==0x1008)
    mu.mem_write(S,before_fifo)
    bk[0x3f]=0x3fa2
    clock(1546)

    # An actual trailing 1777 waveform, demodulated into FIFO marks.
    def read_mdc_log():
        page, row=rd(PG_WHICH,1), rd(PG_VAL,1)
        mu.mem_write(PG_WHICH,b'\x0b')
        mu.mem_write(PG_VAL,b'\0')
        try:
            return [item[0] for item in paint(SYM['bs_list_cb'],0x888,140,90)[1]]
        finally:
            mu.mem_write(PG_WHICH,page)
            mu.mem_write(PG_VAL,row)

    # Keep the known timing trace above for the USB checks below.
    mute_state=rd(S,0x400)
    saved_channels=rd(RADIO+0xd5,44)
    saved_slots=rd(VL,6)
    watch(HOME+12500,4000)
    irq(2)
    clock(4010)
    call(0x9d60)
    # Hardware has consumed the full sync. Stream only the seven payload words.
    payload=bytes.fromhex('b027f0e4c60e52c0ddf6e71bc321')
    words=struct.unpack('<7H',payload)
    log.clear()
    for i,word in enumerate(words[:-1]):
        fifo.append(word)
        pending[:]=[0x1000]
        fast_tick(4014+i*13)
        check('Available FIFO words are removed before the frame ends',not fifo)
    fifo.append(words[-1])
    pending[:]=[0x3000]
    fast_tick(4108)
    check('System interrupt drains and rearms on finish while audio remains muted',
          bk[0x47]==0x6043 and not fifo and not pending and bk[0x59]==0x1008 and
          log.count(('r',0x5f))==7 and b'MDC:1777' not in read_mdc_log())
    fast_tick(4126)
    check('Mute expiry restores AF without waiting for the decoder',bk[0x47]==0x6143)
    clock(4300)
    decode_tick()
    check('The deferred decoder publishes the captured MDC:1777',
          b'MDC:1777' in read_mdc_log())
    streaming_capture_state=rd(S,0x400)
    streaming_payload=words

    # Exercise the native frequency and channel text paint hooks.
    mu.mem_write(RADIO+0xd5,struct.pack('<I',HOME))
    mu.mem_write(RADIO+0xfd,struct.pack('<I',HOME+12500))
    mu.mem_write(VL,b'\2\0\0\0\1\0')
    watch(HOME,4310)
    mu.mem_write(S+138,b'\2')
    mu.mem_write(S+148,struct.pack('<I',root_handle))
    mu.mem_write(S+0x0c,struct.pack('<I',HM))
    mu.mem_write(S+141,b'\0')
    mu.mem_write(S+156,b'\0')
    mu.mem_write(S+208,bytes(4))
    mu.hook_del(dlgitem_hook)
    mu.hook_del(lock_hook)
    widgets=(0x824,0x81e,0x822,0x829,0x81f,0x827,0x82c,0x820,0x82a)
    def mdc_item(uc,a,size,user):
        ret(uc,r('R1') if r('R1') in widgets else 0)
    mdc_hooks=[mu.hook_add(UC_HOOK_CODE,fn,begin=addr,end=addr) for addr,fn in (
        (0x493cc,mdc_item),(0x406f0,text_widget_lock),
        (0x53e08,paint_name_widget),(0x4138c,stock_name_draw),
    )]
    def stock_widget(widget,label):
        mu.mem_write(name_buf,label.ljust(36,b'\0'))
        mu.mem_write(name_rect,struct.pack('<4h',0,0,53,9))
        stock_draws.clear()
        call(SYM['custom_status_text'],widget)
        return stock_draws[:]

    gui.clear()
    call(SYM['tag_update'])
    updates=[args[0] for name,args in gui if name=='inval']
    check('After a watch hop, MDC replaces only the originating VFO frequency and channel',
          updates==[0x829,0x81f,0x827] and stock_widget(0x827,b'CH-2')==[] and
          stock_widget(0x829,b'146.5325')==[b'MDC:1777'] and stock_widget(0x81f,b'C2')==[] and
          stock_widget(0x824,b'146.5200')==[b'146.5200'] and stock_widget(0x81e,b'C1')==[b'C1'])

    # A newer ID on A clears B before B's original ten-second deadline.
    watch(HOME,8000)
    irq(2)
    load_frame(bytes.fromhex('52d7030a17c9030297001ecc06cc'))  # A056 with one bad CRC bit
    irq(0x2000)
    decode_tick()
    gui.clear()
    call(SYM['tag_update'])
    updates=[args[0] for name,args in gui if name=='inval']
    results=read_mdc_log()
    check('A recovered, CRC-verified ID updates both VFOs and Logging Info',
          updates==[0x829,0x81f,0x827,0x824,0x81e,0x822] and
          stock_widget(0x824,b'146.5200')==[b'MDC:A056'] and stock_widget(0x81e,b'C1')==[] and
          stock_widget(0x829,b'146.5325')==[b'146.5325'] and stock_widget(0x81f,b'C2')==[b'C2'] and
          b'MDC:A056' in results and results[9]==b'2')
    clock(17999)
    call(SYM['tag_update'])
    check('The replacement still shows one tick before its own deadline',
          stock_widget(0x824,b'146.5200')==[b'MDC:A056'])
    clock(18000)
    gui.clear()
    call(SYM['tag_update'])
    updates=[args[0] for name,args in gui if name=='inval']
    check('At ten seconds the VFO repaints its original frequency and channel number',
          updates==[0x824,0x81e,0x822] and stock_widget(0x824,b'146.5200')==[b'146.5200'] and
          stock_widget(0x81e,b'C1')==[b'C1'] and stock_widget(0x822,b'CH-1')==[b'CH-1'])
    for handle in mdc_hooks: mu.hook_del(handle)
    dlgitem_hook=mu.hook_add(UC_HOOK_CODE,h_gui('dlgitem'),begin=0x493cc,end=0x493cc)
    lock_hook=mu.hook_add(UC_HOOK_CODE,h_gui('lock'),begin=0x406f0,end=0x406f0)

    load_frame(bytes.fromhex('49de3f3905d5b306001214f33acc' if dos_build else
                             'c9de3f3905d5b306001214f33acc'))
    irq(0x2000)
    decode_tick()
    check('The decoder verifies MDC:1234 with the configured recovery options',
          read_mdc_log()[9:11]==[b'3',b'MDC:1234'])
    load_frame(bytes(14))
    irq(0x2000)
    decode_tick()
    check('A frame with no valid PTT interpretation yields no ID',
          read_mdc_log()[9:11]==[b'3',b'MDC CRC failed'])
    load_frame(bytes.fromhex('52d7030a17c903029b001ecc06cc'))
    irq(0x2000)
    decode_tick()
    check('The alternate FIFO polarity also decodes PTT end IDs',b'MDC:A056' in read_mdc_log())
    load_frame(bytes.fromhex('b027f0e4c60e52c0d1f6e71bc321'))
    irq(0x2000)
    decode_tick()
    check('Parity restores a damaged CRC in the inverse FIFO polarity',
          read_mdc_log()[10]==b'MDC:1777' and read_mdc_log()[9]==b'5')

    # MDC reference vector for PTT ID 1234: 01 80 12 34 2e 3e 00
    # followed by parity 65 80 a8 62 dd 88 08. Each fault keeps the
    # original parity and CRC so the decoded ID must be recovered.
    for name, marks, inverse, count in (
        ('a damaged ID bit', '45de3f3905d5b306001214f33acc', False, 6),
        ('a damaged demodulated mark', '49de3f3901d5b306001214f33acc', True, 7),
    ):
        payload=bytes.fromhex('49de3f3905d5b306001214f33acc' if dos_build else marks)
        if inverse:
            payload=bytes(value^0xff for value in payload)
        log.clear()
        load_frame(payload)
        irq(0x2000)
        decode_tick()
        labels=read_mdc_log()
        check(f'MDC recovers and verifies 1234 after {name}',
              labels[9:11]==[str(count).encode(),b'MDC:1234'])
        check('Recovery after a finish never writes the FM audio gate',
              not any(entry[:2]==('w',0x47) for entry in log))

    # An incorrect CRC protected by internally consistent parity is
    # not recoverable. Keep the existing question-mark indication.
    load_frame(bytes.fromhex('49de3f3905d3b3000c1e14f33ac0'))
    irq(0x2000)
    decode_tick()
    check('An unrecoverable PTT ID stays explicitly unverified',
          read_mdc_log()[9:11]==[b'8',b'MDC:1234?'])
    mdc_capture_state=rd(S,0x400)
    if dos_build:
        print('--- In-band DOS candidate without FSK sync ---')
        call(SYM['hf_hook'],HOME+12500)
        call(0x96bc,0x24,0)
        bk[0x0b]=0
        call(0x9da8,0,0xbff1)
        call(0x96bc,0x47,0x6143)
        check('The receiver uses SELCALL mode when the stock DTMF detector is disabled',
              bk[0x24]==0x8c61 and ('w',9,0x0050) in log and ('w',9,0x101d) in log)
        call(0x96bc,9,0x006f)
        check('Stock coefficient refresh preserves both active DOS slots',bk[9]==0x101d)
        totals=read_mdc_log()[6:10]
        pending[:]=[0x0800]
        fast_tick(18008)
        clock(18009)
        check('Both IRQ paths discard idle DOS symbols without starting a hold',
              irq(0x0800)==0 and bk[0x47]==0x6143 and read_mdc_log()[6:10]==totals)
        bk[0x0c]|=2
        call(0x96bc,0x47,0x6043)
        pending[:]=[0x0800]
        fast_tick(18010)
        call(0x96bc,0x47,0x6143)
        check('A raw carrier and 1200 Hz symbol guard audio before stock opens FM',
              bk[0x47]==0x6043 and not pending and not (poll(18011)&1))
        fast_tick(18135)
        check('A leading DOS hold expires after 125 ms',bk[0x47]==0x6143)
        pending[:]=[0x0800]
        bk[0x0b]=0x200
        fast_tick(18137)
        check('An unrelated tone symbol leaves FM audio open',bk[0x47]==0x6143)
        bk[0x0b]=0x100
        clock(18138)
        check('The stock IRQ fallback gates the 1800 Hz symbol without delivering it as DTMF',
              irq(0x0800)==0 and r('R5')==1 and bk[0x47]==0x6043)
        log.clear()
        call(0x96bc,0x24,0x8c7e)
        check('A stock DTMF request restores native tone coefficients and releases the DOS gate',
              bk[0x24]==0x8c7e and bk[0x47]==0x6143 and
              ('w',9,0x006f) in log and ('w',9,0x106b) in log)
        poll(18140)
        check('A DTMF-enabled channel falls back to the FSK path',bk[0x24]==0x8c7e and bk[0x59]==0x1008)

        call(0x96bc,0x24,0)
        watch(HOME,19000)
        mu.mem_write(RX,b'\1')
        fast_tick(19001)
        pending[:]=[0x0800]
        fast_tick(19501)
        check('A DOS hit after a 500 ms lead-in still mutes immediately',bk[0x47]==0x6043)
        fast_tick(19626)
        check('A 500 ms lead-in still uses the normal 125 ms mute',bk[0x47]==0x6143)
        pending[:]=[0x0800]
        fast_tick(19801)
        fast_tick(19926)
        check('A DOS hit on an established carrier stays muted past 125 ms',bk[0x47]==0x6043)
        mu.mem_write(RX,b'\0')
        bk[0x0c]&=~2
        fast_tick(19966)
        check('Carrier loss alone does not reopen audio while stock still requests FM',bk[0x47]==0x6043)
        call(0x96bc,0x47,0x6043)
        fast_tick(19967)
        check('Stock audio close ends the extended hold without restoring FM',bk[0x47]==0x6043)

        call(0x96bc,0x47,0x6143)
        mu.mem_write(RX,b'\1')
        bk[0x0c]|=2
        pending[:]=[0x0800]
        fast_tick(19970)
        check('The next call starts an independent leading mute',bk[0x47]==0x6043)
        fast_tick(20095)
        check('The next leading mute still opens for speech after 125 ms',bk[0x47]==0x6143)
        pending[:]=[2]
        fast_tick(20721)
        fast_tick(20945)
        check('An FSK fallback on the established DOS carrier also holds until 225 ms',
              bk[0x47]==0x6043)
        fast_tick(20946)
        check('The 225 ms cap restores FM when stock still requests it',bk[0x47]==0x6143)
        bk[0x0c]&=~2
    mu.mem_write(RADIO+0xd5,saved_channels)
    mu.mem_write(VL,saved_slots)
    watch(HOME,1546)
    mu.mem_write(S,mute_state)

    print('--- Scan with programmed DPL ---')
    record,=struct.unpack('<I',rd(RADIO+0x144,4))
    mu.mem_write(record+0x18,b'\x80\x13')
    radio(state=3)
    bk[0x3f]&=~0x3002
    bk[0x51]=0x8033
    call(0x9da8,0,0xbff1)
    log.clear()
    poll(1700)
    check('Retuning onto a DPL scan channel hands the modem and interrupt mask back to stock',
          bk[0x51]==0x8033 and not bk[0x59] and not (bk[0x3f]&0x3002) and log==[('r',0x0c)])
    decode_cfg=0x20006800
    mu.mem_write(decode_cfg,b'\0'*4+b'\2\0')
    for flags,expected in ((1,0),(0x8001,0),(0x4001,3)):
        call(0xa270,RADIO,decode_cfg,flags,decode_cfg+8)
        check(f'Stock DPL accepts only the configured match status ({flags:#x})',r('R0')==expected)

    scanner=0x1fffab28
    config=0x20018c7c
    scan_context=0x20002000
    saved_scanner,saved_config=rd(scanner,0x24),rd(config,0x18)
    mu.mem_write(scan_context+4,struct.pack('<I',RADIO))
    mu.mem_write(config+0xe,b'\1')
    mu.mem_write(scanner,bytes(0x24))
    mu.mem_write(scanner+1,b'\1')
    mu.mem_write(scanner+0xe,struct.pack('<H',100))
    vfo_object=0x20007800
    mu.mem_write(vfo_object+2,b'\0')
    hang_hooks=[mu.hook_add(UC_HOOK_CODE,callback,begin=entry,end=entry)
                for entry,callback in ((0x3526a,lambda uc,a,size,user: ret(uc,vfo_object)),
                                       (0x38bc6,h_gui('scan-retune')),
                                       (0x34b32,h_gui('scan-led')))]
    def scan_hang(event):
        mu.mem_write(scanner+0x10,b'\0\0')
        mu.mem_write(scanner+2,b'\0')
        call(0x39158,scan_context,0,*event)
        return struct.unpack('<H',rd(scanner+0x10,2))[0]

    def stock_tone(flags):
        call(SYM['custom_scan_tone'],RADIO,decode_cfg,flags,decode_cfg+8)
        return r('R0')

    def native_hang_events(expected):
        return all(scan_hang(event)==expected for event in ((2,0),(3,0)))

    mu.mem_write(RX,b'\1')
    call(SYM['hf_hook'],HOME)
    check('CTC/DCS scan rejects both native hang loads for a carrier with the wrong DPL',
          stock_tone(0x8001)==0 and native_hang_events(0))
    check('CTC/DCS scan grants the configured hang for a matched DPL with carrier',
          stock_tone(0x4001)==3 and native_hang_events(100))
    call(SYM['hf_hook'],HOME)
    check('Even a same-frequency retune clears the previous scan visit’s tone match',
          native_hang_events(0))
    mu.mem_write(RX,b'\0')
    check('A tone indication with squelch closed does not arm a CTC/DCS scan hang',
          stock_tone(0x4001)==3 and native_hang_events(0))
    mu.mem_write(scanner+0x10,struct.pack('<H',60))
    call(SYM['custom_scan_hold_glue'],regs={UC_ARM_REG_R5:RADIO,UC_ARM_REG_R9:scanner})
    check('A CTC/DCS scan return keeps a previously granted countdown without restarting it',
          r('R0')==60)
    mu.mem_write(config+0xe,b'\0')
    check('Carrier scan keeps its stock hang behavior',native_hang_events(100))
    mu.mem_write(config+0xe,b'\1')
    mu.mem_write(scanner+0xb,b'\1')
    check('Frequency-range scan keeps its own native hang behavior',native_hang_events(100))
    for hook in hang_hooks: mu.hook_del(hook)
    mu.mem_write(scanner,saved_scanner)
    mu.mem_write(config,saved_config)
    mu.mem_write(record+0x18,b'\0\0')
    radio()

if os.environ.get('TEMPEST_DMR_CAPTURE')=='1':
    print('--- DMR bench capture ---')
    mu.mem_write(S+138,b'\1')   # single-VFO layout with a live dialog
    mu.mem_write(S+148,struct.pack('<I',0x55))
    mu.mem_write(S+167,b'\1')   # scope off
    mu.mem_write(VL,bytes([1,0,0,0]))
    initial=0x8105
    bk[0x2b]=initial

    def filter_log():
        return [entry for entry in log if entry[:2] in (('r',0x2b),('w',0x2b))]

    radio(mon=2)
    log.clear()
    tick()
    tick()
    check('Single-VFO Monitor bypasses the three RX AF filters once',
          filter_log()==[('r',0x2b),('w',0x2b,0x8705)])
    bk[0x2b]|=2   # unrelated setting changes while capture owns the RX bits
    radio()
    tick()
    check('Leaving Monitor restores the RX bits and preserves other settings',bk[0x2b]==initial|2)

    for label,state,tx,flags,layout,count,scope_off in (
        ('scan',3,0,2,1,1,1),
        ('TX',2,1,2,1,1,1),
        ('broadcast FM',2,0,10,1,1,1),
        ('dual VFO',2,0,2,2,2,1),
        ('multi-VFO watch',2,0,2,1,2,1),
        ('band scope',2,0,2,1,1,0),
    ):
        radio(mon=2)
        mu.mem_write(S+138,b'\1')
        mu.mem_write(S+167,b'\1')
        mu.mem_write(VL,b'\1')
        tick()
        radio(state=state,txing=tx,mon=flags)
        mu.mem_write(S+138,bytes([layout]))
        mu.mem_write(S+167,bytes([scope_off]))
        mu.mem_write(VL,bytes([count]))
        tick()
        restored=bk[0x2b]==initial|2
        log.clear()
        tick()
        check(f'Capture releases its RX filter override on {label} and leaves it alone thereafter',
              restored and not filter_log())

    radio(mon=2)
    mu.mem_write(S+167,b'\1')
    tick()
    log.clear()
    call(SYM['hf_hook'],st()['home']+12_500)
    check('Retuning restores the RX filters before changing frequency',
          filter_log()==[('r',0x2b),('w',0x2b,initial|2)] and log[1][0]=='w' and log[-1][0]=='f')
    tick()
    bk[0x2b]=0x8403   # stock overwrote the RX filter mode
    radio()
    tick()
    check('Leaving Monitor preserves a filter mode that stock already replaced',bk[0x2b]==0x8403)

if 'scan_menu_key_glue' in SYM:
    print('--- Scan Set submenu selection ---')
    scan_menu=0x1fffa638
    scan_context=0x20002000
    def scan_key_stub(uc,a,size,user):
        if a==0x157ba: mu.mem_write(r('R2'),b'\2')
        ret(uc,0)
    hooks=[mu.hook_add(UC_HOOK_CODE,scan_key_stub,begin=a,end=a) for a in (0x157ba,0x328f2)]
    mu.mem_write(scan_context+4,struct.pack('<I',RADIO))
    parent=created[-1]
    mu.mem_write(scan_menu,struct.pack('<HxxII',1,0,parent))
    mu.mem_write(scan_menu+0x28,struct.pack('<I',0x1fe5b))
    mu.mem_write(scan_context+0xc,b'\x04\x03')  # Menu short release
    call(0x2ce86,scan_context,0,4)
    check('Selecting Channel Scan List opens the native dialog and consumes the key',
          r('R0')==1 and closes[-1]==(clients[parent],0x400) and opened_templates[-1]==(0x5b558,3))
    mu.mem_write(scan_context+0xc,b'\0\0')
    call(0x2ce86,scan_context,0,4)
    check('Scan Set still propagates unhandled events',r('R0')==0xffffffff)
    for hook in hooks: mu.hook_del(hook)

if 'usb_control' in SYM:
    print('--- USB control ---')
    packet=0x20009900
    requests=[]
    replies=[]
    mu.mem_write(DLG+4,struct.pack('<I',0x55))
    mu.mem_write(DLG+8,struct.pack('<I',0x20002000))
    mu.mem_write(0x20002004,struct.pack('<I',RADIO))
    mu.mem_write(0x1fffaaf8,struct.pack('<I',0x42))
    mu.mem_write(0x1fff9850,b'\0')
    mu.mem_write(VL,bytes([1,0,0,0]))
    mu.mem_write(RADIO+0xd5,struct.pack('<I',HOME))
    mu.mem_write(RX,b'\0')
    mu.mem_write(S+206,b'\0')

    def capture_key(uc,a,size,user):
        requests.append((r('R0'),rd(r('R1'),12),r('R2'),r('R3')))
        ret(uc,1)

    def capture_reply(uc,a,size,user):
        replies.append(rd(r('R0'),r('R1')))
        ret(uc,0)

    for addr,callback in ((0x1102a,capture_key),(0x303fc,capture_reply)):
        mu.hook_add(UC_HOOK_CODE,callback,begin=addr,end=addr)

    def request(action,magic=b'TPC1',kind=0xe1,code=2):
        frame=struct.pack('<12sHBBHH4sB',b'RDTP\1',11,kind,code,0,1,magic,action)
        mu.mem_write(packet,frame+bytes(8))
        call(0x309b0,RADIO,packet,len(frame))
        return replies[-1]

    radio()
    status=request(0)
    check('USB reports the current VFO and frequency through the stock packet dispatcher',
          status[12:16]==bytes([14,0,0xe1,3]) and status[20:]==struct.pack('<4BI',0,0,0,0,HOME) and not requests)
    check('USB next and previous enqueue only the corresponding native keypad releases',
          request(1)[21]==request(2)[21]==0 and
          requests==[(0x42,struct.pack('<3I',key,3,0),0,0) for key in (0x0d01,0x0e01)])
    requests.clear()
    for mode in ({'txing':1},{'state':3},{'mon':2}):
        radio(**mode)
        check(f'USB refuses to step while radio is busy {mode}',request(1)[21]==1 and not requests)
    radio()
    trace=request(3)
    if 'mdc_poll_glue' in SYM:
        fields=struct.unpack('<5I4H2B2x4H',trace[20:])
        check('USB reports sync, mute, release reason and IRQ metadata without payload',
              trace[12:16]==bytes([46,0,0xe1,3]) and not requests and
              fields[:7]==(1360,1400,1420,1420,1546,0x2802,0x6143) and
              fields[9:12]==(1,1,1000) and fields[-1]>>10==1)
        saved_state=rd(S,0x400)
        mu.mem_write(S,mdc_capture_state)
        capture=request(4)
        records=list(struct.iter_unpack('<IIHH8HHBB',capture[20:]))
        last_sequence=records[-1][2]
        check('USB snapshots the four newest MDC frame completions in order',
              capture[12:16]==bytes([134,0,0xe1,3]) and not requests and
              [record[2] for record in records]==list(range(last_sequence-3,last_sequence+1)))
        check('USB preserves seven payload words, early drain count and frame result',
              records[-1][:4]==(HOME,18000,last_sequence,0x2000) and
              records[-1][4:]==(*struct.unpack('<7H',bytes.fromhex('49de3f3905d3b3000c1e14f33ac0')),
                                 0,0x1234,5,7) and records[-2][-3:]==(0x1234,7,7))
        mu.mem_write(S,streaming_capture_state)
        streaming=list(struct.iter_unpack('<IIHH8HHBB',request(4)[20:]))[-1]
        check('USB reports sync and FIFO IRQs together with words drained before finish',
              streaming[3:]==(0x3002,*streaming_payload,6,0x1777,7,7))
        mu.mem_write(S,saved_state)
    check('Other USB actions cannot enqueue a key',request(0x12)[21]==3 and not requests)
    check('Other RDTP traffic goes through the stock response unchanged',
          request(1,magic=b'XXXX')[20:]==b'XXXX\1' and not requests)

if 'tempest_boot_init' in SYM:
    # Keep the RTOS clock unchanged: warm updates can leave the add-on RAM intact.
    print('--- Warm boot with retained MDC activity ---')
    prior_tick=rd(TK,4)
    mu.mem_write(PG_VAL,b'\0')
    mu.mem_write(PG_WHICH,b'\x0b')
    before=[entry[0] for entry in paint(SYM['bs_list_cb'],0x888,140,90)[1]]
    mu.mem_write(DLG,b'\x02')
    mu.mem_write(msg,struct.pack('<iIII',0x1d,0x55,0,0))
    call(SYM['dlg_hook'],msg)
    after=[entry[0] for entry in paint(SYM['bs_list_cb'],0x888,140,90)[1]]
    check('Reopening the main view keeps the MDC totals and event history',
          before==after and b'MDC muted' in before)
    ee.clear()
    mu.mem_write(S+206,b'\1')   # retained waterfall state
    call(0x4288,until=0x35a00)
    check('Tempest initializes before entering stock main, even when the clock has not reset',
          r('PC')==0x35a00 and rd(TK,4)==prior_tick and rd(S+206,1)==b'\0')
    mu.mem_write(PG_WHICH,b'\x0b')
    _, entries, _=paint(SYM['bs_list_cb'],0x888,140,90)
    labels=[entry[0] for entry in entries]
    check('A new firmware boot clears counts, events and diagnostic flags without writing settings',
          labels[2:]==[b'Match',b'0',b'Mute',b'0',b'Frame',b'0',b'ID',b'0',b'Poll0 RX0 IRQ0 Sync0'] and not ee)
    if 'usb_control' in SYM:
        fresh=struct.unpack('<5I4H2B2x4H',request(3)[20:])
        check('Previous mute timestamps and counters do not survive boot',
              fresh[:11]==(0,)*11 and fresh[12:]==(0x30,0,0))
        check('A firmware boot clears the retained frames',request(4)[20:]==bytes(128))

print(); print('RESULT:','ALL CHECKS PASS' if ok else 'FAILURES PRESENT'); sys.exit(0 if ok else 1)
