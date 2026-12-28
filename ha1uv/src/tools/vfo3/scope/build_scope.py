# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Tempitor. Part of Tempest, see LICENSE and NOTICE at the repository root.
"""Add an S-meter and a band-scope strip to the HA1UV main screen.

usage: build_scope.py IN.bin OUT.bin [--step 6250] [--half 18] [--dwell-us 1500]
                      [--hop-ticks 1] [--pts-per-hop 1] [--redraw-ticks 5]
                      [--cal-db 0] [--floor -130] [--top -70] [--quiet-ticks 3]
                      [--watch-view 1] [--recentre-ticks 25]
                      [--cave cave.bin]
  IN must be HA1UV_V1.01.14.002_MON_TAFR.bin (monitor + TA/FR fixes); both are kept.
  The add-on code (scope.c + glue.S, compiled for 0x73364) is appended after the
  image end; cave.bin is the compiled blob, its first 56 bytes are the settings.

Patch sites
  0x101e6  radio tick, odd ticks (polls run on even ticks): b.w tick_glue -> scope_tick()
  0x0ad52  RX setup bl bk_setfreq -> bl hf_hook (remembers the home frequency)
  0x0b3f8  same for the other RX retune path
  0x14aec  main-screen dialog callback pointer -> dlg_hook (creates the strip windows)
  0x38840  standby RX info card -> popup_hook (skipped while the strip is shown)
  0x38a4c  same for the 5 s card after RX ends
  version  Radio Information suffix gains 'P13' (V1.1.14.002QRP13)
"""
import sys,hashlib,struct,argparse,os,keystone
ap=argparse.ArgumentParser()
ap.add_argument('src'); ap.add_argument('dst')
ap.add_argument('--cave',default=os.path.join(os.path.dirname(os.path.abspath(__file__)),'scope_cave.bin'))
for n,dv in (('step',6250),('half',18),('dwell-us',2500),('hop-ticks',1),('pts-per-hop',3),
             ('redraw-ticks',5),('cal-db',0),('floor',-130),('top',-70),('quiet-ticks',3),('watch-view',1),('recentre-ticks',25),('dw-pts',3),('dw-quiet',1),('toggle-key',1),('scope-on',2),('even-hops',1),('meter-gap',2),('meter-every',2),('lock-margin',10),('tone-decode',1),('tone-diag',0),
             ('bw-detect',0),('bw-diag',2),('bw-src',0),('bw-scale-n',10),('bw-scale-w',10),('bw-thresh',35),('bw-min',200),('bw-skip',4)):   # D031: bw-diag 1 = raw peaks, D032: 2 = live averages (6F/65/63)
    ap.add_argument('--'+n,type=int,default=dv)
a=ap.parse_args()
MON_TAFR='6f4202142afabb6a678dc83337dce5ee52f2eeb6625480f2da86376533ce948d'   # HA1UV MON_TAFR
BASE=0x4000; CAVE=0x73364
d=bytearray(open(a.src,'rb').read())
assert hashlib.sha256(d).hexdigest()==MON_TAFR,'input must be HA1UV_V1.01.14.002_MON_TAFR.bin'
assert BASE+len(d)==CAVE
cave=bytearray(open(a.cave,'rb').read())
assert struct.unpack_from('<I',cave,0)[0]==0x31504353,'cave.bin settings header missing'
assert 1<=a.half<=24 and a.step>=1000 and a.half*a.step<=500000
assert 200<=a.dwell_us<=20000 and 1<=a.pts_per_hop<=8 and a.hop_ticks>=1 and a.redraw_ticks>=1
assert a.top>a.floor and 1<=a.dw_pts<=8 and 0<=a.toggle_key<=0x10 and a.scope_on in (0,1,2)
struct.pack_into('<IIIIIIIIiiiIIIIIIIIIIiIIIIIIIIII',cave,0,0x31504353,1,a.step,a.half,a.dwell_us,a.hop_ticks,
                 a.pts_per_hop,a.redraw_ticks,a.cal_db,a.floor,a.top,a.quiet_ticks,a.watch_view,a.recentre_ticks,a.dw_pts,a.dw_quiet,a.toggle_key,a.scope_on,a.even_hops,a.meter_gap,a.meter_every,a.lock_margin,a.tone_decode,a.tone_diag,
                 a.bw_detect,a.bw_diag,a.bw_src,a.bw_scale_n,a.bw_scale_w,a.bw_thresh,a.bw_min,a.bw_skip)
# symbol addresses inside the cave (fixed by the link map, checked here)
SYM={k:int(v,16) for k,v in (l.split() for l in open(os.path.splitext(a.cave)[0]+'.sym'))}
assert SYM['CFG']==CAVE
ks=keystone.Ks(keystone.KS_ARCH_ARM,keystone.KS_MODE_THUMB)
def asm(s,addr): return bytes(ks.asm(s,addr)[0])
def put(addr,old,new):
    o=addr-BASE; assert d[o:o+len(old)]==bytes(old),(hex(addr),d[o:o+len(old)].hex())
    assert len(old)==len(new); d[o:o+len(new)]=new
put(0x101e6,bytes.fromhex('c00704d1'),asm(f'b.w #{SYM["tick_glue"]}',0x101e6))
put(0x0ad52,asm('bl #0x9fda',0xad52),asm(f'bl #{SYM["hf_hook"]}',0xad52))
put(0x0b3f8,asm('bl #0x9fda',0xb3f8),asm(f'bl #{SYM["hf_hook"]}',0xb3f8))
put(0x38840,asm('bl #0x2b670',0x38840),asm(f'bl #{SYM["popup_hook"]}',0x38840))
put(0x38a4c,asm('bl #0x2b670',0x38a4c),asm(f'bl #{SYM["popup_hook"]}',0x38a4c))
put(0x3b862,bytes.fromhex('7cb50646'),asm(f'b.w #{SYM["key_glue"]}',0x3b862))
put(0x0fdb8,bytes.fromhex('06462046'),asm(f'b.w #{SYM["mon_poll_glue"]}',0xfdb8))
put(0x1001e,bytes.fromhex('a8794007'),asm(f'b.w #{SYM["mon_dtmf_glue"]}',0x1001e))
put(0x0fc88,bytes.fromhex('3079b8b1'),asm(f'b.w #{SYM["mon_tone_glue"]}',0xfc88))
put(0x16e10,asm('bl #0x3141c',0x16e10),asm(f'bl #{SYM["vfo_name"]}',0x16e10))   # P003: VFO rows named VFO-A/B/C
put(0x40c80,bytes.fromhex('2de9f843'),asm(f'b.w #{SYM["dlgc_glue"]}',0x40c80))   # D044: every dialog template passes sk_tpl (soft-key bar hidden)
put(0x5a454+2*28+12,struct.pack('<hhh',0,160,94),struct.pack('<hhh',16,160,78))   # D047: 1-VFO card (0x85b) starts below the S-meter row (rel y16), like 2/3 VFOs
put(0x39ab8,asm('bl #0x2b670',0x39ab8),asm(f'bl #{SYM["popup_hook"]}',0x39ab8))   # stock TX card
# receiving panel green: re-apply after the stock panel fill / background repaint
put(0x14860,asm('bl #0x19148',0x14860),asm(f'bl #{SYM["fill_hook"]}',0x14860))
put(0x1930e,asm('bl #0x19148',0x1930e),asm(f'bl #{SYM["fill_hook"]}',0x1930e))
put(0x192fe,asm('bl #0x1925c',0x192fe),asm(f'bl #{SYM["bg_hook"]}',0x192fe))
# Radio Setting: Band Scope and Theme.
rs_count = 16
put(0x15920,asm('ldr.w r8, [pc, #0x240]',0x15920),asm(f'b.w #{SYM["rs_fill_glue"]}',0x15920))
put(0x15944,asm('cmp r4, #0xe',0x15944),asm(f'cmp r4, #{rs_count}',0x15944))
put(0x159ea,asm('add.w r8, r5, #0x44',0x159ea),asm(f'b.w #{SYM["rs_key_glue"]}',0x159ea))
put(0x159f8,asm('mov.w ip, #0xe',0x159f8),asm(f'mov.w ip, #{rs_count}',0x159f8))
put(0x15a84,asm('cmp r7, #0xe',0x15a84),asm(f'cmp r7, #{rs_count}',0x15a84))
put(0x15aa2,asm('cmp r7, #0xe',0x15aa2),asm(f'cmp r7, #{rs_count}',0x15aa2))
# The Custom build swaps bitmaps at the three stock text renderer call sites.
if 'custom_font_glue' in SYM:
    for addr in (0x401ba, 0x401f0, 0x402fc):
        put(addr, asm('bl #0x45744', addr), asm(f'bl #{SYM["custom_font_glue"]}', addr))
if 'custom_typeface_glue' in SYM:
    put(0x42be0, asm('push {r4, r5, r6, lr}; mov r4, r0', 0x42be0),
        asm(f'b.w #{SYM["custom_typeface_glue"]}', 0x42be0))
if 'tempest_boot_init' in SYM:
    # Clear retained Tempest RAM at the handoff from stock startup to main.
    put(0x4288, bytes.fromhex('00480047015a0300'),
        asm(f'bl #{SYM["tempest_boot_init"]}; b.w #0x35a00', 0x4288))
if 'mdc_poll_glue' in SYM:
    # Wrap the RX status/interrupt reads and preserve stock AF writes during packet mute.
    put(0x96bc, bytes.fromhex('2de9f041'), asm(f'b.w #{SYM["mdc_bk_write_glue"]}', 0x96bc))
    put(0x9716, asm('push {r4, r5, r6, lr}; mov r5, r0', 0x9716),
        asm(f'b.w #{SYM["mdc_bk_read_glue"]}', 0x9716))
    put(0x9da8, bytes.fromhex('302087e4'), asm(f'b.w #{SYM["mdc_rx_start"]}', 0x9da8))
    # The sleep and wake tails write REG_37, which controls the DSP clock.
    for addr in (0xb0ae, 0xb0c8):
        put(addr, asm('b.w #0x96bc', addr), asm(f'b.w #{SYM["mdc_rx_power"]}', addr))
    for addr, hook in ((0xa976, 'mdc_poll_glue'), (0xa9fe, 'mdc_irq_glue'),
                       (0xaa1e, 'mdc_dtmf_status')):
        put(addr, asm('bl #0x9716', addr), asm(f'bl #{SYM[hook]}', addr))
    # The read hook acknowledges the interrupt exactly once.
    put(0xaa08, asm('bl #0x96bc', 0xaa08), asm('nop.w', 0xaa08))
if 'scan_flush_lcd' in SYM:
    put(0xf1b0, asm('bl #0xceb2', 0xf1b0), asm(f'bl #{SYM["scan_flush_lcd"]}', 0xf1b0))
if 'lcars_main_menu' in SYM:
    put(0x1571c, struct.pack('<I', 0x1530d), struct.pack('<I', SYM['lcars_main_menu']|1))
if 'lcars_tx_denied_open' in SYM:
    # Both stock TX-denial paths use the same timed toast.
    for addr in (0x371b6, 0x3a4c2):
        put(addr, asm('bl #0x1af36', addr), asm(f'bl #{SYM["lcars_tx_denied_open"]}', addr))
    put(0x1b01c, struct.pack('<I', 0x1adf1), struct.pack('<I', SYM['lcars_toast_cb']|1))
if 'usb_control' in SYM:
    put(0x30a38, asm('bl #0x303fc', 0x30a38), asm(f'bl #{SYM["usb_control"]}', 0x30a38))
if 'lcars_keypress' in SYM:
    # Case 14 is the stock keypad sound and has already passed the Key Beep
    # setting check. The other calls to the note scheduler remain stock.
    put(0x350b0, asm('bl #0xf91c', 0x350b0), asm(f'bl #{SYM["lcars_keypress"]}', 0x350b0))
    put(0xcb2e, asm('bl #0xc78a', 0xcb2e), asm(f'bl #{SYM["lcars_pwm_start"]}', 0xcb2e))
    put(0xc75a, bytes.fromhex('6088964a'), asm(f'b.w #{SYM["lcars_pwm_glue"]}', 0xc75a))
if 'custom_systick_glue' in SYM:
    for addr in (0x34aa6, 0x34ac4, 0x34af0, 0x34afe):
        put(addr, asm('bl #0x34a7c', addr), asm(f'bl #{SYM["custom_scan_pa9"]}', addr))
    put(0x34b1c, bytes.fromhex('68686178'), asm(f'b.w #{SYM["custom_scan_status_glue"]}', 0x34b1c))
    put(0x2ce94, asm('bl #0x2ceac', 0x2ce94), asm(f'bl #{SYM["scan_menu_key_glue"]}', 0x2ce94))
    for addr, stock, hook in ((0x3cc66, 0x1af36, 'lcars_shutdown_open'),
                              (0x3ccfe, 0x1afda, 'lcars_shutdown_close')):
        put(addr, asm(f'bl #{stock}', addr), asm(f'bl #{SYM[hook]}', addr))
    put(0x3966e, bytes.fromhex('0d22b1fbf2f0'),
        asm(f'bl #{SYM["custom_scan_interval_glue"]}; nop', 0x3966e))
    # Observe stock tone acceptance and qualify both native channel-scan hang loads.
    put(0xaa9a, asm('bl #0xa270', 0xaa9a), asm(f'bl #{SYM["custom_scan_tone"]}', 0xaa9a))
    for addr in (0x39272, 0x392ea):
        put(addr, asm('ldrh.w r0, [r9, #0xe]', addr),
            asm(f'bl #{SYM["custom_scan_hold_glue"]}', addr))
    put(0x1c1d0, struct.pack('<I', 0x1beab), struct.pack('<I', SYM['custom_status_cb']|1))
    put(0x1be6a, bytes.fromhex('617eb1fbf5f0'),  # stock load and division
        asm(f'bl #{SYM["battery_percent_glue"]}; nop', 0x1be6a))
    put(0x45208, asm('bl #0x52a24', 0x45208), asm(f'bl #{SYM["custom_status_button"]}', 0x45208))
    put(0x46a20, asm('bl #0x52b38', 0x46a20), asm(f'bl #{SYM["custom_listview_paint"]}', 0x46a20))
    put(0x44be6, asm('mov r0, r5; blx r4', 0x44be6), asm(f'bl #{SYM["custom_card_paint_glue"]}', 0x44be6))
    put(0x44f80, asm('bl #0x44f96', 0x44f80), asm(f'bl #{SYM["custom_header_resize"]}', 0x44f80))
    put(0x47856, asm('bl #0x441b4', 0x47856), asm(f'bl #{SYM["custom_radio_indicator_glue"]}', 0x47856))
    put(0x485ce, asm('b.w #0x53e08', 0x485ce), asm(f'b.w #{SYM["custom_status_text"]}', 0x485ce))
    put(0x53e78, asm('bl #0x4138c', 0x53e78), asm(f'bl #{SYM["custom_vfo_name_draw"]}', 0x53e78))
    put(0x67bdc, struct.pack('<I', 0x4e1c9), struct.pack('<I', SYM['custom_status_bitmap24']|1))
    put(0x403c, struct.pack('<I', 0x13e17), struct.pack('<I', SYM['custom_systick_glue']|1))
# D020: themes - bitmap palette entries are recoloured too (GUI palette -> index loop at 0x45c4c);
# the colour-API pointer 0x1fffafdc is redirected at run time by th_install() (scope.c)
put(0x45c50,asm('bl #0x45728',0x45c50),asm(f'bl #{SYM["th_pal"]}',0x45c50))
# D003: side keys as PTT by VFO view (side-key translator) + which VFO each PTT keys (PTT handler)
# D006: the lock check result (cbz r0 at 0x367a4) goes through lock_glue first, so a side key held as PTT
# is released even while the keypad is locked; lock_glue then continues in side_glue
put(0x367a4,bytes.fromhex('c0b199f80100'),asm(f'b.w #{SYM["lock_glue"]}; nop',0x367a4))
# D006: key dispatcher skips the translator in Key Lock Mode 2 and in Weather Alert: kd_glue still passes side-key PTT
put(0x36906,bytes.fromhex('022808d0'),asm(f'b.w #{SYM["kd_glue"]}',0x36906))
# D003: Radio Setting -> 5 Key Function: 4th item "Side Key PTT" (list fill, entry table, item count 3 -> 4)
put(0x1c518,asm('ldr.w r8, [pc, #0x23c]',0x1c518),asm(f'b.w #{SYM["kfm_fill_glue"]}',0x1c518))
put(0x1c53c,asm('cmp r4, #3',0x1c53c),asm('cmp r4, #6',0x1c53c))
put(0x1c5e0,asm('add.w r7, r4, #0x18',0x1c5e0),asm(f'b.w #{SYM["kfm_key_glue"]}',0x1c5e0))
put(0x1c5ee,asm('mov.w ip, #3',0x1c5ee),asm('mov.w ip, #6',0x1c5ee))
put(0x1c678,asm('cmp r7, #3',0x1c678),asm('cmp r7, #6',0x1c678))
put(0x1c696,asm('cmp r7, #3',0x1c696),asm('cmp r7, #6',0x1c696))
put(0x1c6c6,asm('cmp r1, #3',0x1c6c6),asm('cmp r1, #6',0x1c6c6))
put(0x1c6ce,asm('movs r1, #2',0x1c6ce),asm('movs r1, #5',0x1c6ce))
# D008: 3-VFO main screen is created through tpl3_create (32-px cards from a RAM copy while the scope is off)
put(0x1b572,asm('bl #0x40c80',0x1b572),asm(f'bl #{SYM["tpl3_create"]}',0x1b572))
# D011: same for the 2-VFO main screen (template 0x5a64c, n=31)
put(0x1b59e,asm('bl #0x40c80',0x1b59e),asm(f'bl #{SYM["tpl3_create"]}',0x1b59e))
# D024: PTT Delay - Mmi queue receive goes through pd_glue (holds back a PTT down for the set delay);
# Key Function menu gets a 5th item (counts 4 -> 5; D046: 6th item Soft Key Bar, counts 6, entry table now at 0x2001BAA0)
put(0x364c8,bytes.fromhex('0a2204a9'),asm(f'b.w #{SYM["pd_glue"]}',0x364c8))
# D025: PTT handler exit restores the selected VFO's zone list after TX on another VFO
put(0x38492,asm('bl #0x157ba',0x38492),asm(f'bl #{SYM["fm_post"]}',0x38492))   # D025: freq-mode TX set-up for the VFO that transmits
put(0x384a8,bytes.fromhex('384659e7'),asm(f'b.w #{SYM["ptt_exit_glue"]}',0x384a8))
put(0x383de,bytes.fromhex('0d2d0fd0'),asm(f'b.w #{SYM["ptt_glue"]}',0x383de))
# Key Function Select: Band Scope (function id 40) as row 12, Prog PTT row 13
put(0x1d31c,asm('ldr.w r8, [pc, #0x29c]',0x1d31c),asm(f'b.w #{SYM["kf_fill_glue"]}',0x1d31c))
put(0x1d3d0,bytes.fromhex('60780c21'),asm(f'b.w #{SYM["kf_open_glue"]}',0x1d3d0))
put(0x1d55c,bytes.fromhex('a0880d28'),asm(f'b.w #{SYM["kf_sel_glue"]}',0x1d55c))
# side/top key function -> key code: Band Scope toggles the scope
put(0x368d0,asm('bl #0x36680',0x368d0),asm(f'bl #{SYM["sk_map"]}',0x368d0))
put(0x14aec,struct.pack('<I',0x146e5),struct.pack('<I',SYM['dlg_hook']|1))
# D010: standby-screen keys go through wf_key (waterfall marker: Up/Down move it, Menu = Go)
put(0x14fe2,asm('bl #0x14bec',0x14fe2),asm(f'bl #{SYM["wf_key"]}',0x14fe2))
# D034: '#' display cycle ignored while the waterfall is shown (single-VFO page only)
put(0x16c28,bytes.fromhex('7cb50446'),asm(f'b.w #{SYM["hash_glue"]}',0x16c28))
# watch view: re-lay out the stock two-VFO dialog template (0x5a64c, 28-byte GUI_WIDGET_CREATE_INFO
# entries: cb, name, id u16, x, y, w, h i16, flags u16, para, extra) so both VFO panels are 36 px tall
# (all their texts are vertically centred) with a 10-px gap for the meter between them.
# id: (old y, old h, new y, new h)
# vfo3: identical to the 3-VFO view -> D007: full meter y0, panels A y16..49 and B y50..84 (TPL2 y + 16), scope y85
# top rows (zone, channel, icons, power) 1 px below the panel top so they do not touch the bar above
# D002: name and CH/frequency/W rows 1 px lower so the zone/channel row no longer touches the name
# (freq row y24 h10 draws at the same pixel as y23 h12 would, but stays inside the 34-px panel A)
TPL2={0x85b:(0,47,0,34),  0x842:(0,16,1,10), 0x81e:(0,16,1,10), 0x83c:(2,10,1,10), 0x839:(2,10,1,10),
      0x815:(2,10,1,10),  0x818:(2,10,1,10), 0x81b:(3,10,1,10), 0x823:(14,20,9,18),
      0x822:(32,16,24,10),0x824:(32,16,24,10),0x80f:(35,10,24,10),0x83f:(35,10,24,10),
      0x85c:(47,47,34,35),0x843:(47,16,35,10),0x81f:(47,16,35,10),0x83d:(49,10,35,10),0x83a:(49,10,35,10),
      0x816:(49,10,35,10),0x819:(49,10,35,10),0x81c:(50,10,35,10),0x828:(61,18,43,18),
      0x827:(79,16,58,10),0x829:(79,16,58,10),0x810:(82,10,58,10),0x840:(82,10,58,10)}
if a.watch_view:
    o=0x5a64c-BASE; seen=set()
    while True:
        wid,x,y,w,h=struct.unpack_from('<HhhhH',d,o+8)
        if struct.unpack_from('<I',d,o)[0]>>20!=0 or not (0x800<=wid<0x900): break
        if wid in TPL2:
            oy,oh,ny,nh=TPL2[wid]; assert (y,h)==(oy,oh),(hex(wid),y,h)
            struct.pack_into('<h',d,o+12,ny+16); struct.pack_into('<h',d,o+16,nh); seen.add(wid)   # D007: +16, meter on top
        o+=28
        if wid==0x860: break
    assert seen==set(TPL2),sorted(hex(i) for i in set(TPL2)-seen)
n=0
for i in range(len(d)-20):
    if d[i:i+19]==b'V%d.%02d.%d.%03dQR\0':
        d[i:i+20]=b'V%d.%d.%d.%03dQRP13\0'; n+=1
assert n>=1,'version string not found'
d+=cave; d+=b'\0'*(-len(d)%4)
if 'custom_systick_glue' in SYM:
    font = os.environ.get('TEMPEST_CUSTOM_FONT', '')
    limit = 0x7D820 if not font else 0x7C278
    if font.startswith('tahoma:'):
        limit = 0x7DEA0
else:
    limit = 0x7C000
assert BASE+len(d)<=limit, f'add-on ends at {BASE+len(d):#x}; keep room for the boot logo and font banks'
open(a.dst,'wb').write(d)
print(f'fmt_strings={n} cave={len(cave)} size={len(d)}')
print(hashlib.sha256(d).hexdigest())
