/* SPDX-License-Identifier: GPL-3.0-or-later
   Copyright (C) 2026 Tempitor. Part of Tempest, see LICENSE and NOTICE at the repository root. */
/* HA1UV S-meter + band scope add-on (V1.01.14.002 MON_TAFR base).
 * Runs inside the stock Mmi task: the radio tick, the key handling (PTT) and
 * the emWin drawing all happen there, so nothing here races the stock code. */
typedef unsigned int u32; typedef int s32; typedef unsigned short u16;
typedef short s16; typedef unsigned char u8; typedef signed char s8;

/* ---------------- tunables (patched by build script, see CFG at cave start) --- */
typedef struct {
  u32 magic;          /* 'SCP1' */
  u32 enable;         /* 0 = add-on completely off (stock behaviour) */
  u32 step_hz;        /* scope step, default 6250 */
  u32 half_points;    /* bars each side of centre, default 18 -> 37 bars, +-112.5 kHz */
  u32 dwell_us;       /* settle time on each off-channel point before reading RSSI */
  u32 hop_ticks;      /* hop out every N radio ticks (1 tick ~ 20 ms) */
  u32 pts_per_hop;    /* off-channel points measured per hop */
  u32 redraw_ticks;   /* repaint every N radio ticks */
  s32 rssi_cal_db;    /* added to dBm = raw/2-160 */
  s32 floor_dbm;      /* scope bar zero */
  s32 top_dbm;        /* scope bar full */
  u32 quiet_ticks;    /* ticks to wait after squelch closes / retune before sweeping */
  u32 watch_view;     /* dual display (2 VFOs): show it as single view + one-line second VFO */
  u32 recentre_ticks; /* home must stay on a new frequency this long before the scope moves (dual watch) */
  u32 dw_pts;         /* points per hop while two VFOs are watched (receiver is only home half the time) */
  u32 dw_quiet;       /* quiet ticks needed after dual watch lands back on the selected VFO */
  u32 toggle_key;     /* internal key code whose long press turns the scope on/off (0 = no toggle) */
  u32 scope_on;       /* scope at power-on: 0 off, 1 on, 2 = last state, kept in settings byte 0x49 bit 7 (EEPROM 0xE5) */
  u32 even_hops;      /* also hop on even ticks, right after the stock RX poll */
  u32 meter_gap;      /* S-meter only reads after this many radio ticks with no hop (receiver settled) */
  u32 meter_every;    /* pause the sweep when this many odd ticks pass without a settled reading */
  s32 lock_margin;    /* D015: auto marker dwells 5 s on a peak standing at least this many dB above the sweep's average (a real signal, not a spike) */
  u32 tone_decode;    /* D021: show the CTCSS/DCS the other station sends while receiving (scanner on no-tone channels) */
  u32 tone_diag;      /* D021 test: also show the raw scanner word and REG_51 in hex */
  u32 bw_detect;      /* D031: narrow/wide (deviation) tag while receiving */
  u32 bw_diag;        /* D031 calibration: 1 = raw peaks REG_64/REG_6F; D032: 2 = live ~0.5 s averages of REG_6F / 65 / 63, cycling */
  u32 bw_src;         /* 0 = REG_64 voice amplitude, 1 = REG_6F AF level (linear scale) */
  u32 bw_scale_n;     /* 0.1 kHz deviation per 1000 raw units on a narrow channel (REG_43 mode 0) */
  u32 bw_scale_w;     /* same on a wide channel (REG_43 mode 2) */
  u32 bw_thresh;      /* 0.1 kHz: peak above = W, at or below = N (35 = 3.5 kHz) */
  u32 bw_min;         /* raw peak below this = no voice yet ("BW ...") */
  u32 bw_skip;        /* odd ticks ignored after the squelch opens (opening transient) */
} cfg_t;
extern const cfg_t CFG;

/* ---------------- stock firmware entry points ------------------------------ */
#define FN(a,t) ((t)((a)|1))
#define bk_write   FN(0x96bc,void(*)(u32,u32))
#define bk_read    FN(0x9716,u32(*)(u32))
#define bk_setfreq FN(0x9fda,void(*)(u32))
#define GUI_SetColor     FN(0x42ba6,u32(*)(u32))
#define GUI_SetFont      FN(0x42be0,const void*(*)(const void*))
#define GUI_SetTextMode  FN(0x42cd4,int(*)(int))
#define GUI_FillRect     FN(0x41ae8,void(*)(int,int,int,int))
#define GUI_DispStrRect  FN(0x411c8,void(*)(const char*,const void*,int,int))
#define WM_CreateChild   FN(0x48f98,u32(*)(int,int,int,int,u32,u32,void*,int))
#define WM_Invalidate    FN(0x498c0,void(*)(u32))
#define WM_InvalAll      FN(0x498c6,void(*)(u32))
#define WM_DefaultProc   FN(0x49108,void(*)(void*))
#define RxPopup          FN(0x2b670,void(*)(u32,u32,u32,u32,u32))
#define DLG_MainCb       FN(0x146e4,void(*)(void*))
#define WM_GetDlgItem    FN(0x493cc,u32(*)(u32,int))
#define ALLOC_LockH      FN(0x406f0,u8*(*)(u32))
#define ALLOC_UnlockH    FN(0x4079c,void(*)(u8**))
#define FONT16  ((const void*)0x6b020)
#define FONT10  ((const void*)0x6a580)       /* 10 px font of the 2-VFO panels */
#define FONT8   ((const void*)0x68928)

#define RXDRV   ((volatile u8*)0x1fff9260)   /* [0]b0 squelch open, [0xa] debounce, [0x10] REG30 shadow */
#define MAINDLG ((volatile u8*)0x1fff9518)   /* [0] layout 1/2/3, [8] -> ctx (+4 -> radio) */
#define SYSCLK  (*(volatile u32*)0x1fff925c)
#define SYST_LOAD (*(volatile u32*)0xE000E014)
#define SYST_VAL  (*(volatile u32*)0xE000E018)

#define NMAX 49
#ifdef TEMPEST_CUSTOM_THEME
enum { COLOR_BG, COLOR_TEXT, COLOR_DIM, COLOR_SELECTED_BG, COLOR_RX_BG, COLOR_RX_FG, COLOR_MENU_BG,
       COLOR_VFO_A_BG, COLOR_VFO_A_FG, COLOR_VFO_B_BG, COLOR_VFO_B_FG, COLOR_VFO_C_BG, COLOR_VFO_C_FG,
       COLOR_STATUS_BG, COLOR_STATUS_FG, COLOR_ROLES };
#define COLOR_VFO_OVERRIDES ((0x3fu<<COLOR_VFO_A_BG)|(1u<<COLOR_SELECTED_BG))
enum { PAGE_CUSTOM=5, PAGE_PALETTE, PAGE_SWATCHES, PAGE_LED_SWATCHES, PAGE_PALETTE_RESET, PAGE_DEFAULTS_RESET };
enum { PALETTE_PRESET_ROW, PALETTE_RESET_ROW, PALETTE_FIRST_COLOR };
#ifdef TEMPEST_FONT_BANK
#define USER_TAKEOVER_ROW 7
#else
#define USER_TAKEOVER_ROW 6
#endif
#define USER_SOFTKEY_ROW (USER_TAKEOVER_ROW+1)
#define USER_CARDS_ROW (USER_TAKEOVER_ROW+2)
#define PROFILE_RESET_ROW (USER_CARDS_ROW+1)
#define RESET_THEME_TITLE "Reset theme to..."
#define PROFILE_RESET_TITLE "Reset to Defaults"
#define SCAN_LED_COLOR_TITLE "Scan LED color"
#endif
typedef struct {
  u32 magic;
  u32 home;            /* last RX frequency set by stock code (Hz) */
  u32 scope_center;    /* frequency the bars belong to */
  u32 hw_meter, hw_scope;
  u32 tick, quiet, redraw;
  s32 idx;             /* next off-channel point, -half..+half */
  s16 meter_dbm;       /* smoothed home dBm (or -200 = no reading/TX) */
  s16 home_dbm;
  s16 dbm[NMAX];
  u8 layout, dirty, intx, txon;     /* txon: transmitting (TX strip shown) */
  u32 away;
  u32 hdlg;
  s32 corr;
  u8 rx, rxshown, pad2, pad3;
  u32 hw_bline;
  s16 other_dbm;       /* dual watch: last reading while parked on the non-selected VFO */
  u8 settle, scope_off; /* ticks to skip after a stock freq change; scope hidden + sweep stopped */
  u8 nohop, mdue;      /* ticks since the last hop; odd ticks since the last settled meter reading */
  s16 meter_t, other_t, last_raw; /* same readings in 0.1 dB (raw RSSI is 0.5 dB) for the S5.3-style label */
  u8 persist_ok, span, span_ok, rxslot; /* saved on/off read; span code (EEPROM 0xFC); panel painted green (0xff none) */
  u8 pg_val, pg_changed, pad7, pad8;   /* Radio Setting -> 15 Band Scope page */
  u32 pg_parent, pg_hwin, pg_ctx;
  /* D003: side-key PTT by VFO view + red TX panel */
  u8 pg_which, ptt_on, ptt_key, ptt_vfo;  /* page shown (0 Band Scope, 1 Side Key PTT); feature on; side keys held as PTT (bit0 SK1, bit1 SK2); VFO */
  u8 ptt_mine, txvfo, txset, hlcol;       /* next 0xd press is ours; VFO that transmits (valid if txset); panel colour 1 green 2 red */
  u8 txidle, rebuild, wf, wfnew;      /* D008: rebuild = re-create the 3-VFO screen on the next tick; D009: waterfall shown, new row to draw */
  u32 hw_wf; u32 wfhead;              /* D009: waterfall window, newest history row */
  u8 mk, mkhold, mklast, theme;       /* D010: marker bar; odd ticks holding a position (0=follows strongest). D015: mklast = strong peak seen last sweep (0xff none). D020: theme 0 Stock 1 Dark 2 Tactical */
  u32 pg_ov;                          /* D012: Band Scope / Side Key PTT list overlay window (repainted on selection change) */
  /* D021: live CTCSS/DCS decode while receiving */
  u8 tn_kind, tn_scan, tn_rxt, tn_hold;  /* 0 none, 1 CTCSS, 2 DCS N, 3 DCS I; REG_51 in scan mode by us; odd ticks receiving; odd ticks to keep the label after RX */
  u16 tn_val, tn_rxval, tn_save, tn_r51; /* 0.1 Hz or DCS code (octal digits as a 9-bit value); D039: channel RX tone value (was raw REG_68/69); REG_51 to restore; REG_51 read */
  u32 hw_tag;                          /* tone tag window over the receiving panel's top row (0 none) */
  u8 tn_slot, tag_slot, tag_sig, tag_pad; /* panel slot that last received; slot the tag sits on; what it shows */
  u8 cap_req, tn_warn, tn_chk, tn_rxtone; /* cap_req: unused in this build;
                                          D038: 0 undecided / 1 right tone / 2 not the channel's RX tone; ticks with nothing decoded; channel RX tone type */
  /* D024: PTT Delay */
  u8 pd_idx, pd_key, zfix, sk_hide;  /* D044: sk_hide = soft-key bar hidden (Radio Setting 17) */    /* D025: zfix = shared buffers saved, restore them when the PTT handler exits; delay setting (0 Off, 1..7 = PD_MS); raw key id whose PTT down is held back (0 none) */
  u32 pd_t0;                           /* RTOS tick count when that down arrived */
  u8 pd_raw[12];                       /* the held-back raw key message (Mmi queue item, 12 bytes) */
  /* D025: shared buffers saved while a non-selected VFO is set up for TX (restored at the PTT handler exit) */
  u16 z140, zpad;                      /* radio[0x140] (record index last loaded) */
  u8 zlist[0x90];                      /* radio[0x13c] buffer: zone list (header 0x10 + 64 channel numbers) */
  u8 zrec[0x28];                       /* radio[0x144] buffer: 37-byte channel / VFO record */
  u32 hw_bw;                           /* D031: W/N tag window (0 none) */
  u8 bw_slot, bw_sig, bw_kind, bw_chw;  /* slot it sits on; what it shows; 0 none 1 measuring 2 measured; receiving channel set wide */
  u8 bw_n, bw_hold, bw_pad, wf_sig;     /* odd ticks receiving; hold ticks after RX; panel colour of the tag; what the waterfall strip shows */
  u16 bw_p64, bw_p6f;                  /* peaks since the squelch opened */
  u16 bw_dev, bw_pad2;                 /* measured peak deviation, 0.1 kHz */
  u16 bw_s6f, bw_s65, bw_s63;          /* D032 diag 2: sums over the current ~0.5 s window */
  u8 bw_a6f, bw_a65, bw_a63, bw_w;     /* last window's averages; samples in the window */
  u8 bw_cyc, bw_pad3, bw_pad4, bw_pad5; /* ticks, for cycling the three readings */
  u32 boot_t;                          /* D036: xTickCount at the last main-screen init (a restart makes it go backwards) */
#ifdef TEMPEST_CUSTOM_THEME
  u8 custom_options, custom_led_active, custom_led_output, custom_led_red;
  u16 custom_led_accumulator, custom_led_restore;
  volatile u32 custom_scan_radio;
  u32 pg_client;
  volatile u8 custom_blink_ticks;
  u8 palette_role, palette_row, custom_scan_fast, palette_colors[COLOR_ROLES];
  u16 palette_enabled;
  u8 custom_led_color, custom_minimal, status_paint, custom_typeface;
  u32 status_window;
  u8 palette_base, palette_is_user, palette_have, palette_generation, palette_slot, palette_writable;
  u8 custom_display, vfo_name_paint;
  u32 hw_activity;
  u8 profile_mask, user_reset_pending;
#endif
} st_t;
#define S ((st_t*)0x2001B000)
/* Distinguish the larger Custom state even if the bootloader left the old RAM intact. */
#ifdef TEMPEST_CUSTOM_THEME
#define SMAGIC 0x5043000eu
#else
#define SMAGIC 0x50430003u
#endif

static void st_init(void){
  if (S->magic == SMAGIC) return;
  u8 *p=(u8*)S; for (u32 i=0;i<sizeof(st_t);i++) p[i]=0;
  for (int i=0;i<NMAX;i++) S->dbm[i]=-200;
  S->meter_dbm=-200; S->home_dbm=-200; S->other_dbm=-200; S->meter_t=-2000; S->other_t=-2000; S->scope_off=(CFG.scope_on!=1); S->rxslot=0xff; S->mklast=0xff; S->magic=SMAGIC;
}

static void th_install(void);   /* D020, below */

static void delay_us(u32 us){
  u32 clk=SYSCLK/1000000u; if (clk<8||clk>400) clk=200;
  u32 load=(SYST_LOAD&0xffffff)+1, need=us*clk, acc=0, prev=SYST_VAL;
  if (load<2){ for (volatile u32 i=0;i<us*40;i++); return; }
  u32 guard=0;
  while (acc<need && ++guard<2000000u){
    u32 cur=SYST_VAL;
    acc += (prev>=cur)? prev-cur : prev+load-cur;
    prev=cur;
  }
}

/* same conversion as the stock firmware's RSSI read-out (0x2b292):
   raw/2 - 160, minus 25 dB (19 dB when the channel's bandwidth field is 3) */
static s32 rssi_dbm(void){
  s32 raw=bk_read(0x67)&0x1ff; S->last_raw=(s16)raw;
  return raw/2-160+S->corr+CFG.rssi_cal_db;
}
static s32 last_tdb(void){ return S->last_raw*5-1600+(S->corr+CFG.rssi_cal_db)*10; }  /* last reading, 0.1 dB */
static s16 smooth_t(s16 m,s32 t,int reset){ return (s16)((reset || m<=-2000 || t>m)? t : (m*3+t)/4); }

#define VFOLIST ((volatile u8*)0x1fffaacc)    /* [0] count, [3..] VFO ids in panel order */
#define SELSLOT (*(volatile u8*)0x1fff9850)   /* highlighted panel slot */
static u8 *radio_ptr(void){
  u32 ctx=*(volatile u32*)(MAINDLG+8); return ctx? *(u8**)(ctx+4) : 0;
}
static u32 rd32(const u8*p){ return p[0]|(p[1]<<8)|(p[2]<<16)|((u32)p[3]<<24); }

/* scope on/off kept across power-off in bit 7 of global settings byte 0x49 (unused by stock and CHIRP:
   'rev_4'; every stock writer of 0x49 masks only bits 0-6).  Settings RAM copy = radio[0x28], loaded
   from EEPROM 0x9C (0x60 bytes) at boot; the stock page writer 0xf218(addr,_,buf,len) stores it back. */
#define EE_WRITE FN(0xf218,u32(*)(u32,u32,const u8*,u32))
#define SET_SCOPE 0x49
static u8 *settings_ptr(void){ u8 *r=radio_ptr(); return r? *(u8**)(r+0x28) : 0; }
/* scope span: 37 bars at 5 / 6.25 / 10 / 12.5 / 25 kHz.  Span code in EEPROM byte 0xFC (bits 0-2), just
   after the 0x60-byte settings block 0x9C..0xFB: no stock code reads or writes it (only the factory-reset
   copy of 100 bytes from 0xCCF4 covers it).  Code 0 (blank EEPROM / any other value) = 6.25 kHz. */
#define EE_READ FN(0xf2a4,u32(*)(u32,u8*,u32))
#define EE_SPAN 0xfc
/* D024: PTT Delay code in EEPROM byte 0xFD (also outside the 0x60-byte settings block; only the factory-reset
   copy covers it): 1..7 = row of PD_MS, anything else (blank 0x00 / 0xFF) = Off */
#define EE_PD 0xfd
#ifdef TEMPEST_CUSTOM_THEME
#define EE_CUSTOM 0xfe
#define EE_CUSTOM_LED 0xff
#define CUSTOM_LED_LEGACY_TAG 0xd0
#define CUSTOM_LED_TAG 0x80
#define STOCK_SCAN_TICKS 13
#define DIM_BLINK_TICKS (4*STOCK_SCAN_TICKS)
#define DIM_BLINK_PERIOD (2*DIM_BLINK_TICKS)
#define DIM_LED_DUTY 64u
/* The status light has red and green channels. The swatches are screen
   approximations; red_mix gives the share of the fixed brightness assigned to PA9. */
static const struct { const char *name; u32 rgb; u8 red_mix; } LED_COLORS[]={
  {"Green",0x35BA43u,0},{"Yellow-green",0x9AB933u,4},{"Amber",0xD6A123u,8},
  {"Orange",0xD96524u,12},{"Red",0xDF4141u,16}
};
#define LED_COLOR_COUNT (sizeof(LED_COLORS)/sizeof(LED_COLORS[0]))
#define CUSTOM_THEME 3
#define CUSTOM_OPTION_TAG 0x40
#define CUSTOM_PREVIOUS_TAG 0xc0
#define CUSTOM_LEGACY_TAG 0xa0
#define CUSTOM_EXTRA_PALETTE 0x80
#define CUSTOM_PALETTE_MASK (0x23 | CUSTOM_EXTRA_PALETTE)
enum { FIRST_EXTRA_PALETTE=8, STORED_PALETTE_COUNT=11, CUSTOM_PALETTE_COUNT=7 };
/* Keep the EEPROM IDs stable. Old selections use these menu rows:
   Slate -> Dark; GitHub Light -> Stock; Glacier -> Paper; Midnight Plum -> Dracula. */
static const u8 PALETTE_ROWS[STORED_PALETTE_COUNT]={0,1,2,1,0,3,4,5,6,6,5};
static const u8 PALETTE_IDS[CUSTOM_PALETTE_COUNT]={0,1,2,5,6,7,8};
#define CUSTOM_STOCK_FONT 4
#define CUSTOM_HIDE_METER 8
#define CUSTOM_DIM_BLINK 16
#define CUSTOM_DEFAULT (CUSTOM_STOCK_FONT|CUSTOM_DIM_BLINK)  /* Stock colours and font, meter on */
static int custom_active(void){
  return S->magic==SMAGIC && (S->theme==CUSTOM_THEME || (S->profile_mask&(1u<<S->theme)));
}
static u8 custom_preset_id(void){
  u8 v=S->custom_options;
  return (v&3u)|((v&0x20u)>>3)|((v&CUSTOM_EXTRA_PALETTE)>>4);
}
static u8 custom_preset(void){ return PALETTE_ROWS[custom_preset_id()]; }
static u8 user_base_row(void){
  return S->palette_have? PALETTE_ROWS[S->palette_base] : custom_preset();
}
static int profile_save(void);
static u8 theme_palette(void){
  if (S->theme!=CUSTOM_THEME) return S->theme;
  return S->palette_is_user? PALETTE_ROWS[S->palette_base] : custom_preset();
}
static u16 active_palette_overrides(void){ return S->palette_is_user? S->palette_enabled : 0; }
enum { DISPLAY_TAKEOVER=2, DISPLAY_SOFTKEYS=4, DISPLAY_PLAIN_CARDS=8, PALETTE_NO_USER=16, PALETTE_RESET_PENDING=32 };
static int custom_minimal(void){ return custom_active() && S->custom_minimal; }
static int hide_main_bar(void){
  return S->sk_hide || (custom_active() && !(S->custom_display&DISPLAY_SOFTKEYS));
}
static int floating_cards(void){ return custom_active() && !(S->custom_display&DISPLAY_PLAIN_CARDS); }
static int custom_meter_hidden(void){ return CFG.enable && custom_active() && (S->custom_options&CUSTOM_HIDE_METER); }
static u32 pd_hz(void);
#define SWATCH_COLS 6
/* 0 inherits the selected preset; it has no RGB value of its own. */
static const u32 SWATCH_RGB[]={
  0,0x000000u,0x232831u,0x626B76u,0xB4BDC7u,0xFFFFFFu,
  0x121E36u,0x1E3C8Cu,0x0000FFu,0x00B2EDu,0x77BBF7u,0xD8EAFFu,
  0x0D302Bu,0x125347u,0x138477u,0x35BA9Au,0x71DDBDu,0xD1F4DEu,
  0x352719u,0x674627u,0xA36F21u,0xD6A123u,0xFBCF62u,0xFFF0CCu,
  0x391D29u,0x6F2F48u,0xA83F57u,0xDF6477u,0xF4A9C6u,0xFFE1ECu
};
#define SWATCH_COUNT (sizeof(SWATCH_RGB)/sizeof(SWATCH_RGB[0]))
static u32 color_choice(int role,u32 fallback){
  u8 i=S->palette_is_user? S->palette_colors[role] : 0;
  return i>0 && i<SWATCH_COUNT? 0xFD000000u|SWATCH_RGB[i] : fallback;
}
/* CPS region tables at 0x30620..0x30634 put the end of the factory
   backup at 0xd8f0, and the boot image starts at 0xf7fa. Keep each
   User or named-theme record on two different EEPROM pages in that gap. */
#define EE_PALETTE 0xd900u
#define EE_PALETTE_PAGE 128u
#define PALETTE_BYTES (7+COLOR_ROLES+2)
#define PALETTE_MAGIC 0x31504d54u  /* TMP1 */
#define EE_THEME_PROFILES (EE_PALETTE+2*EE_PALETTE_PAGE)
#define PROFILE_BYTES (8+COLOR_ROLES+2)
#define PROFILE_MAGIC 0x31465250u  /* PRF1 */
#define PROFILE_OPTIONS_MASK (CUSTOM_STOCK_FONT|CUSTOM_HIDE_METER|CUSTOM_DIM_BLINK)
#define PROFILE_DISPLAY_MASK (DISPLAY_TAKEOVER|DISPLAY_SOFTKEYS|DISPLAY_PLAIN_CARDS)
#define PROFILE_DEFAULT_DISPLAY (DISPLAY_SOFTKEYS|DISPLAY_PLAIN_CARDS)
static u16 record_crc(const u8 *p,int count){
  u16 crc=0xffff;
  for (int i=0;i<count-2;i++){
    crc^=(u16)p[i]<<8;
    for (int j=0;j<8;j++) crc=(u16)((crc<<1)^((crc&0x8000)? 0x1021 : 0));
  }
  return crc;
}
static int record_read(u8 *p,int count,u32 address,u32 magic,u8 *writable,int slot){
  if (!EE_READ(address+EE_PALETTE_PAGE*slot,p,count)) return 0;
  if (rd32(p)!=magic){
    /* Leave unknown data alone, even inside the unused stock address range. */
    if (p[0]!=0xff && p[0]!=0) return 0;
    for (int i=1;i<count;i++) if (p[i]!=p[0]) return 0;
    *writable|=(u8)(1u<<slot);
    return 0;
  }
  *writable|=(u8)(1u<<slot);
  return record_crc(p,count)==(u16)(p[count-2]|p[count-1]<<8);
}
static int palette_read(u8 *p,int slot){
  if (!record_read(p,PALETTE_BYTES,EE_PALETTE,PALETTE_MAGIC,&S->palette_writable,slot) ||
      p[5]>=STORED_PALETTE_COUNT || p[6]>=64) return 0;
  for (int i=0;i<COLOR_ROLES;i++) if (p[7+i]>=SWATCH_COUNT) return 0;
  return 1;
}
static void apply_swatches(const u8 *colors){
  S->palette_enabled=0;
  for (int i=0;i<COLOR_ROLES;i++){
    u8 c=colors? colors[i] : 0;
    S->palette_colors[i]=c;
    if (c) S->palette_enabled|=(u16)(1u<<i);
  }
}
static void palette_load(void){
  u8 a[PALETTE_BYTES], b[PALETTE_BYTES];
  S->palette_writable=0;
  S->custom_display=0;
  S->user_reset_pending=0;
  S->palette_slot=S->palette_generation=S->palette_base=S->palette_is_user=S->palette_have=0;
  apply_swatches(0);
  int valid_a=palette_read(a,0), valid_b=palette_read(b,1);
  if (!valid_a && !valid_b) return;
  int second=valid_b && (!valid_a || (u8)(b[4]-a[4])<128u);
  const u8 *p=second? b : a;
  S->palette_slot=(u8)second;
  S->palette_generation=p[4];
  S->palette_base=p[5];
  S->palette_is_user=p[6]&1u;
  S->custom_display=p[6]&(DISPLAY_TAKEOVER|DISPLAY_SOFTKEYS|DISPLAY_PLAIN_CARDS);
  S->palette_have=!(p[6]&PALETTE_NO_USER);
  S->user_reset_pending=!!(p[6]&PALETTE_RESET_PENDING);
  apply_swatches(p+7);
}
static int palette_commit(u8 base,u8 flags,const u8 *colors){
  int slot=S->palette_slot^1u;
  if (!(S->palette_writable&(1u<<slot))) return 0;
  u8 p[PALETTE_BYTES]={'T','M','P','1'};
  p[4]=S->palette_generation+1u; p[5]=base;
  p[6]=flags;
  for (int i=0;i<COLOR_ROLES;i++) p[7+i]=colors? colors[i] : 0;
  u16 crc=record_crc(p,PALETTE_BYTES);
  p[PALETTE_BYTES-2]=(u8)crc; p[PALETTE_BYTES-1]=(u8)(crc>>8);
  if (!EE_WRITE(EE_PALETTE+EE_PALETTE_PAGE*slot,1,p,PALETTE_BYTES)) return 0;
  S->palette_slot=(u8)slot;
  S->palette_generation=p[4];
  return 1;
}
static int palette_save(u8 base,u8 is_user,const u8 *colors){
  if (S->theme<CUSTOM_THEME){
    apply_swatches(colors);
    return profile_save();
  }
  u8 have=is_user || S->palette_have;
  u8 flags=is_user|S->custom_display|(have? 0 : PALETTE_NO_USER);
  if (!palette_commit(base,flags,colors)) return 0;
  S->palette_base=base;
  S->palette_have=have;
  S->palette_is_user=is_user;
  apply_swatches(colors);
  if (S->status_window) WM_InvalAll(S->status_window);
  return 1;
}
static u8 scan_options(void){
  return (S->custom_led_color<<3)|(S->custom_scan_fast<<2)|(S->custom_typeface<<1)|S->custom_minimal;
}
static void set_scan_options(u8 options){
  S->custom_led_color=(options>>3)&7u;
  S->custom_scan_fast=(options>>2)&1u;
  S->custom_typeface=(options>>1)&1u;
  S->custom_minimal=options&1u;
}
static int save_theme_options(u8 options,u8 scan){
  int options_changed=options!=S->custom_options;
  int scan_changed=scan!=scan_options();
  if (!options_changed && !scan_changed) return 1;
  if (S->theme==CUSTOM_THEME){
    u8 bytes[]={options&CUSTOM_EXTRA_PALETTE? options : options|CUSTOM_OPTION_TAG, CUSTOM_LED_TAG|scan};
    int first=options_changed? 0 : 1;
    if (!EE_WRITE(EE_CUSTOM+first,1,bytes+first,options_changed+scan_changed)) return 0;
  }
  S->custom_options=options;
  set_scan_options(scan);
  return S->theme==CUSTOM_THEME || profile_save();
}
static void user_defaults(void){
  S->custom_options=CUSTOM_DEFAULT;
  S->custom_display=0;
  S->palette_base=S->palette_have=S->palette_is_user=0;
  set_scan_options(0);
  apply_swatches(0);
}
static int finish_user_reset(void){
  const u8 options[]={CUSTOM_OPTION_TAG|CUSTOM_DEFAULT,CUSTOM_LED_TAG};
  if (!EE_WRITE(EE_CUSTOM,1,options,sizeof(options)) || !palette_commit(0,PALETTE_NO_USER,0)) return 0;
  S->user_reset_pending=0;
  return 1;
}
static int reset_user_defaults(void){
  /* A committed marker makes the reset recoverable if power is lost before
     the settings bytes or the final palette record are written. */
  if (S->palette_writable!=3 || !palette_commit(0,PALETTE_NO_USER|PALETTE_RESET_PENDING,0)) return 0;
  S->user_reset_pending=1;
  user_defaults();
  finish_user_reset();
  if (S->status_window) WM_InvalAll(S->status_window);
  return 1;
}
static u32 profile_address(u8 theme){ return EE_THEME_PROFILES+2*EE_PALETTE_PAGE*theme; }
static int profile_read(u8 *p,u8 theme,u8 *writable,int slot){
  if (!record_read(p,PROFILE_BYTES,profile_address(theme),PROFILE_MAGIC,writable,slot) ||
      (p[5]&~PROFILE_OPTIONS_MASK) || (p[6]&~PROFILE_DISPLAY_MASK) || (p[7]>>3)>=LED_COLOR_COUNT) return 0;
  for (int i=0;i<COLOR_ROLES;i++) if (p[8+i]>=SWATCH_COUNT) return 0;
  return 1;
}
static int profile_customized(const u8 *p){
  if (p[5]!=CUSTOM_STOCK_FONT || p[6]!=PROFILE_DEFAULT_DISPLAY || p[7]) return 1;
  for (int i=0;i<COLOR_ROLES;i++) if (p[8+i]) return 1;
  return 0;
}
static void profile_defaults(void){
  S->custom_options=CUSTOM_STOCK_FONT;
  S->custom_display=PROFILE_DEFAULT_DISPLAY;
  set_scan_options(0);
  apply_swatches(0);
}
static void profiles_load(void){
  S->profile_mask=0;
  for (u8 theme=0;theme<CUSTOM_THEME;theme++){
    u8 a[PROFILE_BYTES], b[PROFILE_BYTES], writable=0;
    int valid_a=profile_read(a,theme,&writable,0), valid_b=profile_read(b,theme,&writable,1);
    int second=valid_b && (!valid_a || (u8)(b[4]-a[4])<128u);
    const u8 *p=second? b : valid_a? a : 0;
    if (p && profile_customized(p)) S->profile_mask|=(u8)(1u<<theme);
    if (S->theme!=theme) continue;
    S->palette_slot=(u8)second;
    S->palette_generation=p? p[4] : 0;
    S->palette_writable=writable;
    S->palette_base=theme;
    S->palette_have=S->palette_is_user=1;
    if (!p) profile_defaults();
    else {
      S->custom_options=p[5];
      S->custom_display=p[6];
      set_scan_options(p[7]);
      apply_swatches(p+8);
    }
  }
}
static int profile_save(void){
  int slot=S->palette_slot^1u;
  u8 p[PROFILE_BYTES]={'P','R','F','1'};
  p[4]=S->palette_generation+1u;
  p[5]=S->custom_options; p[6]=S->custom_display; p[7]=scan_options();
  for (int i=0;i<COLOR_ROLES;i++) p[8+i]=S->palette_colors[i];
  u16 crc=record_crc(p,PROFILE_BYTES);
  p[PROFILE_BYTES-2]=(u8)crc; p[PROFILE_BYTES-1]=(u8)(crc>>8);
  if (!(S->palette_writable&(1u<<slot)) ||
      !EE_WRITE(profile_address(S->theme)+EE_PALETTE_PAGE*slot,1,p,PROFILE_BYTES)){
    profiles_load();
    return 0;
  }
  S->palette_slot=(u8)slot;
  S->palette_generation=p[4];
  u8 bit=(u8)(1u<<S->theme);
  S->profile_mask=(S->profile_mask&~bit)|(profile_customized(p)? bit : 0);
  if (S->status_window) WM_InvalAll(S->status_window);
  return 1;
}
#define SCAN_LED_OUT (*(volatile u16*)0x40053804u)
#define SCAN_LED_SET (*(volatile u16*)0x40053808u)
#define SCAN_LED_CLEAR (*(volatile u16*)0x4005380au)
#define SCAN_PA9 (1u<<9)
#define SCAN_PA13 (1u<<13)
#define STOCK_SCAN_PA9 FN(0x34a7c,void(*)(void*,u32))
#define STOCK_PA13_STATE (*(const volatile u8*)0x1fff92aau)

static int custom_scan_dim(void){
  if (!custom_active() || !(S->custom_options&CUSTOM_DIM_BLINK)) return 0;
  const volatile u8 *radio=(const volatile u8*)S->custom_scan_radio;
  return radio && radio[0xc]==3 && radio[0xd]!=1 && !(RXDRV[0]&1);
}
/* Leave the stock blink and its countdown intact. Only intercept its two LED
   writes when idle scanning owns the GPIO; other RX/TX callers stay stock. */
u32 custom_scan_interval(const void *ctx){
  /* This hook runs on every factory scan timer callback, including those
     where the RF scheduler does not advance. Fast changes only its divisor. */
  if (custom_scan_dim()){
    u8 next=S->custom_blink_ticks+1u;
    S->custom_blink_ticks=next>=DIM_BLINK_PERIOD? 0 : next;
  }
  if (!custom_active() || !S->custom_scan_fast) return STOCK_SCAN_TICKS;
  const u8 *radio=*(const u8 *const*)((const u8*)ctx+4);
  if (!radio || radio[0xc]!=3 || radio[0xd]!=0 || (RXDRV[0]&1)) return STOCK_SCAN_TICKS;
  const u8 *channel=*(const u8 *const*)(radio+0x144);
  return channel && !(channel[0x18]&0xc0)? 10 : STOCK_SCAN_TICKS;
}
void custom_scan_pa9(void *ctx,u32 on){
  if (custom_scan_dim()){ S->custom_led_red=(u8)on; return; }
  STOCK_SCAN_PA9(ctx,on);
}
void custom_scan_status(void *ctx,u32 on){
  if (custom_scan_dim()) return;
  u8 *radio=*(u8**)((u8*)ctx+4);
  const u32 *vtable=*(const u32**)(radio+0x8c);
  ((void(*)(u32,u32))vtable[6])(0,on);
}
void custom_systick(void){
  if (!custom_scan_dim()){
    if (S->magic==SMAGIC && S->custom_led_active){
      /* Preserve any new stock writes across the handoff. The stock PA13
         driver caches its requested state, even if it skipped a GPIO write. */
      u16 out=SCAN_LED_OUT;
      u16 pwm=(u16)S->custom_led_output<<9;
      u16 owned=(SCAN_PA9|SCAN_PA13)&~(out^pwm);
      const volatile u8 *radio=(const volatile u8*)S->custom_scan_radio;
      if (radio && radio[0xd]==1) owned&=~SCAN_PA9;  /* stock drives the red TX indicator */
      u8 saved=STOCK_PA13_STATE;
      u16 desired=(saved==1 || (saved!=0 && (S->custom_led_restore&SCAN_PA13)))? SCAN_PA13 : 0;
      if (radio && radio[0xc]==3 && !(RXDRV[0]&1) && S->custom_led_red) desired|=SCAN_PA9;
      u16 turn_on=owned&desired&~out, turn_off=owned&out&~desired;
      if (turn_on) SCAN_LED_SET=turn_on;
      if (turn_off) SCAN_LED_CLEAR=turn_off;
      S->custom_led_active=0;
    }
    return;
  }
  if (!S->custom_led_active){
    S->custom_led_restore=SCAN_LED_OUT;
    S->custom_led_red=!!(S->custom_led_restore&SCAN_PA9);
    SCAN_LED_CLEAR=SCAN_PA9|SCAN_PA13;
    S->custom_led_output=0;
    S->custom_blink_ticks=0;
    S->custom_led_accumulator=0;
    S->custom_led_active=1;
  }
  /* SysTick drives the quarter-duty brightness during each on interval. */
  u32 duty=S->custom_blink_ticks<DIM_BLINK_TICKS? DIM_LED_DUTY : 0u;
  u32 red_duty=(duty*LED_COLORS[S->custom_led_color].red_mix+8u)>>4;
  u32 red=(S->custom_led_accumulator&255u)+red_duty;
  u32 green=(S->custom_led_accumulator>>8)+duty-red_duty;
  S->custom_led_accumulator=(u16)((red&255u)|((green&255u)<<8));
  u8 on=(red>=256u? SCAN_PA9>>9 : 0)|(green>=256u? SCAN_PA13>>9 : 0);
  u8 previous=S->custom_led_output;
  if (on!=previous){
    if (previous&~on) SCAN_LED_CLEAR=(u16)(previous&~on)<<9;
    if (on&~previous) SCAN_LED_SET=(u16)(on&~previous)<<9;
    S->custom_led_output=on;
  }
}
#ifdef TEMPEST_FONT_BANK
#define CUSTOM_FONT_BANK ((const u32*)0x7be00u)
#ifdef TEMPEST_NATIVE_DIGITS
#define CUSTOM_FONT_MAX_RANGES 16u
#else
#define CUSTOM_FONT_MAX_RANGES 48u
#endif
#define CUSTOM_FONT_MAGIC 0x31544643u  /* CFT1 */
#ifdef TEMPEST_TYPEFACE
#define TYPEFACE_BANK ((const u32*)0x7c400u)
const void *custom_typeface_face(const void *face){
  if (!face || TYPEFACE_BANK[0]!=0x31465054u || TYPEFACE_BANK[1]!=4) return face;  /* TPF1 */
  for (int i=0;i<4;i++){
    const u32 *entry=TYPEFACE_BANK+2+2*i;
    if ((u32)face==entry[0] || (u32)face==entry[1]){
      int alternate=custom_active() && S->custom_typeface && !(S->custom_options&CUSTOM_STOCK_FONT);
      return (const void*)entry[alternate];
    }
  }
  return face;
}
#endif
const void *custom_font_bitmap(const void *bitmap){
  u32 addr=(u32)bitmap;
  if (!custom_active() || (S->custom_options&CUSTOM_STOCK_FONT) || addr<0x67c14 || addr>=0x70730) return bitmap;
  const u32 *bank=CUSTOM_FONT_BANK;
#ifdef TEMPEST_TYPEFACE
  if (S->custom_typeface) return bitmap;
#endif
  if (bank[0]!=CUSTOM_FONT_MAGIC) return bitmap;
  u32 n=bank[1];
  if (n>CUSTOM_FONT_MAX_RANGES) return bitmap;
  for (u32 i=0;i<n;i++){
    const u32 *entry=bank+2+3*i;
    if (addr>=entry[0] && addr<entry[1]) return (const void*)(entry[2]+addr-entry[0]);
  }
  return bitmap;
}
#endif
#else
#define theme_palette() (S->theme)
#endif
static const u16 SPAN_STEP[5]={6250,5000,10000,12500,25000};
static u32 step_hz(void){ return S->span<5? SPAN_STEP[S->span] : CFG.step_hz; }
#ifdef TEMPEST_CUSTOM_THEME
static void theme_settings_load(void){
  profiles_load();
  if (S->theme!=CUSTOM_THEME) return;
  { u8 p=0; EE_READ(EE_CUSTOM,&p,1);
    S->custom_options=CUSTOM_DEFAULT;
    if ((p&0xc0)==CUSTOM_OPTION_TAG) S->custom_options=p&0x3f;
    else if ((p&0xe0)==CUSTOM_EXTRA_PALETTE && FIRST_EXTRA_PALETTE+(p&3u)<STORED_PALETTE_COUNT)
      S->custom_options=p;
    else if ((p&0xe0)==CUSTOM_PREVIOUS_TAG) S->custom_options=p&0x1f;
    else if ((p&0xe0)==CUSTOM_LEGACY_TAG){
      /* Move the former Slate/SF Pro defaults to Stock and retain the feature switches. */
      u8 palette=p&3u;
      if (palette==3) palette=0;
      S->custom_options=(p&(CUSTOM_HIDE_METER|CUSTOM_DIM_BLINK))|CUSTOM_STOCK_FONT|palette;
    } }
  palette_load();
  if (S->user_reset_pending){
    user_defaults();
    finish_user_reset();
    return;
  }
  u8 p=0, scan=0;
  EE_READ(EE_CUSTOM_LED,&p,1);
  if ((p&0xc0)==CUSTOM_LED_TAG) scan=p&((p&0x38)<(LED_COLOR_COUNT<<3)? 0x3f : 7);
  else if ((p&0xf8)==CUSTOM_LED_LEGACY_TAG) scan=p&4u;
  set_scan_options(scan);
}
#endif
static void span_load(void){
  if (S->span_ok) return;
  if (!settings_ptr()) return;                 /* boot not finished */
  u8 b=0; EE_READ(EE_SPAN,&b,1);
  S->ptt_on = ((b>>3)&3)==1;                   /* D003: bits 3-4 = 01 -> side-key PTT on (blank 0xFF / 0x00 = off) */
  S->theme = (u8)((b>>5)&3);                      /* D020: bits 5-6 = theme */
#ifdef TEMPEST_CUSTOM_THEME
  if (S->theme==CUSTOM_THEME && (b&0x80)) S->theme=0;   /* erased 0xFF remains Stock */
  theme_settings_load();
#else
  if (S->theme>2) S->theme=0;
#endif
  b&=7; S->span = b<5? b : 0; S->span_ok=1;
  { u8 p=0; EE_READ(EE_PD,&p,1); if (p&0xE0) p=0;   /* D024: blank 0x00 / 0xFF (or any bits 5-7) = Off */
    S->pd_idx = p&7; S->sk_hide = ((p>>3)&3)==1; }   /* D044: bits 3-4 = 01 -> soft-key bar hidden (blank = shown) */
}
static void scope_reset(void){ S->quiet=0; S->scope_center=0; for (int i=0;i<NMAX;i++) S->dbm[i]=-200; }
static void scope_load(void){
  span_load();
  if (S->persist_ok || CFG.scope_on!=2) return;
  u8 *st=settings_ptr(); if (!st) return;
  S->scope_off = !(st[SET_SCOPE]&0x80); S->persist_ok=1;
}
static void scope_save(void){
  if (CFG.scope_on!=2) return;
  u8 *st=settings_ptr(); if (!st) return;
  u8 v = S->scope_off? (st[SET_SCOPE]&0x7f) : (st[SET_SCOPE]|0x80);
  if (v==st[SET_SCOPE]) return;
  st[SET_SCOPE]=v; EE_WRITE(0x9c+SET_SCOPE,1,st+SET_SCOPE,1);
}

/* stock RX setup calls this instead of bk_setfreq: remember the home channel */
void hf_hook(u32 hz){
  st_init();
  if (S->home!=hz){ S->home=hz; S->quiet=0; S->settle=2; }
  bk_setfreq(hz);
}

static void retune(u32 hz){
  bk_setfreq(hz);
  bk_write(0x30,0);
  bk_write(0x30,*(volatile u16*)(RXDRV+0x10));
}

static int npts(void){ u32 h=CFG.half_points; if (h>(NMAX-1)/2) h=(NMAX-1)/2; if(h<1)h=1; return (int)h; }

/* D009 waterfall: history of quantised sweeps (level 0..7 per bar), ring of WF_ROWS rows of NMAX bytes in
   free RAM above the D008 template (0x2001C000..0x2001CD65 with 70 rows; HC32F460 SRAM ends 0x20027FFF) */
#define WF_ROWS 70   /* D026: 55 -> 70 rows (bottom label row and the 16 px freq bar merged into a 10 px info line) */
#define WF ((u8*)0x2001C000)
__attribute__((minsize,noinline)) static void wf_push(void){
  if (!S->wf) return;
  if (++S->wfhead>=WF_ROWS) S->wfhead=0;
  u8 *row=WF+S->wfhead*NMAX;
  int n=2*npts()+1, b=n/2; s32 sum=0; int cnt=0;
  for (int i=0;i<n;i++){ s32 d=S->dbm[i]; if (d>S->dbm[b]) b=i; if (d>-190){ sum+=d; cnt++; } }
  /* D022: colour relative to this sweep's average (the same reference as the marker lock): level 1 from
     4 dB above it, one level per 3 dB, 7 from 22 dB up (a 12 dB signal = cyan, a locked 15 dB peak = level 4).  Was absolute (-116 dBm and up), so a weak but
     audible signal that locked the marker could still be drawn as background. */
  s32 av = cnt? sum/cnt : -200;
  for (int i=0;i<NMAX;i++){ s32 d=S->dbm[i]-av; s32 q= (i>=n || d<4)? 0 : (d-1)/3; row[i]=(u8)(q>7?7:q); }
  S->wfnew=1;
  if (!S->mkhold){
    S->mk=(u8)b;   /* D010: marker on the strongest bar */
    /* D015: lock only on a peak that stands lock_margin dB above the sweep's average (a real signal, not a
       momentary spike or the noise floor) AND that was already the standout on the previous sweep, so a
       one-sweep spike cannot grab the 5 s dwell. */
    int strong = cnt && (S->dbm[b]-(s16)(sum/cnt) >= (s16)CFG.lock_margin);
    if (strong && S->mklast!=0xff && (int)S->mklast>=b-1 && (int)S->mklast<=b+1) S->mkhold=75;
    S->mklast = strong? (u8)b : 0xff;
  }
}
/* scope moves to a new centre: bars restart; the waterfall history slides sideways by whole bars (tuning
   by the bar step keeps what was seen), anything else clears it */
__attribute__((minsize)) static void recentre(u32 f){
  s32 st=(s32)step_hz(), df=(s32)(f-S->scope_center), k=99;
  if (S->scope_center && df%st==0) k=df/st;
  S->scope_center=f; S->idx=-npts(); S->away=0;
  for (int i=0;i<NMAX;i++) S->dbm[i]=-200;
  for (int r=0;r<WF_ROWS;r++){ u8 *row=WF+r*NMAX;
    if (k>=0){ for (int i=0;i<NMAX;i++) row[i]= i+k<NMAX? row[i+k] : 0; }
    else for (int i=NMAX-1;i>=0;i--) row[i]= i+k>=0? row[i+k] : 0;
  }
  S->wfnew=1;
}

/* one hop: measure n points of the sweep, then straight back to the home channel */
static void hop_maybe(int busy, u32 want){
  int oncentre = S->home && S->home==S->scope_center;
  u32 qt = want? CFG.dw_quiet : CFG.quiet_ticks;
  if (S->scope_off || busy || !oncentre || S->quiet<=qt) return;
  if (CFG.meter_every && S->mdue>=CFG.meter_every) return;   /* let the meter take a settled reading first */
  S->nohop=0;
  int h=npts();
  if (S->idx<-h || S->idx>h) S->idx=-h;
  u32 n=want? CFG.dw_pts : CFG.pts_per_hop; if (S->wf) n*=2; if(n<1)n=1; if(n>8)n=8;   /* D009: waterfall sweeps twice as fast */
  for (u32 k=0;k<n;k++){
    u32 f=S->home+(u32)(S->idx*(s32)step_hz());
    retune(f);              /* centre point too, so all bars are measured the same way */
    delay_us(CFG.dwell_us);
    S->dbm[h+S->idx]=(s16)rssi_dbm();
    if (++S->idx>h){ S->idx=-h; wf_push(); }   /* D009: a finished sweep is one waterfall row */
  }
  retune(S->home);           /* straight back to the home channel */
}

static u32 want_freq(void){
  u32 want=0;
  if (VFOLIST[0]>=2){ u8 *rp=radio_ptr(); u8 sl=SELSLOT; if (rp && sl<VFOLIST[0]) want=rd32(rp+(VFOLIST[3+sl]&3)*40+0xd5); }
  return want;
}

/* called on even ticks right after the stock RX poll (0xfd7e) has run, so the squelch state is
   fresh; the next poll is two ticks away and the odd-tick hop still leaves a full tick on the
   home channel before it.  No meter/quiet bookkeeping here: that stays on the odd tick. */
void scope_tick_even(u8 *r){
  st_init();
  if (S->nohop<255) S->nohop++;
  if (!CFG.enable || !CFG.even_hops) return;
  if (!(S->hw_scope || S->hw_meter)) return;
  int tx = (r[0xd]==1);
  int busy = tx || r[0xc]!=2 || (RXDRV[0]&1) || RXDRV[0xa] || (r[8]&2) || (r[8]&8) || (r[9]&0x80);
  if (busy){ S->quiet=0; return; }
  u32 want=want_freq();
  if (want && S->scope_center!=want) return;     /* odd tick recentres first */
  hop_maybe(0,want);
}

static void rx_panels(int force);
static void main_rebuild(void);

static char *utoa_(u32 v,char*p);
void tag_update(void);
int bw_label(char *b);
static int bw_warn(void);
static int tone_short(char *b);
#define C_AMB 0xFFFFAA00u
/* ---------------- D021: live CTCSS/DCS decode -------------------------------------------------------
   The BK4819 has a CTCSS/DCS scanner (REG_51 = 0x300, results in REG_68 / REG_69+6A) that the stock
   firmware only uses in its own tone-scan tool.  While the squelch is open on a channel without an RX
   tone (REG_51 bit 15 clear = tone squelch off), REG_51 is put in scan mode and the result is decoded
   with the stock helpers; when the squelch closes the previous REG_51 value is written back.  Channels
   with an RX tone are left alone (their tone already matched, or audio would be closed): the scanner
   result is still read and shown if the chip reports one (D021 test: does it?).  Never touched while
   transmitting: the stock TX set-up writes REG_51 itself. */
#define CX_RESULT  FN(0xb39e,u32(*)(u32*,u16*))     /* 1 CTCSS (0.1 Hz), 2 DCS (24-bit word), 0 none */
#define DCS_INDEX  FN(0x35498,u32(*)(u32,u32))      /* (word, 2 normal / 3 inverted) -> table index or 0xff */
#define CTCSS_TAB  ((const u16*)0x678e4)            /* 50 standard tones, 0.1 Hz */
#define DCS_TAB    ((const u16*)0x67948)            /* 105 codes, 9-bit value printed in octal */
/* D038/D039: yellow tag when the tone heard is not the channel's RX tone (2026-12-01).  The RX tone is
   in the record at radio[0x144]: byte 0x18 bits 7:6 = 0 none / 1 CTCSS / 2 DCS N / 3 DCS I, low 4 bits +
   byte 0x19 = 0.1 Hz or 9-bit DCS code (stock RX set-up 0x10652).  D038 used the chip's match bits (REG_0C)
   and was yellow on every tone channel on the radio; D039 compares the decoded tone with the record:
   CTCSS within 1 %, DCS through the same canonical form as the decoder (023I = 047N).  On a tone channel the
   scanner reports a tone near the channel's own without scan mode (D021 test 4); if nothing decodes in
   ~0.6 s, REG_51 goes to scan mode (written back when the squelch closes) to find a tone far from it.
   Nothing found after ~1.5 s = "No tone" in yellow.  No RX tone set = never yellow. */
#define DCS_WORD FN(0x97a2,u32(*)(u32,u32))     /* stock: (9-bit code, inverted) -> 23-bit DCS word */
#define TN_CHK 10
static u32 dcs_canon(u32 w,u32 *kind){ u32 i=DCS_INDEX(w,2); *kind=2; if (i>=105){ *kind=3; i=DCS_INDEX(w^0x7fffffu,2); } return i; }
static int tone_same(void){
  u32 t=S->tn_rxtone, v=S->tn_rxval;
  if (t==1){ if (S->tn_kind!=1) return 0; if (v<50) v=CTCSS_TAB[v]; s32 e=(s32)S->tn_val-(s32)v; if (e<0) e=-e; return e*100<=(s32)v; }
  if (S->tn_kind<2) return 0;
  u32 kind, i=dcs_canon(DCS_WORD(v,t==3),&kind);
  return i<105 && kind==S->tn_kind && DCS_TAB[i]==S->tn_val;
}
static int tone_warn(void){ return S->tn_warn==2; }
void tone_tick(int tx){
  if (tx){ S->tn_scan=0; S->tn_rxt=0; return; }     /* stock TX set-up owns REG_51 now */
  if (!S->rx){
    if (S->tn_scan){ S->tn_scan=0; if ((bk_read(0x51)&0xffff)==0x300) bk_write(0x51,S->tn_save); }
    if (S->tn_rxt){ S->tn_rxt=0; S->tn_hold=45; }   /* keep the label ~3 s after the signal drops */
    else if (S->tn_hold && !--S->tn_hold){ S->tn_kind=0; S->dirty=1; }
    return;
  }
  if (S->tn_rxt==0){ S->tn_kind=0; S->tn_hold=0; S->tn_warn=0; S->tn_chk=0; S->dirty=1; }
  if (S->tn_rxt<255) S->tn_rxt++;
  u32 r51=bk_read(0x51)&0xffff; S->tn_r51=(u16)r51;
  if (S->tn_rxt==1){ u8 *r=radio_ptr(); u8 *ch= r? *(u8**)(r+0x144) : 0;
    S->tn_rxtone= ch? ch[0x18]>>6 : 0; S->tn_rxval= ch? (u16)(((ch[0x18]&0xf)<<8)|ch[0x19]) : 0; }
  if (!S->tn_rxtone) S->tn_warn=1;
  if (!(r51&0x8000) && r51!=0x300){ S->tn_save=(u16)r51; bk_write(0x51,0x300); S->tn_scan=1; return; }
  u32 dcs=0; u16 ctc=0; u32 k=CX_RESULT(&dcs,&ctc);
  if (k==1 && ctc>=600 && ctc<=2600){
    u16 v=ctc; s32 best=0x7fff;            /* nearest standard tone within 1 %, else the measured value */
    for (int i=0;i<50;i++){ s32 e=(s32)ctc-CTCSS_TAB[i]; if (e<0)e=-e; if (e*100<=(s32)CTCSS_TAB[i] && e<best){ best=e; v=CTCSS_TAB[i]; } }
    if (S->tn_kind!=1 || S->tn_val!=v){ S->tn_kind=1; S->tn_val=v; S->dirty=1; }
  } else if (k==2){
    u32 kind=2, i=DCS_INDEX(dcs,2); if (i>=105){ kind=3; i=DCS_INDEX(dcs^0x7fffffu,2); }   /* inverted: complement, then normal search */
    if (i<105 && (S->tn_kind!=kind || S->tn_val!=DCS_TAB[i])){ S->tn_kind=(u8)kind; S->tn_val=DCS_TAB[i]; S->dirty=1; }
  }
  if (S->tn_rxtone){                                   /* D039 verdict */
    if (S->tn_kind){ u8 w= tone_same()? 1:2; if (w!=S->tn_warn){ S->tn_warn=w; S->dirty=1; } }
    else if (!S->tn_scan){ if (++S->tn_chk>=TN_CHK && (r51&0x8000)){ S->tn_save=(u16)r51; bk_write(0x51,0x300); S->tn_scan=1; } }
    else if (S->tn_rxt>22 && S->tn_warn!=2){ S->tn_warn=2; S->dirty=1; }
  }
}
/* label text: "CTC 141.3", "DCS 023N", "No tone" (after ~1.5 s of RX with nothing found), else 0.
   Shown as a tag at the right of the receiving VFO panel's top row (2026-11-26), not on the meter. */
int tone_label(char *b){
  char *p=b;
  if (S->tn_rxtone && !S->tn_warn) return 0;          /* D038: RX-tone channel, verdict not in yet */
  if (S->tn_kind==1){ p[0]='C';p[1]='T';p[2]='C';p[3]=' '; p=utoa_(S->tn_val/10,p+4); *p++='.'; *p++='0'+S->tn_val%10; *p=0; }
  else if (S->tn_kind>=2){ u16 v=S->tn_val; p[0]='D';p[1]='C';p[2]='S';p[3]=' '; p[4]='0'+((v>>6)&7); p[5]='0'+((v>>3)&7); p[6]='0'+(v&7);
    p[7]= S->tn_kind==2? 'N':'I'; p[8]=0; p+=8; }
  else if (S->rx && S->tn_rxt>22){ p[0]='N';p[1]='o';p[2]=' ';p[3]='t';p[4]='o';p[5]='n';p[6]='e';p[7]=0; }
  else return 0;
  return 1;
}
/* D031: short form for the waterfall info line (<= 38 px): "C141.3", "D023N", "No tn" */
static int tone_short(char *b){
  if (S->tn_kind==1){ b[0]='C'; char *p=utoa_(S->tn_val/10,b+1); *p++='.'; *p++='0'+S->tn_val%10; *p=0; return 1; }
  if (!tone_label(b)) return 0;
  if (S->tn_kind>=2){ b[0]='D'; for (int i=1;i<6;i++) b[i]=b[i+3]; b[6]=0; }      /* "DCS 023N" -> "D023N" */
  else { b[3]='t'; b[4]='n'; b[5]=0; }                                              /* "No tone" -> "No tn" */
  return 1;
}

/* ---------------- D031: narrow / wide detect --------------------------------------------------------
   No BK4819 register reports the received bandwidth.  The FM demodulator's output level follows the
   deviation, so the peak of the receive audio level while someone talks gives the peak deviation:
   wide (25 kHz) stations peak near 5 kHz, narrow (12.5 kHz) near 2.5 kHz.  Read-only: REG_64 (voice
   amplitude) and REG_6F (AF level) are only read; REG_43 bits 5:4 tell whether the receiving channel is
   set wide (2) or narrow (0), so each mode has its own scale (the chip changes filters and demod gain).
   The peak is held from the moment the squelch opens (after a few ticks of opening transient) until it
   closes; the tag stays ~3 s after RX like the tone tag. */
void bw_tick(int tx){
  S->bw_cyc++;
  if (tx || !S->rx){
    if (S->bw_n){ S->bw_n=0; S->bw_hold=45; if (S->bw_kind!=2){ S->bw_kind=0; S->bw_hold=0; S->dirty=1; } }
    else if (S->bw_hold && !--S->bw_hold){ S->bw_kind=0; S->dirty=1; }
    return;
  }
  if (S->bw_n==0){ S->bw_kind=1; S->bw_hold=0; S->bw_p64=0; S->bw_p6f=0; S->bw_dev=0; S->bw_w=0; S->dirty=1; }
  if (S->bw_n<255) S->bw_n++;
  if (S->bw_n<=CFG.bw_skip) return;
  u32 r43=bk_read(0x43)&0xffff; S->bw_chw=(u8)(((r43>>4)&3)==2);
  if (CFG.bw_diag==2){                  /* D032: AF level, out-of-band noise, glitch: averages over 8 odd ticks (~0.5 s) */
    if (S->bw_w==0){ S->bw_s6f=0; S->bw_s65=0; S->bw_s63=0; }
    S->bw_s6f+=(u16)(bk_read(0x6f)&0x3f); S->bw_s65+=(u16)(bk_read(0x65)&0x7f); S->bw_s63+=(u16)(bk_read(0x63)&0xff);
    if (++S->bw_w>=8){ S->bw_w=0; S->bw_a6f=(u8)(S->bw_s6f/8); S->bw_a65=(u8)(S->bw_s65/8); S->bw_a63=(u8)(S->bw_s63/8); S->bw_kind=2; }
    return;
  }
  u32 a=bk_read(0x64)&0x7fff, b=bk_read(0x6f)&0x3f;
  if (a>S->bw_p64) S->bw_p64=(u16)a;
  if (b>S->bw_p6f) S->bw_p6f=(u16)b;
  u32 pk= CFG.bw_src? S->bw_p6f : S->bw_p64;
  if (pk<CFG.bw_min && !CFG.bw_diag) return;
  u32 dev=pk*(S->bw_chw? CFG.bw_scale_w : CFG.bw_scale_n)/1000; if (dev>999) dev=999;
  S->bw_kind=2; S->bw_dev=(u16)dev;
}
static int bw_wide(void){ return S->bw_dev>CFG.bw_thresh; }
static int bw_warn(void){ return !CFG.bw_diag && S->bw_kind==2 && bw_wide()!=S->bw_chw; }   /* amber: not what the channel is set to */
/* "W 4.6k" / "N 2.2k" / "BW ..." ; calibration build: "<REG_64 peak / 10>/<REG_6F peak>" */
int bw_label(char *b){
  char *p=b;
  if (!S->bw_kind) return 0;
  if (S->bw_kind==1){ p[0]='B';p[1]='W';p[2]=' ';p[3]='.';p[4]='.';p[5]='.';p[6]=0; return 1; }
  if (CFG.bw_diag==2){ u32 k=(S->bw_cyc/30u)%3u;   /* ~2 s each: "6F 41", "65 12", "63 3" */
    p[0]='6'; p[1]= k==0? 'F' : k==1? '5':'3'; p[2]=' '; p=utoa_(k==0? S->bw_a6f : k==1? S->bw_a65 : S->bw_a63,p+3); *p=0; return 1; }
  if (CFG.bw_diag){ p=utoa_(S->bw_p64/10u,p); *p++='/'; p=utoa_(S->bw_p6f,p); *p=0; return 1; }   /* REG_64 peak / 10 (fits 38 px) */
  p[0]= bw_wide()? 'W':'N'; p[1]=' '; p=utoa_(S->bw_dev/10,p+2); *p++='.'; *p++='0'+S->bw_dev%10; *p++='k'; *p=0;
  return 1;
}


#ifdef TEMPEST_CUSTOM_THEME
static void activity_update(void);
#endif

/* called from the radio tick (odd ticks, polls run on even ones); r = radio struct */
void scope_tick(u8 *r){
  st_init(); th_install();
#ifdef TEMPEST_CUSTOM_THEME
  S->custom_scan_radio=(u32)r;
#endif
  if (!CFG.enable) return;
  S->tick++;
  if (S->nohop<255) S->nohop++;
  int tx = (r[0xd]==1);
  { u8 *ch=*(u8**)(r+0x144); S->corr = !ch ? -7 : ((ch[0xf]&3)==3 ? -19 : -25); }
  { u8 rx = !tx && (RXDRV[0]&1); if (rx!=S->rx){ S->rx=rx; S->dirty=1; S->tick=0; } }
  if (S->rebuild){ S->rebuild=0; main_rebuild(); }
  if (S->mkhold && !--S->mkhold) S->wfnew=1;   /* D010: manual marker released after ~5 s */
  int haswin = S->hw_scope || S->hw_meter;
  if (!haswin) { S->quiet=0; return; }

  /* with two VFOs watched, the scope always belongs to the selected VFO */
  u32 want=want_freq();
  /* the meter belongs to the selected VFO only: dual watch alternates the
     receiver between VFOs, so readings taken while parked on the other one
     go to other_dbm (shown on the second-VFO line), and the first ticks after
     any stock frequency change are skipped while the AGC settles */
  if ((u8)tx!=S->txon){ S->txon=(u8)tx; S->dirty=1; S->tick=0; if (!tx) S->txset=0; }
  if (tx) S->txidle=0;
  else if (S->txset && ++S->txidle>30) S->txset=0;   /* PTT pressed but TX never started (~1 s) */
  rx_panels(0);                       /* green panel follows the VFO that receives */
  if (CFG.tone_decode) tone_tick(tx);
  if (CFG.bw_detect) bw_tick(tx);         /* D031 */
  if (CFG.tone_decode || CFG.bw_detect) tag_update();
  if (tx){ S->meter_dbm=-200; S->meter_t=-2000; S->home_dbm=-200; S->quiet=0; S->intx=1; S->dirty=1; }
  else if (S->settle){ S->settle--; }
  else if (S->nohop<=CFG.meter_gap){ if (S->mdue<255) S->mdue++; }  /* receiver still settling after a hop */
  else {
    S->mdue=0;
    s32 d=rssi_dbm();
    if (!want || S->home==want){
      S->home_dbm=(s16)d;
      S->meter_t=smooth_t(S->meter_t,last_tdb(),S->intx || S->meter_dbm<=-200);
      if (S->intx || S->meter_dbm<=-200 || d>S->meter_dbm) S->meter_dbm=(s16)d;
      else S->meter_dbm=(s16)((S->meter_dbm*3+d)/4);   /* fast attack, slow decay */
      S->intx=0;
    } else {
      S->other_t=smooth_t(S->other_t,last_tdb(),S->other_dbm<=-200);
      if (S->other_dbm<=-200 || d>S->other_dbm) S->other_dbm=(s16)d;
      else S->other_dbm=(s16)((S->other_dbm*3+d)/4);
    }
    S->dirty=1;
  }

  int busy = tx || r[0xc]!=2 || (RXDRV[0]&1) || RXDRV[0xa] || (r[8]&2) || (r[8]&8) || (r[9]&0x80);
  if (busy) S->quiet=0; else if (S->quiet<255) S->quiet++;

  if (want && S->scope_center!=want) recentre(want);
  if (!want && S->home && S->scope_center!=S->home){
    if (!S->scope_center || ++S->away>CFG.recentre_ticks) recentre(S->home);
  } else S->away=0;
  u32 ht=CFG.hop_ticks?CFG.hop_ticks:1;
  if ((S->tick%ht)==0) hop_maybe(busy,want);

  u32 rt=CFG.redraw_ticks?CFG.redraw_ticks:1;
  if ((S->tick%rt)==0 && S->dirty){
    S->dirty=0;
    if (S->hw_meter) WM_Invalidate(S->hw_meter);
    if (S->hw_scope && S->hw_scope!=S->hw_meter) WM_Invalidate(S->hw_scope);
  }
  if ((S->tick%rt)==0 && S->wfnew && S->hw_wf){ S->wfnew=0; WM_Invalidate(S->hw_wf); }   /* D009: new row / new centre */
#ifdef TEMPEST_CUSTOM_THEME
  activity_update();
#endif
}


/* ---------------- D020: themes (Radio Setting -> 16 Theme: Stock / Dark / Tactical) -----------------
   Every emWin colour goes through LCD_SetColor (0x46084) / LCD_SetBkColor (0x46014), which call through
   the colour-API pointer at RAM 0x1fffafdc (stock -> flash table 0x6f3a4: SetColor 0x55009, SetBkColor
   0x54f51, SetDrawMode 0x55029).  th_install() points it at TH_API, whose two wrappers recolour each
   colour for the theme before calling the stock functions, so stock menus, the top bar and our own
   screens all follow the theme with no per-screen patches.  Bitmap palettes (icons) go through th_pal
   (0x45c50).  Rules: neutral colours are inverted between the theme's text and background colours
   (white background -> dark, black text -> light; foreground white stays light, it is text on a
   coloured bar); coloured ones are sorted into blue / cyan / green / red / yellow and replaced by the
   theme's dark (background) or medium (foreground) shade of that class.  Output carries a signature in
   bits the RGB565 panel drops (R&7=5, G&3=2, B&7=6), so a colour read back and set again (GUI_GetColor)
   is not mapped twice.  Our code tags colours in the alpha byte: 0xFE = use the background rule even
   via SetColor (fills of backgrounds), 0xFD = final colour, do not touch (waterfall palettes). */
typedef struct { u8 bg[3], fg[3], hi[3]; u8 cb[5][3], cf[5][3]; } theme_t;
static const theme_t THEMES[]={
  { {14,16,20},{215,220,228},{235,240,250},                                   /* Dark */
    {{28,48,92},{30,36,48},{0,84,36},{118,0,0},{100,90,0}},
    {{100,140,225},{0,130,170},{0,150,55},{200,40,40},{190,170,0}} },
  { {22,20,14},{196,186,146},{222,214,176},                                   /* Tactical */
    {{58,68,36},{48,42,28},{34,78,26},{110,34,18},{110,96,30}},
    {{150,138,82},{190,150,40},{84,130,40},{170,60,30},{200,170,60}} },
#ifdef TEMPEST_CUSTOM_THEME
  { {253,246,227},{48,69,75},{255,252,242},                                 /* Solarized Light, deeper text */
    {{31,91,132},{13,109,108},{81,96,3},{170,48,45},{123,80,2}},
    {{32,104,154},{14,105,100},{81,96,3},{177,42,40},{123,80,2}} },
  { {40,44,52},{215,220,229},{248,250,255},                                 /* One Dark */
    {{33,65,100},{29,70,80},{43,90,53},{121,44,60},{119,79,26}},
    {{97,175,239},{86,182,194},{152,195,121},{224,108,117},{229,192,123}} },
  { {40,42,54},{248,248,242},{255,255,255},                                 /* Dracula */
    {{68,54,117},{32,70,83},{27,91,56},{131,42,53},{104,82,28}},
    {{189,147,249},{139,233,253},{80,250,123},{255,85,85},{241,250,140}} },
  { {249,240,224},{52,40,34},{255,250,240},                                 /* Paper */
    {{91,52,36},{57,75,80},{59,79,46},{122,41,48},{104,63,13}},
    {{119,62,40},{39,96,103},{65,92,37},{144,47,58},{128,73,7}} },
#endif
};
#define TH_SIG 0x050206u
#define TH_SIGM 0x070307u
static u32 th_rgb(const u8 *c,u32 k){ return 0xFF000000u|((c[0]*k/255)<<16)|((c[1]*k/255)<<8)|(c[2]*k/255); }
static u32 th_lerp(const u8 *a,const u8 *b,u32 t){   /* a..b, t 0..255 */
  u32 r=0xFF000000u; for (int i=0;i<3;i++) r|=((a[i]*(255-t)+b[i]*t)/255)<<(16-8*i); return r; }
__attribute__((noinline)) u32 th_map(u32 c,int bgp){
  u32 a=c>>24; c|=0xFF000000u;
  if (a==0xFD) return c;
  if (a==0xFE) bgp=1;
#ifdef TEMPEST_CUSTOM_THEME
  if (S->magic!=SMAGIC || (c&TH_SIGM)==TH_SIG) return c;
  u8 palette=theme_palette();
  if (S->status_paint){
    int paper=bgp || c==0xFFFFFFFFu;
    if (custom_active()){
      u32 chosen=color_choice(paper? COLOR_STATUS_BG : COLOR_STATUS_FG,c);
      if (paper && chosen==c) chosen=color_choice(COLOR_BG,c);
      if (chosen!=c) return chosen;
    }
    if (palette){
      c=paper? 0xFFFFFFFFu : 0xFF000000u;
      bgp=paper;
    }
  } else if (custom_active() && active_palette_overrides()){
    u32 rgb=c&0xFFFFFFu, chosen=c;
    if (rgb==0x1E3C8Cu || rgb==0x00B2EDu ||
        (rgb==0x0000FFu && bgp && (S->pg_hwin || !S->hdlg))) chosen=color_choice(COLOR_MENU_BG,c);
    else if (bgp && rgb==0xFFFFFFu) chosen=color_choice(COLOR_BG,c);
    else if (!bgp && !rgb) chosen=color_choice(COLOR_TEXT,c);
    else if (!bgp && rgb==0x6E6E78u) chosen=color_choice(COLOR_DIM,c);
    if (chosen!=c) return ((chosen|0xFF000000u)&~TH_SIGM)|TH_SIG;
  }
  if (!palette || palette>sizeof(THEMES)/sizeof(THEMES[0])) return c;
  const theme_t *t=&THEMES[palette-1];
#else
  if (S->magic!=SMAGIC || !S->theme || S->theme>2) return c;
  if ((c&TH_SIGM)==TH_SIG) return c;            /* already ours */
  const theme_t *t=&THEMES[S->theme-1];
#endif
  u32 r=(c>>16)&255, g=(c>>8)&255, b=c&255, mx=r>g?r:g, mn=r<g?r:g, o;
  if (b>mx) mx=b; if (b<mn) mn=b;
  if (mx-mn<40 || (mx-mn)*3<mx){                /* neutral: white <-> background, black <-> text */
    u32 L=(r*77+g*150+b*29)>>8;
    o = (!bgp && L>=245)? th_rgb(t->hi,255) : th_lerp(t->fg,t->bg,L);
  } else {
    int k;
    if (b==mx) k = g*8>b*5? 1 : 0;              /* cyan / blue */
    else if (g==mx) k = r*8>g*5? 4 : 2;         /* yellow / green */
    else k = g*8>r*5? 4 : 3;                    /* yellow / red */
    o = th_rgb(bgp? t->cb[k] : t->cf[k], (mx+255)/2);
  }
  return (o&~TH_SIGM)|TH_SIG;
}
#define TH_SETCOLOR FN(0x55008,void(*)(u32))
#define TH_SETBK    FN(0x54f50,void(*)(u32))
#define TH_C2I      FN(0x45728,u32(*)(u32))
void th_setcolor(u32 c){ TH_SETCOLOR(th_map(c,0)); }
void th_setbk(u32 c){ TH_SETBK(th_map(c,1)); }
u32 th_pal(u32 c){ return TH_C2I(th_map(c,0)); }       /* 0x45c50: bitmap palette entry -> index */
const u32 TH_API[3]={(u32)th_setcolor, (u32)th_setbk, 0x55029};
#define TH_PTR (*(volatile u32*)0x1fffafdc)
static void th_install(void){ if (TH_PTR!=(u32)TH_API) TH_PTR=(u32)TH_API; }
/* tags for our own drawing (only when a theme is on, so Stock draws exactly as before) */
#ifdef TEMPEST_CUSTOM_THEME
static u32 TBG(u32 c){ return S->theme || custom_active()? (c&0xFFFFFFu)|0xFE000000u : c; }
static u32 TRAW(u32 c){ return S->theme || custom_active()? (c&0xFFFFFFu)|0xFD000000u : c; }
#else
static u32 TBG(u32 c){ return S->theme? (c&0xFFFFFFu)|0xFE000000u : c; }   /* background rule */
static u32 TRAW(u32 c){ return S->theme? (c&0xFFFFFFu)|0xFD000000u : c; }  /* final colour */
#endif

/* ---------------- drawing --------------------------------------------------- */
#define C_BG    0xFFFFFFFFu
#define C_FG    0xFF000000u
#define C_GRID  0xFFB0B0B0u
#define C_SM    0xFF00A000u
#define C_SOVER 0xFFE00000u
#define C_BAR   0xFF1E3C8Cu
#define C_CBAR  0xFF00B2EDu
#define C_EMPTY 0xFFE8E8E8u
#define C_RX    0xFF00A000u

typedef struct { s16 x0,y0,x1,y1; } rect_t;
static void fill(u32 c,int x0,int y0,int x1,int y1){ if(x1<x0||y1<y0)return; GUI_SetColor(c); GUI_FillRect(x0,y0,x1,y1); }
#ifdef TEMPEST_CUSTOM_THEME
#define STATUS_COLORS ((1u<<COLOR_STATUS_BG)|(1u<<COLOR_STATUS_FG)|(1u<<COLOR_BG))
#define STOCK_STATUS_CB FN(0x1beaa,void(*)(void*))
#define STOCK_BUTTON_PAINT FN(0x52a24,void(*)(u32,void*))
#define STOCK_TEXT_PAINT FN(0x53e08,void(*)(u32))
#define STOCK_BITMAP24 FN(0x4e1c8,void(*)(int,int,int,int,const u8*,const void*,int,int))
static int custom_status_colors(void){
  return S->magic==SMAGIC && (theme_palette() ||
    (custom_active() && (active_palette_overrides()&STATUS_COLORS)));
}
/* This stock bitmap method stores inverse alpha followed by a big-endian
   RGB565 index. Match its index-to-color function at 0x45cc4. */
static u16 status_bitmap_index(u32 color){
  return (u16)(((color&0xf8u)<<8)|((color>>5)&0x7e0u)|((color>>19)&0x1fu));
}
void custom_status_bitmap24(int x,int y,int w,int h,const u8 *pixels,const void *palette,int mx,int my){
  if (S->status_paint && custom_status_colors() && pixels && w>0 && w<=16 && h>0 && h<=16){
    u32 fg=theme_palette()? th_map(C_FG,0) : custom_active()? color_choice(COLOR_STATUS_FG,0) : 0;
    u16 ink=status_bitmap_index(fg);
    /* These two stock glyphs have orange edges preblended onto white.
       Their blue component measures the white share of each edge pixel. */
    int blended=(u32)pixels==0x5f700u || (u32)pixels==0x5fe2cu;
    int count=w*h*3;
    u8 adjusted[count];
    for (int i=0;i<count;i+=3){
      u8 alpha=pixels[i];
      u16 color=(u16)((pixels[i+1]<<8)|pixels[i+2]);
      if (!alpha && color==0xffffu) alpha=255;
      else if (!alpha && blended){
        alpha=(u8)(((color&31u)*255u+15u)/31u);
        color=0xfae0u;
      }
      if (fg && alpha!=255) color=ink;
      adjusted[i]=alpha;
      adjusted[i+1]=(u8)(color>>8);
      adjusted[i+2]=(u8)color;
    }
    STOCK_BITMAP24(x,y,w,h,adjusted,palette,mx,my);
    return;
  }
  STOCK_BITMAP24(x,y,w,h,pixels,palette,mx,my);
}
static int status_child(u32 h){
  if (!custom_status_colors() || !S->status_window) return 0;
  u8 *win=ALLOC_LockH(h);
  if (!win) return 0;
  u32 parent=*(const u32*)(win+0x18);  /* WM's parent handle; assigned at 0x4a3f8 */
  ALLOC_UnlockH(&win);
  return parent==S->status_window;
}
void custom_status_cb(void *m){
  u32 event=((u32*)m)[0], h=((u32*)m)[1];
  if (event==0x1d){ st_init(); S->status_window=h; }
  if (event==0x0b && h==S->status_window) S->status_window=0;
  if (event==0x0f && custom_status_colors()){
    u8 saved=S->status_paint;
    S->status_paint=1;
    fill(TRAW(th_map(C_BG,1)),0,0,159,15);
    STOCK_STATUS_CB(m);
    S->status_paint=saved;
    return;
  }
  STOCK_STATUS_CB(m);
}
void custom_status_button(u32 h,void *m){
  u8 saved=S->status_paint;
  if (status_child(h)) S->status_paint=1;
  STOCK_BUTTON_PAINT(h,m);
  S->status_paint=saved;
}
void custom_status_text(u32 h){
  u8 saved=S->status_paint;
  u8 name_saved=S->vfo_name_paint;
  if (status_child(h)) S->status_paint=1;
  S->vfo_name_paint=S->layout==1 && S->hdlg && custom_active() &&
                    h==WM_GetDlgItem(S->hdlg,0x823);
  STOCK_TEXT_PAINT(h);
  S->vfo_name_paint=name_saved;
  S->status_paint=saved;
}
#endif
static void text(const char*s,int x0,int y0,int x1,int y1,int al){ rect_t r={x0,y0,x1,y1}; GUI_DispStrRect(s,&r,al,0); }
#ifdef TEMPEST_CUSTOM_THEME
#define STOCK_TEXT_DRAW FN(0x4138c,void(*)(const char*,const rect_t*,int,int,int))
#define GUI_CharWidth FN(0x41d10,int(*)(u32))
#define GUI_NextChar FN(0x43010,u32(*)(const char**))
#define FONT_NAME24 ((const u8*)0x6edc0u)
#define FONT_NAME20 ((const u8*)0x6ca78u)
typedef struct { u8 width, advance, stride, pad; const u8 *pixels; } name_glyph_t;
typedef struct name_props { u16 first, last; const name_glyph_t *glyphs; const struct name_props *next; } name_props_t;

static void name_ink(const char *line,const u8 *font,int *top,int *end){
  const name_props_t *props=*(const name_props_t *const*)(font+28);
  int height=font[24];
  *top=height; *end=0;
  while (*line){
    u32 ch=GUI_NextChar(&line);
    const name_props_t *range=props;
    while (range && (ch<range->first || ch>range->last)) range=range->next;
    if (!range){ *top=0; *end=height; return; }
    const name_glyph_t *glyph=&range->glyphs[ch-range->first];
    const u8 *pixels=glyph->pixels;
#ifdef TEMPEST_FONT_BANK
    pixels=custom_font_bitmap(pixels);
#endif
    for (int y=0;y<height;y++){
      u8 ink=0;
      for (int i=0;i<glyph->stride;i++) ink|=*pixels++;
      if (ink){ if (y<*top) *top=y; if (y>=*end) *end=y+1; }
    }
  }
  if (!*end) *top=0;
}

/* Center two lines by their visible pixels, with a two-pixel gap. */
static int draw_wrapped_name(const char *name,const rect_t *r,const u8 *font){
  int width=r->x1-r->x0+1, height=r->y1-r->y0+1;
  int total=0;
  for (const char *p=name;*p;) total+=GUI_CharWidth(GUI_NextChar(&p));
  if (total<=width) return 0;

  const char *split=0, *rest=0, *p=name;
  int left=0, best=0x7fff, word=0;
  while (*p){
    const char *start=p;
    u32 ch=GUI_NextChar(&p);
    int advance=GUI_CharWidth(ch);
    left+=advance;
    if (!*p) break;
    int space=ch==' ', first=left-(space?advance:0), second=total-left;
    int difference=first-second;
    if (difference<0) difference=-difference;
    if (first>0 && first<=width && second<=width &&
        ((space && !word) || (space==word && difference<best))){
      split=space? start : p; rest=p; best=difference; word=space;
    }
  }
  char first[36];
  if (!split || split-name>=sizeof(first)) return 0;
  int count=split-name;
  for (int i=0;i<count;i++) first[i]=name[i];
  first[count]=0;
  while (*rest==' ') rest++;
  const u8 *face=font;
  for (;;){
    int top1,end1,top2,end2;
    name_ink(first,face,&top1,&end1);
    name_ink(rest,face,&top2,&end2);
    int ink_height=end1-top1+2+end2-top2;
    if (ink_height<=height){
      int y=r->y0+(height-ink_height)/2;
      GUI_SetFont(face);
      text(first,r->x0,y-top1,r->x1,y-top1+face[25]-1,2);
      y+=end1-top1+2;
      text(rest,r->x0,y-top2,r->x1,y-top2+face[25]-1,2);
      GUI_SetFont(font);
      return 1;
    }
    if (face[24]==16) return 0;
    face=face[24]==24? FONT_NAME20 : FONT16;
#ifdef TEMPEST_TYPEFACE
    face=custom_typeface_face(face);
#endif
  }
}

void custom_vfo_name_draw(const char *name,const rect_t *r,int align,int wrap,int rotation){
  if (S->vfo_name_paint && name){
    const u8 *font=GUI_SetFont(0);
    if (font && *(const u32*)font==0x402a5u && (font[24]==24 || font[24]==20) &&
        draw_wrapped_name(name,r,font)) return;
  }
  STOCK_TEXT_DRAW(name,r,align,wrap,rotation);
}
#endif
static char *utoa_(u32 v,char*p){ char t[12];int n=0; do{t[n++]='0'+v%10;v/=10;}while(v); while(n)*p++=t[--n]; *p=0; return p; }

static int dbm_x(s32 d,int w){ /* S-meter: S1(-141) .. S9+40(-53) */
  s32 v=d+141; if(v<0)v=0; if(v>88)v=88; return (int)(v*w/88);
}
/* label from 0.1-dB value: below S9 one decimal (S5.3, 1 S-unit = 6 dB), from S9 up whole dB (S9+12) */
static void sname_t(s32 t,char*o){
  if (t<=-1990){ o[0]='-';o[1]='-';o[2]=0;return; }
  o[0]='S';
  if (t<-930){ s32 v=t+1470; if(v<0)v=0; v/=6; if(v>89)v=89; o[1]='0'+v/10; o[2]='.'; o[3]='0'+v%10; o[4]=0; }
  else { o[1]='9'; s32 over=(t+930)/10; if(over<1){o[2]=0;return;} o[2]='+'; utoa_((u32)over,o+3); }
}

static u32 panel_bg(void){
  u32 c=C_BG;
  if (S->layout>=1) return C_BG;     /* watch view / 3-VFO: meter has its own white row (D047: single VFO too, the card starts below it) */
  if (S->hdlg){ u32 h=WM_GetDlgItem(S->hdlg,0x85b);
    if (h){ u8 *p=ALLOC_LockH(h); if (p){ c=*(u32*)(p+0x38); ALLOC_UnlockH(&p);} } }
  return c|0xFF000000u;
}
static u32 th_mix(u32 bg,u32 fg);
static u32 lum(u32 c){ return ((c>>16)&255)*3+((c>>8)&255)*6+(c&255); }   /* 0..2550 */
static u32 mix(u32 a,u32 b){ /* 3/4 a + 1/4 b */
  u32 r=0xFF000000u; for (int s=0;s<24;s+=8){ u32 x=((a>>s)&255)*3+((b>>s)&255); r|=((x/4)&255)<<s; } return r; }
/* D020: empty meter bar = mix of the themed background and text colours */
static u32 th_mix(u32 bg,u32 fg){ return S->theme? TRAW(mix(th_map(bg,1),th_map(fg,0))) : mix(bg,fg); }

/* ---- transmit strip: replaces the meter while PTT is held (no SWR hardware on this radio) ----
   power level from the channel record (byte 0x0f bits 3-2: 0 L, 1 M, 2 H), battery voltage from the
   stock battery ADC result buffer (ch3, V = raw*3.288/4096*302/82, same as the stock battery task),
   and the raw 12-bit value of ADC ch2, which the stock firmware samples but never uses (test). */
#define ADCBUF ((volatile u16*)0x1fffb61c)       /* [2] ch2 (unused), [3] ch3 battery, [4] ch4 detect */
static u32 tx_pw(void){ u8 *r=radio_ptr(); u8 *ch=r? *(u8**)(r+0x144):0; return ch? (ch[0xf]>>2)&3 : 3; }
/* TX power bar: L ~1 W at 1/4, M (wattage not measured on the HA1G) at 1/2, H 5 W full scale */
static int tx_x(u32 pw,int bw){ return pw==0? bw/4 : pw==1? bw/2 : bw; }
static const char *tx_name(u32 pw){ return pw==0?"1W": pw==1?"M": pw==2?"5W":"?"; }
static void batt_text(char *p){ u32 mv=(u32)ADCBUF[3]*2956u/1000u; p=utoa_(mv/1000,p); *p++='.';
  *p++=(char)('0'+(mv/100)%10); *p++=(char)('0'+(mv/10)%10); *p++='V'; *p=0; }

/* letter of the VFO whose RX frequency is the receiver's current (home) frequency, 0 if none */
static char home_letter(void){
  u8 *rp=radio_ptr(); if (!rp || !S->home) return 0;
  u8 n=VFOLIST[0]; if (n>3) n=3;
  for (u8 i=0;i<n;i++){ u32 id=VFOLIST[3+i]&3; if (rd32(rp+id*40+0xd5)==S->home) return (char)('A'+id); }
  return 0;
}

/* selected VFO's letter, drawn right after the S-meter bar (bar ends x121, widest S value
   "S9+40" is right-aligned so it starts ~x130; scale labels/RX badge are below y8).
   D016: shown in 2/3-VFO too (empty space there) using dark text on the white top strip;
   single-VFO keeps the panel-coloured letter on a white card. */
static void vfo_card(u32 bg){
  u8 *st=settings_ptr(); if (!st) return;
  char b[2]; b[0]='A'+((st[0x49]>>2)&3); b[1]=0;
  if (b[0]>'C') return;
  fill(S->layout>=1? TBG(0xFFFFFFFFu) : 0xFFFFFFFFu,122,0,128,7);   /* D020: card = strip background in 2/3-VFO */
  GUI_SetFont(FONT8); GUI_SetTextMode(2);
  GUI_SetColor(S->layout>=1 ? C_FG : TBG(bg));   /* D047: dark letter on the strip in every view */
  text(b,123,0,128,7,2);
}

__attribute__((minsize)) static void draw_meter(int w){
  int bw = w-40;               /* bar width */
  int bx = 2, by0 = 1, by1 = 5;   /* bar y1-5, ticks y6, scale numbers y8-15 (1 px gap) */
  s32 d=S->meter_dbm, mt=S->meter_t;
  char vl=0;
  if (S->layout>=2 && S->rx){        /* 2/3 VFOs: while receiving, show the VFO that receives */
    vl=home_letter(); u32 want=want_freq();
    if (want && S->home!=want){ d=S->other_dbm; mt=S->other_t; }
  }
  int x = d<=-199?0:dbm_x(d,bw);
  int x9 = dbm_x(-93,bw);
  u32 bg = panel_bg();
  u32 fg = lum(bg)<1100 ? 0xFFFFFFFFu : C_FG;
  if (S->txon){                      /* transmit: same bar, solid red to the power level */
    u32 pw=tx_pw(); int x=tx_x(pw,bw);
    if (S->layout>=1) fill(TBG(C_BG),0,0,w-1,15);
    fill(th_mix(bg,fg),bx,by0,bx+bw-1,by1);
    fill(C_SOVER,bx,by0,bx+x-1,by1);
    int t1=bx+bw/4, t2=bx+bw/2, t3=bx+bw-1;
    fill(fg,t1,by1+1,t1,by1+1); fill(fg,t2,by1+1,t2,by1+1); fill(fg,t3,by1+1,t3,by1+1);
    GUI_SetFont(FONT8); GUI_SetTextMode(2); GUI_SetColor(fg);
    text("1W",t1-10,8,t1+10,15,2); text("M",t2-6,8,t2+6,15,2); text("5W",t3-20,8,t3+1,15,1);
    char b[10]; batt_text(b); text(b,w-38,0,w-1,10,1);
    fill(C_SOVER,w-24,8,w-2,15); GUI_SetColor(0xFFFFFFFFu); text("TX",w-24,8,w-2,15,2);
    vfo_card(bg);
    return;
  }
#ifdef TEMPEST_CUSTOM_THEME
  if (custom_meter_hidden()){
    if (S->hw_wf) fill(TBG(C_BG),0,0,w-1,15);
    return;
  }
#endif
  if (S->layout>=1) fill(TBG(C_BG),0,0,w-1,15);   /* D047: plain strip in the single-VFO view too */
  fill(th_mix(bg,fg),bx,by0,bx+bw-1,by1);
  if (x>0){
    fill(C_SM,bx,by0,bx+(x<x9?x:x9)-1,by1);
    if (x>x9) fill(C_SOVER,bx+x9,by0,bx+x-1,by1);
  }
  {
    static const s8 tk[]={1,3,5,7,9};
    GUI_SetFont(FONT8); GUI_SetTextMode(2);
    char b[8];
    for (int i=0;i<5;i++){ int tx=bx+dbm_x(-141+(tk[i]-1)*6,bw); fill(fg,tx,by1+1,tx,by1+1);
      b[0]='0'+tk[i]; b[1]=0; GUI_SetColor(fg); text(b,tx-4,8,tx+4,15,2); }
    int t20=bx+dbm_x(-73,bw), t40=bx+dbm_x(-53,bw)-1;
    fill(fg,t20,by1+1,t20,by1+1); fill(fg,t40,by1+1,t40,by1+1);
    GUI_SetColor(fg); text("+20",t20-11,8,t20+11,15,2); text("+40",t40-22,8,t40+1,15,1);
    sname_t(d<=-199?-2000:mt,b); GUI_SetColor(fg); text(b,w-38,0,w-1,10,1);
    if (S->rx){ fill(C_RX,w-24,8,w-2,15); GUI_SetColor(0xFFFFFFFFu);
      b[0]='R'; b[1]='X'; b[2]=vl; b[3]=0; text(b,w-24,8,w-2,15,2); }
    vfo_card(bg);
  }
}

/* bars from row y0 to y1, labels on row ly..ly+8 (D009: also used at the top of the waterfall) */
#define w 160
__attribute__((minsize)) static void draw_scope(int y0,int y1,int ly){
  int h=npts(), n=2*h+1;
  int bw = w/n; if (bw<2) bw=2;
  int tot=bw*n, x0=(w-tot)/2;
  int H=y1-y0+1, hgt=ly+9;
  fill(TBG(C_BG),0,y0,w-1,ly? ly+8 : y1);   /* D026: ly 0 = bars only, no label row (waterfall) */
  s32 fl=CFG.floor_dbm, tp=CFG.top_dbm; if (tp<=fl) tp=fl+1;
  for (int i=0;i<n;i++){
    s32 d=S->dbm[i];
    int bh = d<=-199 ? 0 : (int)((d-fl)*H/(tp-fl));
    if (d>-199 && bh<1) bh=1;
    if (bh>H) bh=H;
    int bx=x0+i*bw, bx1=bx+bw-2; if (bw<3) bx1=bx;
    fill(C_EMPTY,bx,y0,bx1,y1-bh);
    if (bh) fill(i==h?C_CBAR:C_BAR,bx,y1-bh+1,bx1,y1);
  }
  if (ly){
    char b[16],*p; u32 sp=(u32)h*step_hz()/100;  /* in 0.1 kHz */
    GUI_SetFont(FONT8); GUI_SetTextMode(2); GUI_SetColor(C_FG);
    b[0]='-'; p=utoa_(sp/10,b+1); if (sp%10){*p++='.';*p++='0'+sp%10;} *p++='k'; *p=0;
    text(b,0,hgt-9,50,hgt-1,0); b[0]='+'; text(b,w-51,hgt-9,w-1,hgt-1,1);
    u32 f=S->scope_center;
    if (f){ p=utoa_(f/1000000,b); *p++='.'; u32 k=(f/1000)%1000; *p++='0'+k/100; *p++='0'+(k/10)%10; *p++='0'+k%10; *p=0;
      text(b,40,hgt-9,w-41,hgt-1,2); }
  }
}
#undef w

/* D009 waterfall page over the panels (dialog y16..111): D026: info line y0-9, live bars y10-25, 70 history rows y26-95
   (newest on top), span labels.  Equal neighbouring cells are drawn as one rectangle. */
static const u32 WF_PAL[3][8]={{0xFF000028u,0xFF001E8Cu,0xFF005ADCu,0xFF00BEE6u,0xFF78E678u,0xFFFAE600u,0xFFFF8C00u,0xFFFF1E00u},
  {0xFF000000u,0xFF000E3Cu,0xFF00286Eu,0xFF005F78u,0xFF37783Cu,0xFF8C7D00u,0xFF965000u,0xFF961400u},   /* D020 Dark */
  {0xFF080804u,0xFF1C220Eu,0xFF2E4616u,0xFF506E1Eu,0xFF829628u,0xFFBEAA32u,0xFFDC9628u,0xFFEBD78Cu}};  /* D020 Tactical: olive to amber */
/* D034: "146.52000" (5 decimals, as the waterfall has shown since D009) */
__attribute__((minsize,noinline)) static void fmt_f(u32 f,char *b){
  char *p=utoa_(f/1000000,b); *p++='.'; u32 k=f%1000000/10; for (u32 i=10000;i;i/=10) *p++=(char)('0'+k/i%10); *p=0;
}
__attribute__((minsize)) static void draw_wf(void){
  char b[12],*p; int h=npts(), n=2*h+1, bw=160/n, x0=(160-bw*n)/2;
  if (S->mk>=n) S->mk=(u8)h;
  u32 f=S->scope_center? S->scope_center+(u32)(((s32)S->mk-h)*(s32)step_hz()) : 0;   /* D010: marker frequency */
  /* D026: one 10 px info line (stock selected-panel blue, themed).  D034: tuned (home) frequency on the left
     in cyan like the centre bar, marker frequency on the right in white, and while receiving the CTCSS/DCS
     tag (full "CTC 141.3" / "DCS 023N" as on the VFO panels) in green in the middle; span labels dropped. */
  fill(TBG(0xFF0000FFu),0,0,159,9);
  GUI_SetFont(FONT8); GUI_SetTextMode(2);
  if (S->scope_center){ fmt_f(S->scope_center,b); GUI_SetColor(0xFF78E1FFu); text(b,1,1,52,9,0); }
  if (f){ fmt_f(f,b); GUI_SetColor(0xFFFFFFFFu); text(b,107,1,159,9,1); }
  { char t[16];
    if (!S->txon && tone_label(t)){ int y=tone_warn(); fill(y? C_AMB : C_RX,53,0,106,9); GUI_SetColor(y? 0xFF000000u : 0xFFFFFFFFu); text(t,53,1,106,9,2); } }
  draw_scope(10,25,0);
  for (int t=0;t<3;t++){ int mx=x0+S->mk*bw+1; fill(0xFFE00000u,mx-2+t,10+t,mx+2-t,10+t); }   /* D010: red marker triangle */
  fill(TBG(C_BG),0,26,x0-1,95); fill(TBG(C_BG),x0+bw*n,26,159,95);
  for (int r=0;r<WF_ROWS;r++){
    const u8 *row=WF+((S->wfhead+WF_ROWS-r)%WF_ROWS)*NMAX;
    for (int i=0,j;i<n;i=j){ for (j=i+1;j<n && row[j]==row[i];j++);
#ifdef TEMPEST_CUSTOM_THEME
      u8 palette=theme_palette();
      fill(TRAW(WF_PAL[palette<3? palette : 1][row[i]&7]),x0+i*bw,26+r,x0+j*bw-1,26+r);
#else
      fill(TRAW(WF_PAL[S->theme<3? S->theme : 0][row[i]&7]),x0+i*bw,26+r,x0+j*bw-1,26+r);
#endif
    }
  }
}

typedef struct { s32 MsgId; u32 hWin; u32 hSrc; void *p; } wmmsg_t;

__attribute__((minsize)) static void cb_win(wmmsg_t *m){
  if (m->MsgId==0x0f){            /* WM_PAINT */
    if (m->hWin==S->hw_meter) draw_meter(160);
    if (m->hWin==S->hw_wf) draw_wf();
    if (m->hWin==S->hw_scope){
      if (!S->scope_off){ int hg=S->layout>=2?27:30; draw_scope(0,hg-10,hg-9); }
      else if (S->layout>=2) fill(TBG(C_BG),0,0,159,26);   /* D008: hide the stock Menu/Exit bar under it */
    }
    return;
  }
  if (m->MsgId==0x0b){            /* WM_DELETE */
    if (m->hWin==S->hw_meter){ S->hw_meter=0; S->hdlg=0; }
    if (m->hWin==S->hw_scope) S->hw_scope=0;
    if (m->hWin==S->hw_wf) S->hw_wf=0;
  }
  WM_DefaultProc(m);
}

static void wf_show(void);
#ifdef TEMPEST_CUSTOM_THEME
static void repaint_custom_vfos(void);
static void paint_card_backdrop(void);
#endif
/* replaces the main-screen dialog callback pointer */
void dlg_hook(wmmsg_t *m){
  DLG_MainCb(m);
#ifdef TEMPEST_CUSTOM_THEME
  if (m->MsgId==0x0f && S->hdlg==m->hWin && S->layout>=1 && S->layout<=3 && floating_cards())
    paint_card_backdrop();
#endif
  if (m->MsgId!=0x1d || !CFG.enable) return;     /* WM_INIT_DIALOG */
  st_init(); scope_load(); th_install();
  u8 lay=MAINDLG[0];
  u32 ctx=*(volatile u32*)(MAINDLG+8);
  if (ctx){ u8 *radio=*(u8**)(ctx+4); if (radio && (radio[0xa]&0x40)) return; }
  S->layout=lay; S->hw_meter=0; S->hw_scope=0; S->hw_wf=0; S->hdlg=m->hWin; S->rxslot=0xff; S->hw_tag=0; S->tag_slot=0xff;
  if (lay==1){
    S->hw_meter=WM_CreateChild(0,0,160,16,m->hWin,3,(void*)cb_win,0);  /* SHOW|HASTRANS */
    S->hw_scope=WM_CreateChild(0,82,160,30,m->hWin,3,(void*)cb_win,0);
  } else if (lay==3 || (lay==2 && CFG.watch_view)){
    /* 2- and 3-VFO views: full meter on top (y0, same place as the single-VFO screen), panels re-laid out
       to y16..84 (2 VFOs: build_scope.py, 34/35 px; 3 VFOs: build_vfo3.py, 23 px each), labelled scope y85 */
    u32 meter_flags=2;
#ifdef TEMPEST_CUSTOM_THEME
    if (custom_meter_hidden()) meter_flags=3;   /* TX can still paint over reclaimed space */
#endif
    S->hw_meter=WM_CreateChild(0,0,160,16,m->hWin,meter_flags,(void*)cb_win,0);
    if (!S->scope_off)                       /* D008/D011: scope off: cards fill the area, no scope window */
      S->hw_scope=WM_CreateChild(0,85,160,27,m->hWin,3,(void*)cb_win,0);
  }
  if (lay!=1) S->wf=0;                         /* D034: waterfall only in the single-VFO view */
  { u32 t=*(volatile u32*)0x1fff94a0;          /* D036: xTickCount; lower than at the last init = the radio restarted */
    if (t<S->boot_t){ S->wf=0; S->mkhold=0; }  /* (RAM state survives a reset): power-on always starts with bars */
    S->boot_t=t; }
  if (S->hw_meter) wf_show();                  /* D009: waterfall page if it was on */
#ifdef TEMPEST_CUSTOM_THEME
  S->hw_activity=0;
  repaint_custom_vfos();
#endif
  S->dirty=1;
}

/* the stock "receiving" info card (Name/Freq/RSSI) from the standby module:
   skipped while the S-meter strip is on screen, the strip shows RX instead */
void popup_hook(u32 a0,u32 a1,u32 a2,u32 a3,u32 a4){
  st_init();
  if (CFG.enable && (S->hw_meter || S->hw_scope)){ S->dirty=1; return; }
  RxPopup(a0,a1,a2,a3,a4);
}


/* D009: waterfall window over the panels of the main screen (opaque, so the stock widgets under it are
   not drawn); deleted again when the waterfall is turned off.  Keys stay with the stock main screen, so
   Up/Down/knob tune as usual and the waterfall follows (recentre). */
#define WM_DeleteWin FN(0x4a15c,void(*)(u32))     /* deferred delete, as GUI_EndDialog uses it */
#ifdef TEMPEST_CUSTOM_THEME
static int activity_wanted(void){
  return custom_active() && (S->custom_display&DISPLAY_TAKEOVER) && S->hdlg && (S->rx || S->txon);
}
static const char *activity_tone(const u8 *record,int tx,char *label){
  /* Match the stock radio setup. Reverse swaps RX and TX fields.
     Talk Around transmits with the RX field and leaves reception alone. */
  int tx_field=tx? !(record[0x1e]&0x18) : (record[0x1e]&0x08)!=0;
  const u8 *tone=record+(tx_field? 0x1b : 0x18);
  u8 kind=tone[0]>>6;
  u16 value=((tone[0]&0xf)<<8)|tone[1];
  if (kind==1){
    if (value<50) value=CTCSS_TAB[value];
    label[0]='P'; label[1]='L'; label[2]=' ';
    char *p=utoa_(value/10,label+3);
    *p++='.'; *p++='0'+value%10; *p=0;
  } else if (kind){
    label[0]='D'; label[1]='P'; label[2]='L'; label[3]=' ';
    label[4]='0'+((value>>6)&7); label[5]='0'+((value>>3)&7); label[6]='0'+(value&7);
    label[7]=kind==2? 'N' : 'I'; label[8]=0;
  } else return "No tone";
  return label;
}

static void activity_cb(wmmsg_t *m){
  if (m->hWin==S->hw_activity){
    if (m->MsgId==0x0b) S->hw_activity=0;
    if (m->MsgId==0x0f){
      u8 *r=radio_ptr();
      if (!r) return;
      int tx=S->txon;
      u8 v=(tx && S->txset)? S->txvfo : SELSLOT<3? VFOLIST[3+SELSLOT]&3 : 0;
      char home=tx? 0 : home_letter();
      if (home) v=(u8)(home-'A');
      if (v>2) v=0;
      char channel[13], band[6]="VFO A";
      band[4]+=v;
      int n=0;
      if (r[0xb4+6*v]!=2){
        const u8 *name=r+0xc5+40*v;
        while (n<12 && name[n]>=32 && name[n]<127){ channel[n]=name[n]; n++; }
      }
      channel[n]=0;
      u32 bg=tx? 0xFFC80000u : color_choice(COLOR_RX_BG,C_RX);
      u32 fg=tx? C_BG : color_choice(COLOR_RX_FG,C_BG);
      fill(bg>>24==0xFD? bg : TBG(bg),0,0,159,111);
      GUI_SetTextMode(2); GUI_SetColor(fg);
      const char *name=n? channel : band;
      const rect_t name_box={4,6,155,67};
      GUI_SetFont(FONT_NAME24);
      if (!draw_wrapped_name(name,&name_box,GUI_SetFont(0)))
        GUI_DispStrRect(name,&name_box,14,0);

      GUI_SetFont(FONT10);
      if (tx){
        u32 power=tx_pw();
        text(power==0? "LOW POWER" : power==1? "MID POWER" : power==2? "HIGH POWER" : "",
             4,72,155,85,14);
      } else if (S->home){
        char freq[12]; fmt_f(S->home,freq);
        text(freq,4,72,155,85,14);
      }
      const u8 *record=*(const u8* const*)(r+0x144);
      if (record){
        char label[12];
        GUI_SetFont(FONT16);
        text(activity_tone(record,tx,label),4,88,155,105,14);
      }
      return;
    }
  }
  WM_DefaultProc(m);
}
static void activity_update(void){
  if (activity_wanted()){
    if (!S->hw_activity) S->hw_activity=WM_CreateChild(0,0,160,112,S->hdlg,2,(void*)activity_cb,0);
    else if ((S->tick&3u)==0) WM_Invalidate(S->hw_activity);
  } else if (S->hw_activity){
    u32 h=S->hw_activity;
    S->hw_activity=0;
    WM_DeleteWin(h);
  }
}
#endif
__attribute__((minsize)) static void wf_show(void){
  if (S->hw_wf){ WM_DeleteWin(S->hw_wf); S->hw_wf=0; }
  if (S->wf && !S->scope_off && S->hdlg && S->hw_meter){ S->hw_wf=WM_CreateChild(0,16,160,96,S->hdlg,2,(void*)cb_win,0); S->wfnew=1; }
}
static void scope_set_off(u8 off);
/* D034: '#' display cycle (stock 0x16c28: single -> 2 VFOs -> 3 VFOs) is ignored while the waterfall is
   shown, so the waterfall stays a single-VFO page.  Called from hash_glue; nonzero = swallow the key. */
/* D036: ev 4 (release after a long press) goes to stock, which returns 1 there without acting */
__attribute__((minsize)) u32 hash_block(u32 ctx){ st_init(); return CFG.enable && S->hw_wf && (*(volatile u16*)(ctx+0xc)>>8)!=4; }
/* D010: standby-screen keys (0x14fe2 calls this instead of the stock handler 0x14bec).  While the
   waterfall is shown: Up/Down move the marker (held ~5 s), Menu = Go: in frequency mode the VFO is stepped
   with the stock Up/Down handling until it is within half a step of the marker frequency. */
#define STBY_KEY FN(0x14bec,u32(*)(u32))
#define CUR_VFO  FN(0x3526a,u8*(*)(u8*,u32))
__attribute__((minsize)) u32 wf_key(u32 ctx){
  st_init();
  volatile u16 *k=(volatile u16*)(ctx+0xc); u32 c=*k&0xff, ev=*k>>8;
  if (!S->hw_wf || (c!=4 && c!=7 && c!=8 && c!=9)) return STBY_KEY(ctx);
  /* D016: if a keypad frequency entry is in progress (stock input sub-handler active,
     byte 0x1fff9855 nonzero), let Menu fall through to stock so it confirms/tunes the
     typed frequency instead of jumping to the waterfall marker. */
  if (c==4 && *(volatile u8*)0x1fff9855u) return STBY_KEY(ctx);
  int h=npts();
  if (c==9){                           /* D016/D017: top knob moves the marker in frequency mode */
    u8 *rp=radio_ptr(); if (!rp) return STBY_KEY(ctx);
    u8 v=CUR_VFO(rp,0xff)[2];
    if (rp[v*6+0xb4]!=2) return STBY_KEY(ctx);     /* channel mode: knob changes channels as usual */
    /* D017: match stock's own knob decode at 0x14b96 - event 5 = up (+1), any other event = down (-1).
       D016 wrongly required event 4 for down, so down was swallowed (only up worked) and the first
       turns felt dead until an event 5 happened to arrive. */
    int m=S->mk+(ev==5? 1 : -1); if (m>=0 && m<=2*h) S->mk=(u8)m;
    S->mkhold=75; S->wfnew=1; return 0;            /* hold ~5 s so Menu can tune; edge-stop, no retune */
  }
  if (ev!=3) return 0;
  if (c!=4){ int m=S->mk+(c==7? 1 : -1); if (m>=0 && m<=2*h) S->mk=(u8)m; S->mkhold=75; S->wfnew=1; return 0; }
  u8 *rp=radio_ptr(); if (!rp || !S->scope_center) return 0;
  u8 v=CUR_VFO(rp,0xff)[2];
  if (rp[v*6+0xb4]!=2) return 0;                    /* channel mode: no retune */
  u32 tgt=S->scope_center+(u32)(((s32)S->mk-h)*(s32)step_hz()), st=0; u16 sv=*k;
  for (int i=0;i<100;i++){
    u32 f=rd32(rp+v*40+0xd5); s32 d=(s32)(tgt-f); u32 ad=(u32)(d<0? -d : d);
    if (!d || (st && ad*2<=st)) break;
    *k=(u16)(0x300|(d>0? 7 : 8)); STBY_KEY(ctx);
    u32 g=rd32(rp+v*40+0xd5); if (g==f) break;
    st= g>f? g-f : f-g;
  }
  *k=sv; S->mkhold=0;
  return 0;
}
/* long press 0 / Band Scope side key: Bars -> Waterfall -> Off -> Bars.  D034: the waterfall only in the
   single-VFO view (layout 1); the 2- and 3-VFO views cycle Bars -> Off -> Bars */
__attribute__((minsize)) static void scope_cycle(void){
  scope_load();
  if (S->scope_off){ scope_set_off(0); return; }
  if (!S->wf && S->layout==1){ S->wf=1; wf_show(); return; }
  scope_set_off(1);
}
static void scope_set_off(u8 off){
  if (off && S->wf){ S->wf=0; wf_show(); }
  if (S->scope_off==off) return;
  S->scope_off=off;
#ifdef TEMPEST_CUSTOM_THEME
  if ((S->layout>=2 || hide_main_bar()) && S->hdlg) S->rebuild=1;
#else
  if ((S->layout>=2 || S->sk_hide) && S->hdlg) S->rebuild=1;
#endif   /* D008/D011: 2/3-VFO cards change size with the scope (D044: 1 VFO too while the soft-key bar is hidden) */
  if (off) scope_reset();
  scope_save();
  if (S->hw_scope) WM_Invalidate(S->hw_scope);
}

/* ---------------- receiving panel turns green (2- and 3-VFO views) -------------------------------- */
#define WIN_SetBkColor   FN(0x44f0e,void(*)(u32,u32))
#define TEXT_SetColor    FN(0x48756,void(*)(u32,u32))
#define PANEL_IDS ((const u32*)0x5a25c)       /* 13 widget groups x 3 panel slots (stock fill's id table) */
#define C_PSEL  0xFF0000FFu                   /* stock: selected panel blue, white text; others white, black text */
#define C_TXP   0xFFC80000u                   /* D003: transmitting panel red, white text */
static void panel_paint(u8 slot,int kind){   /* kind 0 stock colours, 1 green (RX), 2 red (TX) */
  if (!S->hdlg || slot>2) return;
  int sel = (slot==SELSLOT);
  u32 bg = kind==2? C_TXP : kind? C_RX : sel? C_PSEL : 0xFFFFFFFFu;
  u32 fg = (kind||sel)? 0xFFFFFFFFu : 0xFF000000u;
#ifdef TEMPEST_CUSTOM_THEME
  if (custom_active()){
    u32 color=bg;
    if (kind==1){
      color=color_choice(COLOR_RX_BG,bg);
      fg=color_choice(COLOR_RX_FG,fg);
    }
    else if (!kind){
      u8 v=slot<VFOLIST[0]? VFOLIST[3+slot]&3 : slot;
      if (v<3) color=color_choice(COLOR_VFO_A_BG+2*v,bg);
      if (sel) color=color_choice(COLOR_SELECTED_BG,color);
      if (color!=bg) fg=TRAW(lum(color)<1200? C_BG : C_FG);
      if (v<3) fg=color_choice(COLOR_VFO_A_FG+2*v,fg);
    }
    bg=color;
  }
#endif
  u32 h=WM_GetDlgItem(S->hdlg,0x85b+slot); if (h) WIN_SetBkColor(h,bg);
  for (int g=0;g<13;g++){ u32 t=WM_GetDlgItem(S->hdlg,(int)PANEL_IDS[g*3+slot]); if (t) TEXT_SetColor(t,fg); }
}
__attribute__((minsize)) static u8 rx_slot(u8 *col){
  *col=1;
  if (S->layout<2){
#ifdef TEMPEST_CUSTOM_THEME
    if (S->layout==1 && S->rx && !S->txon && custom_active() &&
        (active_palette_overrides()&((1u<<COLOR_RX_BG)|(1u<<COLOR_RX_FG)))) return 0;
#endif
    return 0xff;
  }
  if (S->txon){                          /* D003: the transmitting VFO's panel turns red, selected or not */
    u8 n=VFOLIST[0]; if (n>3) n=3;
    if (!S->txset && SELSLOT<n){ S->txvfo=VFOLIST[3+SELSLOT]&3; S->txset=1; }   /* TX not from a PTT key (VOX...) */
    *col=2;
    for (u8 i=0;i<n;i++) if ((VFOLIST[3+i]&3)==S->txvfo) return i;
    return 0xff;
  }
  if (!S->rx) return 0xff;
  char l=home_letter(); if (!l) return 0xff;
  u8 n=VFOLIST[0]; if (n>3) n=3;
  for (u8 i=0;i<n;i++) if ((VFOLIST[3+i]&3)==(u8)(l-'A')) return i;
  return 0xff;
}
__attribute__((minsize)) static void rx_panels(int force){
  u8 col; u8 want=rx_slot(&col);
  if (want==0xff) col=0;
  if (!force && want==S->rxslot && col==S->hlcol) return;
  if (S->rxslot!=0xff && S->rxslot!=want) panel_paint(S->rxslot,0);
  if (want!=0xff) panel_paint(want,col);
  S->rxslot=want; S->hlcol=col;
}
/* wrappers for the stock panel fill (0x19148) and background (0x1925c) calls: they repaint the panels
   in stock colours, so the receiving panel is made green again right after */
#define PANEL_FILL FN(0x19148,void(*)(u32,u32,u32,u32,u32))
#define PANEL_BG   FN(0x1925c,void(*)(u32,u32,u32))
#ifdef TEMPEST_CUSTOM_THEME
static void repaint_custom_vfos(void){
  if (!custom_active() || !(active_palette_overrides()&COLOR_VFO_OVERRIDES) || S->layout<1 || S->layout>3) return;
  for (u8 slot=0;slot<S->layout;slot++)
    if (slot!=S->rxslot) panel_paint(slot,0);
}
#endif
void fill_hook(u32 a,u32 b,u32 c,u32 d,u32 e){ PANEL_FILL(a,b,c,d,e); st_init(); if (S->rxslot!=0xff) panel_paint(S->rxslot,S->hlcol? S->hlcol : 1);
#ifdef TEMPEST_CUSTOM_THEME
  repaint_custom_vfos();
#endif
}
void bg_hook(u32 a,u32 b,u32 c){ PANEL_BG(a,b,c); st_init(); if (S->rxslot!=0xff) panel_paint(S->rxslot,S->hlcol? S->hlcol : 1);
#ifdef TEMPEST_CUSTOM_THEME
  repaint_custom_vfos();
#endif
}

/* ---------------- D008: 3-VFO cards 32 px with the CH-n row while the scope is off -------------------
   The main screen for 3 VFOs is created at 0x1b572 from template 0x5a9b0 (44 entries, 23-px cards set
   by build_vfo3.py).  With the scope off, tpl3_create() builds it from a RAM copy re-laid out to three
   32-px cards (y16/48/80) and moves the stock soft keys off screen.  Toggling the scope while the 3-VFO
   screen is up closes it (stock close message 0x400) and re-opens the standby screen on the next tick. */
#define T3RAM ((u8*)0x2001BB00)               /* 44 x 28 bytes -> 0x2001BFD0 */
/* big-card rects (x, dy from the card top, w, h) in template order; cards A/B/C are entries 2-14 / 15-27 /
   28-40 with the same widget order: card, CH-n, frequency, zone, channel, name, 4 icons, power, W/N, 0x83f */
static const u8 T3BIG[13][4]={{0,0,160,32},{2,22,60,10},{94,14,54,10},{2,1,40,10},{26,1,40,10},{2,9,90,16},
  {66,1,30,10},{78,1,30,10},{94,1,30,10},{118,1,30,10},{148,1,10,10},{148,21,10,10},{128,21,16,10}};
/* D045: W/N (and the icon beside it) sit 1 px above the card bottom, mirroring H/L 1 px below the card top */
/* D011 2-VFO big cards: (dy, h) per widget, same order: card, CH, freq, zone, channel, name, 4 icons, power, W/N, 0x83f */
static const u8 T2BIG[13][2]={{0,39},{28,10},{28,10},{1,10},{1,10},{10,18},{1,10},{1,10},{1,10},{1,10},{1,10},{28,10},{28,10}};
/* D044: 2-VFO cards with the soft-key bar hidden: 48 px (y16..64, 64..112), same widget order as T2BIG */
static const u8 T2HID[13][2]={{0,48},{35,10},{35,10},{2,10},{2,10},{14,18},{2,10},{2,10},{2,10},{2,10},{2,10},{35,10},{35,10}};
#define GUI_CreateDialogBox3 FN(0x40c80,u32(*)(const void*,int,void*,u32,int,int))
__attribute__((minsize)) u32 tpl3_create(const u8 *tpl,int n,void *cb,u32 parent,int x0,int y0){
  st_init(); scope_load();
  /* D014: 3-VFO (n==44) + scope off: the three cards grow to 26 px each and fill the area evenly
     (A y16..42, B y42..68, C y68..94), stopping above the stock Menu/Exit soft-key row (y94), which
     stays visible.  Each card's whole block is shifted down by DY so its text keeps its place in the
     card (text layout unchanged); only the card panel height grows to 26.  The D008 32-px cards reached
     y112 and hid that row, so they stay reverted.  With the scope on, the flash template's compact 23-px
     cards are used as-is.  CH labels stay parked off-screen (no stray "CH 49"). */
#ifdef TEMPEST_CUSTOM_THEME
  int hide_bar=hide_main_bar();
#else
  int hide_bar=S->sk_hide;
#endif
  if (hide_bar && S->scope_off && (n==44 || (n==31 && CFG.watch_view))){
    /* D044: soft-key bar hidden (sk_tpl moves it off screen): the cards fill y16..112.  3 VFOs: the D008
       32-px cards (T3BIG), CH labels left where the template parks them.  2 VFOs: 48-px cards (T2HID). */
    for (int i=0;i<n*28;i++) T3RAM[i]=tpl[i];
    int last= n==44? 41 : 28;
    for (int e=2;e<last;e++){
      s16 *r=(s16*)(T3RAM+e*28+10); int k=(e-2)%13, c=(e-2)/13;
      if (n==44){ if (k==1) continue; const u8 *t=T3BIG[k]; r[0]=t[0]; r[1]=(s16)(16+32*c+t[1]); r[2]=t[2]; r[3]=t[3]; }
      else { const u8 *t=T2HID[k]; r[1]=(s16)(16+48*c+t[0]); r[3]=t[1]; }
    }
    tpl=T3RAM;
  } else if (S->scope_off && n==44){
    static const u8 DY[3]={0,3,6};
    for (int i=0;i<44*28;i++) T3RAM[i]=tpl[i];
    for (int e=2;e<41;e++){                        /* cards A/B/C = entries 2-14 / 15-27 / 28-40; soft keys 41-43 left alone */
      s16 *r=(s16*)(T3RAM+e*28+10);                /* x, y, w, h */
      r[1]=(s16)(r[1]+DY[(e-2)/13]);
      if ((e-2)%13==0) r[3]=26;                    /* the card panel fills its 26-px slot */
    }
    tpl=T3RAM;
  } else if (S->scope_off && n==31 && CFG.watch_view){   /* D011: 2 VFOs + scope off: 39-px cards y16..94, stock Menu/Exit row below */
    for (int i=0;i<31*28;i++) T3RAM[i]=tpl[i];
    for (int e=2;e<28;e++){
      s16 *r=(s16*)(T3RAM+e*28+10);
      const u8 *t=T2BIG[(e-2)%13];
      r[1]=(s16)(16+39*((e-2)/13)+t[0]); r[3]=t[1];
    }
    tpl=T3RAM;
  }
  if (n==31 || n==44){                 /* D048: each card is 1 px taller and slides under the next one, so the
                                          next card's top border covers its bottom border: 1-px joins */
    if (tpl!=T3RAM){ for (int i=0;i<n*28;i++) T3RAM[i]=tpl[i]; tpl=T3RAM; }
    int nc= n==44? 3 : 2;
    for (int c=0;c+1<nc;c++){ s16 *r=(s16*)(T3RAM+(2+13*c)*28+10), *q=(s16*)(T3RAM+(15+13*c)*28+10);
      if (q[1]==r[1]+r[3]) r[3]++; }
  }
  return GUI_CreateDialogBox3(tpl,n,cb,parent,x0,y0);
}
/* D044: every dialog goes through GUI_CreateDialogBox (0x40c80, entry hooked by dlgc_glue), which calls this
   first.  With the soft-key bar hidden, a RAM copy of the template is returned with the bar (HEADER widgets
   18 px tall at y110 on menu pages, y94 in the main screen's dialog) moved 200 px down, off screen, so stock
   code that labels it still finds it.  Menu pages: the widget that ended at the bar (the list) grows to the
   bottom; pages only 110 px tall (Radio Setting) grow to 128 so nothing stale is left below them.  Main
   screen: the 1-VFO panel grows to the bottom (rows spread out with the scope off); 2/3-VFO cards are laid
   out by tpl3_create (called before this). */
#define SKRAM ((u8*)0x2001D000)              /* 44 x 28 bytes -> 0x2001D4D0 */
#define HDR_CREATE 0x44cedu
__attribute__((minsize)) static const u8 *sk_hide_tpl(const u8 *tpl,int n){
  const s16 *f=(const s16*)(tpl+10);
  int fy=f[1], fh=f[3];
#ifdef TEMPEST_CUSTOM_THEME
  if (!(fy==16 && fh==112? hide_main_bar() : S->sk_hide)) return tpl;
#else
  if (!S->sk_hide) return tpl;
#endif
  if (!((fy==0 && (fh==110 || fh==128)) || (fy==16 && fh==112))) return tpl;
  int bt= fy? 94 : 110, hit=0;
  for (int i=0;i<n*28;i++) SKRAM[i]=tpl[i];
  for (int e=1;e<n;e++){ s16 *r=(s16*)(SKRAM+e*28+10);
    if (*(u32*)(SKRAM+e*28)==HDR_CREATE && r[3]==18 && r[1]==bt){ r[1]=(s16)(bt+200); hit=1; } }
  if (fy==0 && fh==110){ ((s16*)(SKRAM+10))[3]=128; hit=1; }
  if (!hit) return tpl;
  for (int e=1;e<n;e++){ s16 *r=(s16*)(SKRAM+e*28+10); int b=r[1]+r[3];
    if (r[1]>=bt) continue;
    if (fy==0){ if (b>=bt-1 && b<=bt+8) r[3]=(s16)(128-r[1]); }
    else if ((r[1]==0 || (n==18 && r[1]==16)) && b==bt) r[3]=(s16)(112-r[1]);   /* D047: 1-VFO card starts at y16 */
  }
  if (fy && n==18 && S->scope_off)            /* 1 VFO, scope off: name and bottom row move down into the space */
    for (int e=3;e<15;e++){ s16 *r=(s16*)(SKRAM+e*28+10); if (r[1]>=60) r[1]+=12; else if (r[1]>=30) r[1]+=5; }
  return SKRAM;
}
/* D049: no left/right border lines on any screen.  Every HEADER (title bar, cards, main background, soft-key
   cells) and LISTBOX that touches the left or right screen edge is made 1 px wider past that edge, so its
   1-px frame side falls off screen; the top and bottom lines stay (card joins, list/soft-key line). */
#define LB_CREATE 0x46a81u
#ifdef TEMPEST_CUSTOM_THEME
enum { VFO_CARD_MARGIN=5, VFO_CARD_GAP=3, VFO_CARD_SHADOW=2, VFO_CARD_PAD_Y=1,
       VFO_CARD_WIDTH=160-2*VFO_CARD_MARGIN-VFO_CARD_SHADOW };
static const u8 *custom_vfo_cards(const u8 *tpl,int n){
  int compact=custom_meter_hidden(), minimal=custom_minimal(), cards=floating_cards();
  if ((n!=18 && n!=31 && n!=44) || (!compact && !minimal && !cards && (n!=18 || !custom_active()))) return tpl;
  int count=(n-5)/13;
  if (count==2 && !CFG.watch_view) compact=0;
  const s16 *root=(const s16*)(tpl+10);
  if (root[0]!=0 || root[1]!=16 || root[2]!=160 || root[3]!=112) return tpl;
  if (*(const u16*)(tpl+2*28+12)!=16) compact=0;
  for (int c=0;c<count;c++)
    if (*(const u16*)(tpl+(2+13*c)*28+8)!=0x85b+c) return tpl;
  if (tpl!=SKRAM) for (int i=0;i<n*28;i++) SKRAM[i]=tpl[i];
  if (cards) *(s16*)(SKRAM+28+10)=160;   /* replace the stock full-screen HEADER with the parent canvas */
  for (int c=0;c<count;c++){
    s16 *card=(s16*)(SKRAM+(2+13*c)*28+10);
    int top=card[1], shift=compact? 16*(count-c)/count : 0;
    int expand=compact? shift-16*(count-c-1)/count : 0;
    card[1]=(s16)(top-shift);
    card[3]=(s16)(card[3]+expand);
    for (int k=1;k<13;k++){
      s16 *r=card+14*k;
      if (minimal){
        if (k!=5) r[0]=160;    /* park metadata while keeping its stock widget ID */
        else {
          r[0]=2; r[1]=(s16)(card[1]+(card[3]-r[3])/2); r[2]=156;
        }
      } else if (compact && r[0]<160){
        if (count>1) r[1]=(s16)(r[1]-shift+expand/2);
        else if (r[1]==16) r[1]=6;
        else if (k==5) r[1]-=5;
      }
    }
    if (cards){
      /* The stock multi-VFO templates can overlap by one frame pixel. */
      if (c+1<count){
        int next_top=card[13*14+1]-(compact? 16*(count-c-1)/count : 0);
        if (card[1]+card[3]>next_top) card[3]=(s16)(next_top-card[1]);
      }
      int inset=c==0? VFO_CARD_MARGIN : 0;
      card[0]=VFO_CARD_MARGIN; card[2]=VFO_CARD_WIDTH;
      card[1]+=(s16)inset;
      card[3]-=(s16)(inset+VFO_CARD_GAP+VFO_CARD_SHADOW);
      const int right=VFO_CARD_MARGIN+VFO_CARD_WIDTH-2;
      for (int k=1;k<13;k++){
        s16 *r=card+14*k;
        if (r[0]>=160) continue;
        if (r[3]>card[3]) r[3]=card[3];
        int x=r[0], y=r[1], bottom=card[1]+card[3]-r[3];
        r[0]=(s16)(x+(x<80? VFO_CARD_MARGIN+1 : -VFO_CARD_MARGIN));
        if (r[0]+r[2]>right) r[2]=(s16)(right-r[0]);
        r[1]=(s16)(minimal && k==5? card[1]+(card[3]-r[3])/2 :
                   y<card[1]? card[1] : y>bottom? bottom : y);
      }
    }
    if (count==1){
      s16 *name=card+14*5;
      name[0]=(s16)(card[0]+2);
      name[2]=(s16)(card[2]-4);
      if (minimal){
        int height=card[3]<48? card[3] : 48;
        name[1]=(s16)(card[1]+(card[3]-height)/2);
        name[3]=(s16)height;
      } else {
        int top=card[14*3+1]+card[14*3+3], bottom=card[14*1+1];
        if (bottom>top){ name[1]=(s16)top; name[3]=(s16)(bottom-top); }
      }
    }
    if (cards){
      /* Grow the background around the laid-out widgets so compact cards
         keep the same text and tag heights. The shadow fits in the gap. */
      card[1]-=VFO_CARD_PAD_Y;
      card[3]+=2*VFO_CARD_PAD_Y;
    }
  }
  return SKRAM;
}
#endif
__attribute__((minsize)) const u8 *sk_tpl(const u8 *tpl,int n){
  st_init(); span_load();
  if (n<2 || n>44) return tpl;
  const u8 *t=sk_hide_tpl(tpl,n);
#ifdef TEMPEST_CUSTOM_THEME
  t=custom_vfo_cards(t,n);
#endif
  if (((const s16*)(t+10))[0]!=0 || ((const s16*)(t+10))[2]!=160) return t;   /* full-width frames only */
  int hit=0;
  for (int e=1;e<n;e++){ u32 fn=*(const u32*)(t+e*28); const s16 *r=(const s16*)(t+e*28+10);
    if ((fn==HDR_CREATE || fn==LB_CREATE) && (r[0]==0 || r[0]+r[2]==160)) hit=1; }
  if (!hit) return t;
  if (t!=SKRAM){ for (int i=0;i<n*28;i++) SKRAM[i]=t[i]; }
  for (int e=1;e<n;e++){ u32 fn=*(u32*)(SKRAM+e*28); s16 *r=(s16*)(SKRAM+e*28+10);
    if (fn!=HDR_CREATE && fn!=LB_CREATE) continue;
    if (r[0]==0){ r[0]=-1; r[2]++; }
    if (r[0]+r[2]==160) r[2]++;
  }
  return SKRAM;
}
#define WM_GetClient0 FN(0x4939e,u32(*)(u32))
#define WM_SendMsg0   FN(0x49c4a,void(*)(u32,u32))
#define GO_HOME0      FN(0x14fd8,u32(*)(u32,u32,u32,u32))
__attribute__((minsize)) static void main_rebuild(void){
  u32 h=*(volatile u32*)(MAINDLG+4), ctx=*(volatile u32*)(MAINDLG+8);
#ifdef TEMPEST_CUSTOM_THEME
  if (!h || !ctx || !S->hdlg || (MAINDLG[0]<2 && !hide_main_bar() && !custom_active())) return;
#else
  if (!h || !ctx || (MAINDLG[0]<2 && !S->sk_hide) || !S->hdlg) return;
#endif
  WM_SendMsg0(WM_GetClient0(h),0x400);     /* stock close of the main screen (0x14820) */
  GO_HOME0(ctx,0,3,0);                       /* standby re-open: new main screen with the new layout */
}

/* ---------------- Radio Setting -> 15 "Band Scope" (one list, stock Battery Display page style) ----- */
#define GUI_CreateDialogBox FN(0x40c80,u32(*)(const void*,int,void*,u32,int,int))
#define WM_GetDesktop    FN(0x493b4,u32(*)(void))
#define WM_GetClient     FN(0x4939e,u32(*)(u32))   /* WM_GetClientWindow(hWin): sends WM_GET_CLIENT_WINDOW (0x17) */
#define WM_SendMsg       FN(0x49c4a,void(*)(u32,u32))
#define GUI_EndDialog    FN(0x41a00,void(*)(u32,int))
#define HDR_SetTextColor FN(0x45110,void(*)(u32,u32))
#define HDR_SetFont      FN(0x44f58,void(*)(u32,const void*))
#define HDR_AddItem      FN(0x44ad0,void(*)(u32,int,const char*,int))
#ifdef TEMPEST_CUSTOM_THEME
#define HDR_SetItemText  FN(0x44fc4,void(*)(u32,int,const char*))
#endif
#define LB_SetSpacing    FN(0x4791a,void(*)(u32,int))
#define LB_SetFont       FN(0x478e4,void(*)(u32,const void*))
#define LB_Insert        FN(0x47948,void(*)(u32,const char*,int))
#define LB_SetSel        FN(0x479f8,void(*)(u32,int))
#define GO_HOME          FN(0x14fd8,u32(*)(u32,u32,u32,u32))
#define TPL_LIST ((const void*)0x5cef0)       /* stock Battery Display template: window, header, listbox, soft keys */

/* the tag is a small transparent child of the main dialog, placed over the panel's top row from the
   panel's power widget (0x81b + slot: single y16 h16, 2/3 VFOs h10, any card size) at x92..145.
   Re-created only when the slot changes; repainted when the text changes. */
#define WM_DeleteWin2 FN(0x4a15c,void(*)(u32))
static void tag_cb(wmmsg_t *m);
/* D031: two tags share this code: k=0 tone (x92..145, panel top row), k=1 narrow/wide
   (1/2 VFOs: freq row x110..145 left of the stock W/N letter; 3 VFOs: top row x58..89, left of the tone tag) */
static int tag_text(int k,char *b){ return k? bw_label(b) : tone_label(b); }
static u8 str_sig(const char *b,int x){ u32 h=7u+(u32)x; while (*b) h=h*31u+(u8)*b++; return (u8)(h^(h>>8)^(h>>16))|1; }
static void tag_drop(int k){ u32 *hw= k? &S->hw_bw : &S->hw_tag; if (*hw){ u32 h=*hw; *hw=0; WM_DeleteWin2(h); } if (k) S->bw_slot=0xff; else S->tag_slot=0xff; }
static int win_rect(u32 h,s16 *r){ u8 *p=ALLOC_LockH(h); if (!p) return 0; for (int i=0;i<4;i++) r[i]=((s16*)p)[i]; ALLOC_UnlockH(&p); return 1; }
#ifdef TEMPEST_CUSTOM_THEME
static u32 card_canvas(void){ return th_map(color_choice(COLOR_MENU_BG,C_BAR),1); }
static u32 card_shadow(u32 canvas){ return mix(canvas,lum(canvas)<240? 0xFF646474u : C_FG); }
/* Floating card colors are already mapped to the active palette. */
static u32 card_rgb(u32 color){ return (color&0xffffffu)|0xfd000000u; }

/* Match the card mask and its shadows on the one-pixel display grid. */
static const u8 CARD_CORNER_INSET[]={4,2,1,1};
enum { CARD_CORNER_ROWS=sizeof(CARD_CORNER_INSET) };
static void fill_rounded_card(u32 color,int x0,int y0,int x1,int y1){
  GUI_SetColor(color);
  for (int row=0;row<CARD_CORNER_ROWS;row++){
    int inset=CARD_CORNER_INSET[row];
    GUI_FillRect(x0+inset,y0+row,x1-inset,y0+row);
    GUI_FillRect(x0+inset,y1-row,x1-inset,y1-row);
  }
  GUI_FillRect(x0,y0+CARD_CORNER_ROWS,x1,y1-CARD_CORNER_ROWS);
}
static void paint_card_corners(int right,int bottom){
  u32 canvas=card_canvas(), shadow=card_shadow(canvas);
  GUI_SetColor(card_rgb(canvas));
  for (int row=0;row<CARD_CORNER_ROWS;row++){
    int edge=CARD_CORNER_INSET[row]-1;
    GUI_FillRect(0,row,edge,row);
    GUI_FillRect(right-edge,row,right,row);
    GUI_FillRect(0,bottom-row,edge,bottom-row);
  }

  /* The bottom-right cutout exposes the shadow, with the very tip over
     its softer two-pixel layer. */
  GUI_SetColor(card_rgb(shadow));
  for (int row=0;row<CARD_CORNER_ROWS;row++)
    GUI_FillRect(right+1-CARD_CORNER_INSET[row],bottom-row,right-(row==0),bottom-row);
  GUI_SetColor(card_rgb(mix(canvas,shadow)));
  GUI_FillRect(right,bottom,right,bottom);
}
static void paint_card_backdrop(void){
  u32 canvas=card_canvas();
  fill(card_rgb(canvas),0,0,159,111);
  s16 root[4], card[4];
  if (!win_rect(S->hdlg,root)) return;
  u32 shadow=card_shadow(canvas), soft=card_rgb(mix(canvas,shadow));
  for (u8 i=0;i<S->layout && i<3;i++){
    u32 h=WM_GetDlgItem(S->hdlg,0x85b+i);
    if (!h || !win_rect(h,card) || card[0]-root[0]!=VFO_CARD_MARGIN) continue;
    int x0=card[0]-root[0], y0=card[1]-root[1], x1=card[2]-root[0], y1=card[3]-root[1];
    fill_rounded_card(soft,x0+VFO_CARD_SHADOW,y0+VFO_CARD_SHADOW,
                     x1+VFO_CARD_SHADOW,y1+VFO_CARD_SHADOW);
    fill_rounded_card(card_rgb(shadow),x0+1,y0+1,x1+1,y1+1);
  }
}
void custom_card_paint(u32 h,void (*stock_paint)(u32)){
  if (S->hdlg && floating_cards()){
    for (u8 slot=0;slot<S->layout && slot<3;slot++){
      if (h!=WM_GetDlgItem(S->hdlg,0x85b+slot)) continue;
      u8 *card=ALLOC_LockH(h);
      if (!card) break;
      const s16 *r=(const s16*)card;
      int right=r[2]-r[0], bottom=r[3]-r[1];
      u32 paper=*(const u32*)(card+0x38);
      ALLOC_UnlockH(&card);
      if (right+1!=VFO_CARD_WIDTH || bottom<2*CARD_CORNER_ROWS) break;
      /* Tactical uses a flat fill. Other palettes keep the stock bevel. */
      if (theme_palette()==2) fill(paper>>24==0xfd? paper : TBG(paper),0,0,right,bottom);
      else stock_paint(h);

      /* The HEADER is opaque. Restore the backdrop in the clipped corners. */
      paint_card_corners(right,bottom);
      return;
    }
  }
  stock_paint(h);
}
#endif
static void tag_one(int k,u8 slot){
  u32 *hw= k? &S->hw_bw : &S->hw_tag; u8 *ts= k? &S->bw_slot : &S->tag_slot; u8 *sg= k? &S->bw_sig : &S->tag_sig; u8 *pd= k? &S->bw_pad : &S->tag_pad;
  char b[16]; u8 sig= tag_text(k,b)? str_sig(b, k? bw_warn() : tone_warn()) : 0;
  if (!sig) slot=0xff;
  if (slot==0xff){ if (*hw) tag_drop(k); *sg=0; return; }
  if (!*hw || *ts!=slot){
    tag_drop(k);
    int wid= (k && S->layout<3)? (int)PANEL_IDS[5*3+slot] : 0x81b+slot;
    u32 hwid=WM_GetDlgItem(S->hdlg,wid); s16 rw[4], rd[4];
    if (!hwid || !win_rect(hwid,rw) || !win_rect(S->hdlg,rd)) return;
    int y=rw[1]-rd[1], h=rw[3]-rw[1]+1; if (h>16){ y+=h-16; h=16; } if (h<8||y<0) return;
    int x=92, w=54;
    if (k){ if (S->layout>=3) x= CFG.bw_diag? 46:58; else x= CFG.bw_diag? 98:110; w=(S->layout>=3? 90:146)-x; }
    *hw=WM_CreateChild(x,y,w,h,S->hdlg,3,(void*)tag_cb,0);       /* SHOW|HASTRANS: only the box is drawn */
    *ts=slot; *sg=sig; return;
  }
  if (sig!=*sg){ *sg=sig; WM_Invalidate(*hw); }
  else if (S->layout>=2 && ((S->rxslot==slot)!=*pd)){ *pd=(S->rxslot==slot); WM_Invalidate(*hw); }   /* panel green <-> stock: swap the tag colours */
}
void tag_update(void){
  if (S->layout<2) S->tn_slot=0; else if (S->rx && S->rxslot!=0xff) S->tn_slot=S->rxslot;
  u8 slot=S->tn_slot;
#ifdef TEMPEST_CUSTOM_THEME
  if (custom_minimal() || activity_wanted()) slot=0xff;
#endif
  if (!S->hdlg || !S->hw_meter || S->hw_wf || S->txon) slot=0xff;      /* not on the waterfall page or while transmitting */
  tag_one(0, CFG.tone_decode? slot : 0xff);
  tag_one(1, CFG.bw_detect? slot : 0xff);
  if (S->hw_wf){                                                     /* D031: the waterfall info line shows them instead (W1) */
    char b[16]; u8 w=0;
    if (!S->txon){ if (tone_short(b)) w=str_sig(b,tone_warn()); if (bw_label(b)) w=(u8)(w*13u+str_sig(b,bw_warn())); }
    if (w!=S->wf_sig){ S->wf_sig=w; S->wfnew=1; }                    /* repainted on the next redraw tick */
  }
}
static void tag_cb(wmmsg_t *m){
  int k= m->hWin==S->hw_bw? 1 : m->hWin==S->hw_tag? 0 : -1;
  if (m->MsgId==0x0f && k>=0){
    char b[16]; if (!tag_text(k,b)) return;
    s16 r[4]; if (!win_rect(m->hWin,r)) return;
    int h=r[3]-r[1], w=r[2]-r[0];
    int green = S->layout>=2 && S->rxslot==(k? S->bw_slot : S->tag_slot) && S->hlcol==1;   /* panel already green: white tag */
    u32 bg= green? 0xFFFFFFFFu : C_RX, fg= green? C_RX : 0xFFFFFFFFu;
    if (k? bw_warn() : tone_warn()){ bg=C_AMB; fg=0xFF000000u; }     /* signal is not what the channel is set to (D038: tone too) */
    fill(bg,0,0,w,h);
    GUI_SetFont((S->layout==3 || (k && CFG.bw_diag))? FONT8 : FONT10); GUI_SetTextMode(2); GUI_SetColor(fg);
    text(b,0,0,w,h,2|12);                                    /* centred both ways */
    return;
  }
  if (m->MsgId==0x0b){ if (m->hWin==S->hw_tag) S->hw_tag=0; if (m->hWin==S->hw_bw) S->hw_bw=0; }      /* WM_DELETE (dialog closed) */
  WM_DefaultProc(m);
}
#define FONT_SK ((const void*)0x69558)
#define BS_N 6
#define BS_TPL 0x2001BA00u   /* RAM copy of the dialog template (4 x 28 bytes) */
static const char *const BS_TXT[BS_N]={"Off","+/- 90 kHz","+/- 112.5 kHz","+/- 180 kHz","+/- 225 kHz","+/- 450 kHz"};
static const char *const BS_STEP[BS_N]={"","5 kHz","6.25 kHz","10 kHz","12.5 kHz","25 kHz"};
static const u8 BS_CODE[BS_N]={0,1,0,2,3,4};   /* list row -> span code (row 0 = scope off) */
static u8 bs_current(void){
  if (S->scope_off) return 0;
  for (u8 i=1;i<BS_N;i++) if (BS_CODE[i]==S->span) return i;
  return 2;
}
static const char *const PP_TXT[2]={"Off","On"};
static const char *const TH_TXT[]={"Stock","Dark","Tactical"
#ifdef TEMPEST_CUSTOM_THEME
  ,"User"
#endif
};
#ifdef TEMPEST_CUSTOM_THEME
static const char *const CUSTOMIZED_THEMES[]={"Stock (Customized)","Dark (Customized)","Tactical (Customized)"};
static const char *const PROFILE_TITLES[]={"Customize Stock","Customize Dark","Customize Tactical"};
static int palette_first_color(void){ return S->theme==CUSTOM_THEME? PALETTE_FIRST_COLOR : 0; }
#define PALETTE_NAMES(entry) \
  entry("Preset: ","Stock") entry("Preset: ","Dark") entry("Preset: ","Tactical") \
  entry("","Solarized Light") entry("","One Dark") entry("","Dracula") entry("","Paper")
#define PALETTE_ENTRY(prefix,name) prefix name,
static const char *const CUSTOM_PALETTES[CUSTOM_PALETTE_COUNT]={PALETTE_NAMES(PALETTE_ENTRY)};
#undef PALETTE_ENTRY
#define PALETTE_SETTING_LABEL(prefix,name) "Palette (" name ")",
static const char *const PALETTE_SETTING_LABELS[CUSTOM_PALETTE_COUNT]={PALETTE_NAMES(PALETTE_SETTING_LABEL)};
#undef PALETTE_SETTING_LABEL
#undef PALETTE_NAMES
__attribute__((used)) static const u8 preview_palette_count=CUSTOM_PALETTE_COUNT;
static const char *const COLOR_ROLE_NAMES[COLOR_ROLES]={"Background","Primary text","Secondary text",
  "Selected VFO bg","Receiving VFO bg","Receiving VFO fg","Menu background",
  "VFO A background","VFO A text","VFO B background","VFO B text","VFO C background","VFO C text",
  "Status bar bg","Status bar fg"};
static u32 role_default(int role){
  if (role==COLOR_BG) return th_map(C_BG,1);
  if (role==COLOR_TEXT) return th_map(C_FG,0);
  if (role==COLOR_DIM) return th_map(0xFF6E6E78u,0);
  if (role==COLOR_SELECTED_BG) return th_map(C_PSEL,1);
  if (role==COLOR_RX_BG) return th_map(C_RX,1);
  if (role==COLOR_RX_FG) return th_map(C_BG,0);
  if (role==COLOR_MENU_BG) return th_map(C_BAR,1);
  if (role==COLOR_STATUS_BG) return th_map(C_BG,1);
  if (role==COLOR_STATUS_FG) return th_map(C_PSEL,0);
  return th_map((role-COLOR_VFO_A_BG)%2? C_FG : C_BG,(role-COLOR_VFO_A_BG)%2==0);
}
static const char *custom_option_text(int row){
  switch (row){
  case 0: return S->theme<CUSTOM_THEME? PALETTE_SETTING_LABELS[S->theme] :
                 S->palette_is_user? "Palette (User)" : PALETTE_SETTING_LABELS[custom_preset()];
  case 1: return S->custom_options&CUSTOM_HIDE_METER? "S-meter: Off" : "S-meter: On";
  case 2: return S->custom_options&CUSTOM_DIM_BLINK? "Scan LED: Dim blink" : "Scan LED: Stock";
  case 3: return S->custom_scan_fast? "Scan speed: Fast" : "Scan speed: Stock";
  case 4: return SCAN_LED_COLOR_TITLE;
  case 5: return "Minimal view";
  case USER_TAKEOVER_ROW: return (S->custom_display&DISPLAY_TAKEOVER)? "RX/TX screen: On" : "RX/TX screen: Off";
  case USER_SOFTKEY_ROW: return (S->custom_display&DISPLAY_SOFTKEYS)? "Main soft keys: Show" : "Main soft keys: Hide";
  case USER_CARDS_ROW: return floating_cards()? "VFO cards: Floating" : "VFO cards: Stock";
  case PROFILE_RESET_ROW: return PROFILE_RESET_TITLE;
#ifdef TEMPEST_FONT_BANK
#ifdef TEMPEST_NATIVE_DIGITS
  case 6: return S->custom_options&CUSTOM_STOCK_FONT? "Font: Stock" :
#ifdef TEMPEST_TYPEFACE
#ifdef TEMPEST_MICRO_GROTESK
    S->custom_typeface? "Font: Micro Grotesk" :
#elif defined(TEMPEST_TAHOMA)
    S->custom_typeface? "Font: Tahoma" :
#else
    S->custom_typeface? "Font: Verdana" :
#endif
#endif
    "Font: Radio digits";
#else
  case 6: return S->custom_options&CUSTOM_STOCK_FONT? "Font: Stock" : "Font: SF Pro";
#endif
#endif
  default: return "";
  }
}
static int palette_select(u8 row){
  int use_swatches=row==CUSTOM_PALETTE_COUNT;
  if (!use_swatches){
    u8 preset=PALETTE_IDS[row];
    u8 options=(S->custom_options&~CUSTOM_PALETTE_MASK)|(preset&3u)|
      ((preset&4u)<<3)|((preset&8u)<<4);
    if (!save_theme_options(options,scan_options())) return 0;
  }
  /* Switching between presets changes only the settings byte. */
  if (use_swatches!=S->palette_is_user)
    return palette_save(S->palette_base,(u8)use_swatches,S->palette_colors);
  if (S->status_window) WM_InvalAll(S->status_window);
  return 1;
}
static int custom_apply(u8 row){
  if (row>=USER_TAKEOVER_ROW && row<=USER_CARDS_ROW){
    u8 previous=S->custom_display;
    S->custom_display^=(u8)(DISPLAY_TAKEOVER<<(row-USER_TAKEOVER_ROW));
    u8 base=S->palette_have? S->palette_base : PALETTE_IDS[custom_preset()];
    if (palette_save(base,S->palette_is_user,S->palette_colors)) return 1;
    S->custom_display=previous;
    return 0;
  }
  u8 options=S->custom_options, scan=scan_options();
  switch (row){
  case 1: options^=CUSTOM_HIDE_METER; break;
  case 2: options^=CUSTOM_DIM_BLINK; break;
  case 3: scan^=4u; break;
  case 5: scan^=1u; break;
#ifdef TEMPEST_FONT_BANK
  case 6:
#ifdef TEMPEST_TYPEFACE
    if (!(options&CUSTOM_STOCK_FONT) && !(scan&2u)){ scan|=2u; break; }
    scan&=~2u;
#endif
    options^=CUSTOM_STOCK_FONT;
    break;
#endif
  }
  return save_theme_options(options,scan);
}
#endif
static const char *const SK_TXT[2]={"Show","Hide"};   /* D044 */
static const char *const PD_TXT[8]={"Off","100 ms","150 ms","200 ms","250 ms","300 ms","400 ms","500 ms"};   /* D024 */
static const u16 PD_MS[8]={0,100,150,200,250,300,400,500};
/* pg_which: 0 Band Scope, 1 Side Key PTT, 2 Theme, 3 PTT Delay (D024), 4 Soft Key Bar (D044) */
static u8 pg_n(void){
#ifdef TEMPEST_CUSTOM_THEME
  if (S->pg_which==PAGE_SWATCHES) return SWATCH_COUNT;
  if (S->pg_which==PAGE_LED_SWATCHES) return LED_COLOR_COUNT;
  if (S->pg_which==PAGE_PALETTE) return COLOR_ROLES+palette_first_color();
  if (S->pg_which==PAGE_CUSTOM) return PROFILE_RESET_ROW+1;
  if (S->pg_which==PAGE_PALETTE_RESET) return CUSTOM_PALETTE_COUNT;
  if (S->pg_which==PAGE_DEFAULTS_RESET) return 1;
#endif
  return S->pg_which==4? 2 : S->pg_which==3? 8 : S->pg_which==2? sizeof(TH_TXT)/sizeof(TH_TXT[0]) : S->pg_which? 2 : BS_N;
}
static const char *pg_txt(int i){
#ifdef TEMPEST_CUSTOM_THEME
  if (S->pg_which==PAGE_CUSTOM) return custom_option_text(i);
  if (S->pg_which==2 && i<CUSTOM_THEME && (S->profile_mask&(1u<<i))) return CUSTOMIZED_THEMES[i];
  if (S->pg_which==PAGE_PALETTE_RESET) return CUSTOM_PALETTES[i];
  if (S->pg_which==PAGE_DEFAULTS_RESET) return "Reset colors and toggles";
  if (S->pg_which==PAGE_PALETTE){
    if (S->theme<CUSTOM_THEME) return COLOR_ROLE_NAMES[i];
    if (i==PALETTE_PRESET_ROW) return S->palette_is_user? "User" : CUSTOM_PALETTES[custom_preset()];
    if (i==PALETTE_RESET_ROW) return RESET_THEME_TITLE;
    return COLOR_ROLE_NAMES[i-PALETTE_FIRST_COLOR];
  }
  if (S->pg_which==PAGE_SWATCHES || S->pg_which==PAGE_LED_SWATCHES) return "";
#endif
  return S->pg_which==4? SK_TXT[i] : S->pg_which==3? PD_TXT[i] : S->pg_which==2? TH_TXT[i] : S->pg_which? PP_TXT[i] : BS_TXT[i];
}
#define GUI_Exec    FN(0x41a24,int(*)(void))     /* stock: paint every invalid window now */
/* Theme code in EEPROM 0xFC bits 5-6. For Custom, bit 7 distinguishes an
   explicit selection from the factory value 0xFF. Other settings share bits 0-4. */
__attribute__((minsize)) static void th_apply(u8 row){
#ifdef TEMPEST_CUSTOM_THEME
  if (row>CUSTOM_THEME) return;
  u8 b=0; EE_READ(EE_SPAN,&b,1); b=(u8)((b&~0xe0)|(row<<5));
#else
  if (row>2) return;
  u8 b=0; EE_READ(EE_SPAN,&b,1); b=(u8)((b&~0x60)|(row<<5));
#endif
#ifdef TEMPEST_CUSTOM_THEME
  if (!EE_WRITE(EE_SPAN,1,&b,1)) return;
  S->theme=row; theme_settings_load(); th_install();
  if (S->status_window) WM_InvalAll(S->status_window);
#else
  EE_WRITE(EE_SPAN,1,&b,1); S->theme=row; th_install();
#endif
}
__attribute__((minsize)) static void ptt_apply(u8 on){
  u8 b=0; EE_READ(EE_SPAN,&b,1); b=(u8)((b&~0x18)|(on? 0x08:0));
  EE_WRITE(EE_SPAN,1,&b,1); S->ptt_on=on; S->ptt_key=0; S->ptt_mine=0;
}
__attribute__((minsize)) static void pd_apply(u8 row){   /* D024 */
  if (row>7) return;
  u8 b=0; EE_READ(EE_PD,&b,1); if (b&0xE0) b=0; b=(u8)((b&~7)|row);   /* D044: keep the soft-key bits */
  EE_WRITE(EE_PD,1,&b,1); S->pd_idx=row; S->pd_key=0;
}
__attribute__((minsize)) static void sk_apply(u8 row){   /* D044: EEPROM 0xFD bits 3-4 = 01 hide, else show */
  u8 b=0; EE_READ(EE_PD,&b,1); if (b&0xE0) b=0; b=(u8)((b&~0x18)|(row? 0x08:0));
  EE_WRITE(EE_PD,1,&b,1); S->sk_hide=row? 1:0;
}
__attribute__((minsize)) static void bs_apply(u8 row){
  if (S->pg_which==4){ sk_apply(row); return; }
  if (S->pg_which==3){ pd_apply(row); return; }
  if (S->pg_which==2){ th_apply(row); return; }
  if (S->pg_which){ ptt_apply(row==1); return; }
  if (row>=BS_N) return;
  if (row==0){ scope_set_off(1); return; }
  u8 c=BS_CODE[row];
  if (c!=S->span){ S->span=c; u8 b=0; EE_READ(EE_SPAN,&b,1); b=(u8)((b&~7)|c); EE_WRITE(EE_SPAN,1,&b,1); scope_reset(); if (S->hw_scope) WM_Invalidate(S->hw_scope); }
  scope_set_off(0);
}
/* D007: the Band Scope list is drawn by a transparent child of the listbox (the listbox only draws the
   blue cursor bar): tick on the saved span, span label, step size right-aligned in grey.  Row pitch 14 px,
   10-px font 2 px down.  A small window above the list shows the column header "Span ... Step". */
#define C_DIM 0xFF6E6E78u
static const u8 TICK[6]={0x40,0x60,0x31,0x1b,0x0e,0x04};   /* 7x6 tick, bit0 = left column */
/* D012: the list is now drawn entirely by this opaque overlay over the whole listbox, for both the Band
   Scope and Side Key PTT pages.  It paints its own background and selection bar, so the stock listbox's
   blue bar (black text was invisible on it) and its dashed focus rectangle around the group are both
   hidden underneath.  Repainted whenever the selection moves (bs_cb invalidates S->pg_ov). */
#ifdef TEMPEST_CUSTOM_THEME
static void paint_palette(void){
  const u32 canvas=0xFFF3F4F6u, ink=0xFF111820u, active=0xFF1F4774u;
  fill(TRAW(canvas),0,0,139,93);
  GUI_SetFont(FONT10); GUI_SetTextMode(2);
  if (S->pg_which==PAGE_PALETTE){
    int top=S->pg_val>5? S->pg_val-5 : 0;
    int first_color=palette_first_color();
    for (int row=top;row<top+6 && row<pg_n();row++){
      int y=(row-top)*14, selected=row==S->pg_val;
      if (selected) fill(TRAW(active),0,y,139,y+13);
      GUI_SetColor(TRAW(selected? 0xFFFFFFFFu : ink)); text(pg_txt(row),6,y+2,110,y+12,0);
      if (row>=first_color){
        int role=row-first_color;
        u32 c=color_choice(role,role_default(role));
        fill(TRAW(0xFF697481u),116,y+2,133,y+11);
        fill(TRAW(c),117,y+3,132,y+10);
      }
    }
    if (S->pg_changed==2){
      GUI_SetFont(FONT8); GUI_SetColor(TRAW(ink));
      text("Could not save palette",0,85,139,93,2);
    }
    return;
  }
  int led=S->pg_which==PAGE_LED_SWATCHES;
  int count=led? LED_COLOR_COUNT : SWATCH_COUNT;
  int saved=led? S->custom_led_color : S->palette_is_user? S->palette_colors[S->palette_role] : 0;
  for (int i=0;i<count;i++){
    int x=(led? 16 : 5)+22*(i%SWATCH_COLS), y=(led? 32 : 2)+15*(i/SWATCH_COLS);
    int selected=i==S->pg_val;
    u32 c=led? LED_COLORS[i].rgb : i? SWATCH_RGB[i] : role_default(S->palette_role);
    fill(TRAW(selected? ink : 0xFF909AA4u),x,y,x+19,y+12);
    if (selected) fill(TRAW(0xFFFFFFFFu),x+1,y+1,x+18,y+11);
    fill(TRAW(c),x+2,y+2,x+17,y+10);
    if (i==saved){
      GUI_SetFont(FONT8); GUI_SetColor(TRAW(lum(c)<1200? 0xFFFFFFFFu : ink));
      text("*",x+2,y+2,x+17,y+10,2);
    }
  }
  GUI_SetFont(FONT8); GUI_SetColor(TRAW(ink));
  if (S->pg_changed==2) text(led? "Could not save settings" : "Could not save palette",0,78,139,92,2);
  else if (led) text(LED_COLORS[S->pg_val].name,0,51,139,65,2);
  else if (!S->pg_val) text("Preset default",0,78,139,92,2);
  else {
    char value[8]="#000000";
    u32 rgb=SWATCH_RGB[S->pg_val];
    for (int i=6;i>0;i--){ value[i]="0123456789ABCDEF"[rgb&15]; rgb>>=4; }
    text(value,0,78,139,92,2);
  }
}
#endif
__attribute__((minsize)) static void bs_list_cb(wmmsg_t *m){
  if (m->MsgId!=0x0f){ WM_DefaultProc(m); return; }
#ifdef TEMPEST_CUSTOM_THEME
  if (S->pg_which>=PAGE_PALETTE && S->pg_which<PAGE_PALETTE_RESET){ paint_palette(); return; }
#endif
  u8 n=pg_n(), saved=S->pg_which==4? S->sk_hide : S->pg_which==3? S->pd_idx : S->pg_which==2? S->theme : S->pg_which? 0xff : bs_current();
#ifdef TEMPEST_CUSTOM_THEME
  if (S->pg_which==PAGE_CUSTOM && S->custom_minimal) saved=5;
  if (S->pg_which==PAGE_PALETTE_RESET) saved=user_base_row();
#endif
  u8 top= S->pg_val>5? S->pg_val-5 : 0;            /* D024: 6 rows visible, the list scrolls with the selection */
  if (n>top+6) n=top+6;
  fill(TBG(C_BG),0,0,139,93);
  GUI_SetFont(FONT10); GUI_SetTextMode(2);
  for (int i=top;i<n;i++){
    int y=(i-top)*14, cur=(i==S->pg_val);
    if (cur) fill(TBG(C_BAR),0,y,139,y+13);                 /* selection bar, drawn by us (white text on top) */
    if (i==saved) for (int r=0;r<6;r++) for (int c=0;c<7;c++) if (TICK[r]>>c&1) fill(cur? 0xFFFFFFFFu : 0xFF009600u,3+c,y+4+r,3+c,y+4+r);
    u32 ink=cur? 0xFFFFFFFFu : C_FG;
    int x=13;
    GUI_SetColor(ink); text(pg_txt(i),x,y+2,136,y+12,0);
    if (!S->pg_which){ GUI_SetColor(cur? 0xFFFFFFFFu : C_DIM); text(BS_STEP[i],13,y+2,136,y+12,1); }
#ifdef TEMPEST_CUSTOM_THEME
    if (S->pg_which==PAGE_CUSTOM && i==4){
      fill(TRAW(0xFF697481u),116,y+2,133,y+11);
      fill(TRAW(LED_COLORS[S->custom_led_color].rgb),117,y+3,132,y+10);
    }
#endif
  }
#ifdef TEMPEST_CUSTOM_THEME
  if ((S->pg_which>=PAGE_PALETTE_RESET || S->pg_which==PAGE_CUSTOM) && S->pg_changed==2){
    GUI_SetFont(FONT8); GUI_SetColor(C_FG);
    text(S->pg_which==PAGE_PALETTE_RESET? "Could not save palette" : "Could not save settings",6,85,133,93,0);
  }
#endif
}
__attribute__((minsize)) static void bs_hdr_cb(wmmsg_t *m){
  if (m->MsgId!=0x0f){ WM_DefaultProc(m); return; }
  GUI_SetFont(FONT8); GUI_SetTextMode(2); GUI_SetColor(C_DIM);
  text("Span",23,0,146,7,0); text("Step",23,0,146,7,1);
}
#ifdef TEMPEST_CUSTOM_THEME
static const char *theme_softkey(void){ return S->pg_val==S->theme? "Customize" : "Select"; }
static void update_theme_softkey(u32 client){ HDR_SetItemText(WM_GetDlgItem(client,0x85e),0,theme_softkey()); }
#endif
__attribute__((minsize)) static void bs_cb(wmmsg_t *m){
  u32 id=(u32)m->MsgId;
  if (id==0x1d){
#ifdef TEMPEST_CUSTOM_THEME
    S->pg_client=m->hWin;
#endif
    u32 h=WM_GetDlgItem(m->hWin,0x85a);
    HDR_SetTextColor(h,0xFFFFFFFFu); HDR_SetFont(h,FONT16);
    const char *title=S->pg_which==4? "Soft Key Bar" : S->pg_which==3? "PTT Delay" : S->pg_which==2? "Theme" : S->pg_which? "Side Key PTT" : "Band Scope";
#ifdef TEMPEST_CUSTOM_THEME
    if (S->pg_which==PAGE_CUSTOM) title=S->theme<CUSTOM_THEME? PROFILE_TITLES[S->theme] : "User settings";
    if (S->pg_which==PAGE_PALETTE) title="Palette";
    if (S->pg_which==PAGE_SWATCHES) title=COLOR_ROLE_NAMES[S->palette_role];
    if (S->pg_which==PAGE_LED_SWATCHES) title=SCAN_LED_COLOR_TITLE;
    if (S->pg_which==PAGE_PALETTE_RESET) title=RESET_THEME_TITLE;
    if (S->pg_which==PAGE_DEFAULTS_RESET) title=PROFILE_RESET_TITLE;
#endif
    HDR_AddItem(h,0xa0,title,0xe);
    h=WM_GetDlgItem(m->hWin,0x80a);
    LB_SetSpacing(h,14); LB_SetFont(h,FONT10);   /* row pitch 14 px: all 6 rows fit above the soft keys (stock 0x16 showed 3) */
#ifdef TEMPEST_CUSTOM_THEME
    if (S->pg_which!=PAGE_SWATCHES && S->pg_which!=PAGE_LED_SWATCHES)
#endif
    {
      for (int i=0;i<pg_n();i++) LB_Insert(h,S->pg_which? pg_txt(i) : "",i);
      LB_SetSel(h,S->pg_val);
    }
    S->pg_ov=WM_CreateChild(0,0,140,94,h,2,(void*)bs_list_cb,0);   /* D012: opaque overlay over the whole listbox (both pages) */
    if (!S->pg_which) WM_CreateChild(0,18,160,8,m->hWin,3,(void*)bs_hdr_cb,0);  /* D017: 2 px gap below the blue title bar (was y16, abutting it) */
    h=WM_GetDlgItem(m->hWin,0x85e);
    WIN_SetBkColor(h,0xFF00B2EDu); HDR_SetTextColor(h,0xFF000000u); HDR_SetFont(h,FONT_SK);
#ifdef TEMPEST_CUSTOM_THEME
    HDR_AddItem(h,0x50,S->pg_which>=PAGE_PALETTE_RESET? "Reset" : S->pg_which==2? theme_softkey() : "Select",0xe);
#else
    HDR_AddItem(h,0x50,"Select",0xe);
#endif
    HDR_AddItem(h,0x50,"Exit",0xe);
    return;
  }
#ifdef TEMPEST_CUSTOM_THEME
  if (id==0x401 || id==0x0b){
    /* emWin can delete the previous dialog after a replacement has opened. */
    if (m->hWin==S->pg_client){
      S->pg_hwin=0; S->pg_client=0; S->pg_ov=0;
    }
    if (id==0x401){ GUI_EndDialog(m->hWin,0); return; }
  }
#else
  if (id==0x401){ GUI_EndDialog(m->hWin,0); S->pg_hwin=0; return; }
  if (id==0x0b) S->pg_hwin=0;                       /* D005: page closed by anything else (WM_DELETE) */
#endif
  if (id==0x402 || id==0x403){
    S->pg_changed=1;
    if (id==0x402){ if (S->pg_val==0) S->pg_val=pg_n(); S->pg_val--; }
    else { if (++S->pg_val>=pg_n()) S->pg_val=0; }
#ifdef TEMPEST_CUSTOM_THEME
    if (S->pg_which!=PAGE_SWATCHES && S->pg_which!=PAGE_LED_SWATCHES)
#endif
    LB_SetSel(WM_GetDlgItem(m->hWin,0x80a),S->pg_val);
#ifdef TEMPEST_CUSTOM_THEME
    if (S->pg_which==2) update_theme_softkey(m->hWin);
#endif
    if (S->pg_ov) WM_Invalidate(S->pg_ov);            /* D012: repaint our list so the new selected row shows */
    return;
  }
  WM_DefaultProc(m);
}
/* D044: when the bar is switched back on, the Soft Key Bar page paints one in its place before it closes, so
   the strip under the (shorter) Radio Setting page matches until the next full screen */
__attribute__((minsize)) static void sk_bar_cb(wmmsg_t *m){
  if (m->MsgId!=0x0f){ WM_DefaultProc(m); return; }
  fill(TBG(C_CBAR),0,0,159,17); GUI_SetFont(FONT_SK); GUI_SetTextMode(2); GUI_SetColor(C_FG);
  text("Select",0,0,79,17,0xe); text("Exit",80,0,159,17,0xe);
}
#ifdef TEMPEST_CUSTOM_THEME
__attribute__((minsize)) static u32 pg_module(u32 ctx,u32 parent,u32 ev,u32 which);
static u32 show_save_error(void){
  S->pg_changed=2;
  if (S->pg_ov) WM_Invalidate(S->pg_ov);
  return 1;
}
#endif
__attribute__((minsize)) static u32 bs_key(u32 ctx){
  u16 k=*(volatile u16*)(ctx+0xc); u32 code=k&0xff, ev=k>>8;
  if (!S->pg_hwin) return (u32)-1;
  typedef u32 (*mod_t)(u32,u32,u32,u32);
  switch (code){
  case 4: if (ev!=3) break;                         /* Menu: select + save */
#ifdef TEMPEST_CUSTOM_THEME
    if (S->pg_which>=PAGE_CUSTOM && S->theme==CUSTOM_THEME && S->user_reset_pending && !finish_user_reset())
      return show_save_error();
    if (S->pg_which==2){
      if (S->pg_val==S->theme){
        WM_SendMsg(WM_GetClient(S->pg_hwin),0x401);
        pg_module(ctx,0,3,PAGE_CUSTOM);
      } else {
        th_apply(S->pg_val);
        update_theme_softkey(S->pg_client);
        WM_InvalAll(S->pg_hwin); GUI_Exec();
      }
      return 1;
    }
    if (S->pg_which==PAGE_CUSTOM){
      if (S->pg_val==0){
        S->palette_row=0;
        WM_SendMsg(WM_GetClient(S->pg_hwin),0x401);
        pg_module(ctx,0,3,PAGE_PALETTE);
        return 1;
      }
      if (S->pg_val==4){
        WM_SendMsg(WM_GetClient(S->pg_hwin),0x401);
        pg_module(ctx,0,3,PAGE_LED_SWATCHES);
        return 1;
      }
      if (S->pg_val==PROFILE_RESET_ROW){
        WM_SendMsg(WM_GetClient(S->pg_hwin),0x401);
        pg_module(ctx,0,3,PAGE_DEFAULTS_RESET);
        return 1;
      }
      if (!custom_apply(S->pg_val)) return show_save_error();
      S->pg_changed=0;
      WM_InvalAll(S->pg_hwin);
      GUI_Exec();
      return 1;
    }
    if (S->pg_which==PAGE_DEFAULTS_RESET){
      int saved;
      if (S->theme==CUSTOM_THEME) saved=reset_user_defaults();
      else {
        profile_defaults();
        saved=profile_save();
      }
      if (!saved) return show_save_error();
      WM_SendMsg(WM_GetClient(S->pg_hwin),0x401);
      pg_module(ctx,0,3,PAGE_CUSTOM);
      return 1;
    }
    if (S->pg_which==PAGE_PALETTE_RESET){
      if (!palette_save(PALETTE_IDS[S->pg_val],1,0)) return show_save_error();
      WM_InvalAll(S->pg_hwin); GUI_Exec();
      WM_SendMsg(WM_GetClient(S->pg_hwin),0x401);
      pg_module(ctx,0,3,PAGE_PALETTE);
      return 1;
    }
    if (S->pg_which==PAGE_PALETTE){
      if (S->theme==CUSTOM_THEME && S->pg_val==PALETTE_PRESET_ROW){
        u8 next=S->palette_is_user? 0 : custom_preset()+1u;
        if (next==CUSTOM_PALETTE_COUNT && !S->palette_have) next=0;
        if (!palette_select(next)) return show_save_error();
        S->pg_changed=0;
        WM_InvalAll(S->pg_hwin); GUI_Exec();
      } else {
        S->palette_row=S->pg_val;
        WM_SendMsg(WM_GetClient(S->pg_hwin),0x401);
        if (S->theme==CUSTOM_THEME && S->palette_row==PALETTE_RESET_ROW) pg_module(ctx,0,3,PAGE_PALETTE_RESET);
        else {
          S->palette_role=S->palette_row-palette_first_color();
          pg_module(ctx,0,3,PAGE_SWATCHES);
        }
      }
      return 1;
    }
    if (S->pg_which==PAGE_LED_SWATCHES){
      if (!save_theme_options(S->custom_options,(S->pg_val<<3)|(scan_options()&7u))) return show_save_error();
      WM_SendMsg(WM_GetClient(S->pg_hwin),0x401);
      pg_module(ctx,0,3,PAGE_CUSTOM);
      return 1;
    }
    if (S->pg_which==PAGE_SWATCHES){
      u8 role=S->palette_role, value=S->pg_val;
      u8 saved=S->palette_is_user? S->palette_colors[role] : 0;
      if (value!=saved){
        u8 colors[COLOR_ROLES];
        for (int i=0;i<COLOR_ROLES;i++) colors[i]=S->palette_colors[i];
        colors[role]=value;
        u8 base=S->palette_have? S->palette_base : PALETTE_IDS[custom_preset()];
        if (!palette_save(base,1,colors)) return show_save_error();
      }
      WM_SendMsg(WM_GetClient(S->pg_hwin),0x401);
      pg_module(ctx,0,3,PAGE_PALETTE);
      return 1;
    }
#endif
    if ((S->pg_which==2 || S->pg_which==4) && S->pg_changed){           /* P003: the Radio Setting page is shorter than the screen, so
         nothing repaints the soft-key strip below it.  Switch the theme first and repaint this page (bar
         included) in the new colours before it closes, so the strip it leaves behind matches. */
      u8 was=S->sk_hide;
      bs_apply(S->pg_val); S->pg_changed=0;
      if (was && !S->sk_hide) WM_CreateChild(0,110,160,18,S->pg_hwin,2,(void*)sk_bar_cb,0);   /* D044: bar back */
      WM_InvalAll(S->pg_hwin); GUI_Exec(); }
    WM_SendMsg(WM_GetClient(S->pg_hwin),0x401);
    if (S->pg_changed) bs_apply(S->pg_val);
    if (S->pg_parent) ((mod_t)S->pg_parent)(ctx,0,3,0);
    return 1;
  case 5: if (ev!=3) break;                         /* Exit: back to parent */
    WM_SendMsg(WM_GetClient(S->pg_hwin),0x401);
#ifdef TEMPEST_CUSTOM_THEME
    if (S->pg_which>=PAGE_CUSTOM){
      u8 parent=2;
      if (S->pg_which==PAGE_SWATCHES || S->pg_which==PAGE_PALETTE_RESET) parent=PAGE_PALETTE;
      if (S->pg_which==PAGE_PALETTE || S->pg_which==PAGE_LED_SWATCHES || S->pg_which==PAGE_DEFAULTS_RESET) parent=PAGE_CUSTOM;
      pg_module(ctx,0,3,parent);
      return 1;
    }
#endif
    if (S->pg_parent) ((mod_t)S->pg_parent)(ctx,0,3,0);
    return 1;
  case 6: if (ev!=3) break;                         /* back to the main screen */
    WM_SendMsg(WM_GetClient(S->pg_hwin),0x401); GO_HOME(ctx,0,3,0); return 1;
  case 7: if (ev==3) WM_SendMsg(WM_GetClient(S->pg_hwin),0x402); break;   /* up */
  case 8: if (ev==3) WM_SendMsg(WM_GetClient(S->pg_hwin),0x403); break;   /* down */
  case 9: WM_SendMsg(WM_GetClient(S->pg_hwin), ev==5? 0x402 : 0x403); break; /* knob */
  }
  return (u32)-1;
}
/* module entry, called like the stock pages: ev 1 = open (r1 = parent module), 3 = re-open, else key */
__attribute__((minsize)) static u32 pg_module(u32 ctx,u32 parent,u32 ev,u32 which){
  st_init();
  if (ev==1 || ev==3){
    if (ev==1) S->pg_parent=parent;
    scope_load();
    S->pg_which=(u8)which;
    S->pg_ctx=ctx; S->pg_changed=0; S->pg_val= which==4? S->sk_hide : which==3? S->pd_idx : which==2? S->theme : which? (u8)S->ptt_on : bs_current();
#ifdef TEMPEST_CUSTOM_THEME
    if (which==PAGE_CUSTOM) S->pg_val=0;
    if (which==PAGE_PALETTE_RESET) S->pg_val=user_base_row();
    if (which==PAGE_DEFAULTS_RESET) S->pg_val=0;
    if (which==PAGE_PALETTE) S->pg_val=S->palette_row;
    if (which==PAGE_SWATCHES) S->pg_val=S->palette_is_user? S->palette_colors[S->palette_role] : 0;
    if (which==PAGE_LED_SWATCHES) S->pg_val=S->custom_led_color;
#endif
    { const u8 *src=(const u8*)TPL_LIST; u8 *dst=(u8*)BS_TPL;   /* stock template, but its listbox has 3 rows */
      for (int i=0;i<4*28;i++) dst[i]=src[i];
      *(u32*)(dst+2*28+20) = (*(const u32*)(src+2*28+20) & ~0xffu) | (pg_n()>6? 6 : pg_n()); }   /* Para low byte = row count (D024: at most 6 shown) */
    S->pg_hwin=GUI_CreateDialogBox((const void*)BS_TPL,4,(void*)bs_cb,WM_GetDesktop(),0,0);
    return 0;
  }
  return bs_key(ctx);
}
u32 bs_module(u32 ctx,u32 parent,u32 ev,u32 a3){ (void)a3; return pg_module(ctx,parent,ev,0); }
u32 pp_module(u32 ctx,u32 parent,u32 ev,u32 a3){ (void)a3; return pg_module(ctx,parent,ev,1); }
u32 th_module(u32 ctx,u32 parent,u32 ev,u32 a3){ (void)a3; return pg_module(ctx,parent,ev,2); }   /* D020 */
u32 pd_module(u32 ctx,u32 parent,u32 ev,u32 a3){ (void)a3; return pg_module(ctx,parent,ev,3); }   /* D024 */
u32 sk_module(u32 ctx,u32 parent,u32 ev,u32 a3){ (void)a3; return pg_module(ctx,parent,ev,4); }   /* D044 */

/* Radio Setting list: stock has 14 items in RAM (names 0x1fff96ac, 12-byte entries 0x1fff96e4).
   Copies with Band Scope and Theme live in free RAM above the stack. */
#define RS_NAMES ((u32*)0x2001D600)   /* 16 x 4 bytes */
#define RS_ENT   ((u32*)0x2001D650)   /* 16 x 12 bytes -> 0x2001D710 */
#define KF_NAMES ((u32*)0x2001B900)
#define KF_ENT   ((u32*)0x2001B940)
__attribute__((minsize)) void rs_tables(void){
  const u32 *n=(const u32*)0x1fff96ac, *e=(const u32*)0x1fff96e4;
  for (int i=0;i<14;i++){ RS_NAMES[i]=n[i]; RS_ENT[i*3]=e[i*3]; RS_ENT[i*3+1]=e[i*3+1]; RS_ENT[i*3+2]=e[i*3+2]; }
  RS_NAMES[14]=(u32)"Band Scope"; RS_ENT[42]=0; RS_ENT[43]=0; RS_ENT[44]=(u32)bs_module;
  RS_NAMES[15]=(u32)"Theme"; RS_ENT[45]=0; RS_ENT[46]=0; RS_ENT[47]=(u32)th_module;
}
/* D003: Radio Setting -> 5 Key Function: stock 3 items (state 0x1fff9c60: +0xc names, +0x18 12-byte
   entries, handler at +8), copies with a 4th item "Side Key PTT".  D024: 5th item "PTT Delay"; the entry
   table moved up to 0x2001BAA0 (5 names = 20 bytes), 5 x 12 bytes -> 0x2001BADC (D046: 6 names to 0x2001BA98, 6 x 12 -> 0x2001BAE8) (BS_TPL ends 0x2001BA70,
   T3RAM starts 0x2001BB00) */
#define KFM_NAMES ((u32*)0x2001BA80)
#define KFM_ENT   ((u32*)0x2001BAA0)
__attribute__((minsize)) void kfm_tables(void){
  const u32 *n=(const u32*)0x1fff9c6c, *e=(const u32*)0x1fff9c78;
  for (int i=0;i<3;i++){ KFM_NAMES[i]=n[i]; KFM_ENT[i*3]=e[i*3]; KFM_ENT[i*3+1]=e[i*3+1]; KFM_ENT[i*3+2]=e[i*3+2]; }
  KFM_NAMES[3]=(u32)"Side Key PTT"; KFM_ENT[9]=0; KFM_ENT[10]=0; KFM_ENT[11]=(u32)pp_module;
  KFM_NAMES[4]=(u32)"PTT Delay"; KFM_ENT[12]=0; KFM_ENT[13]=0; KFM_ENT[14]=(u32)pd_module;   /* D024 */
  KFM_NAMES[5]=(u32)"Soft Key Bar"; KFM_ENT[15]=0; KFM_ENT[16]=0; KFM_ENT[17]=(u32)sk_module;   /* D046: moved here from Radio Setting 17 */
}

/* Key Function Select (state 0x1fff9d28: [0] rows, [1] function id, [2] key 0..5, [4] u16 row):
   stock rows 0..11 + Prog PTT (long-press keys only).  Band Scope (id 40) goes in as row 12 for every
   key; Prog PTT moves to row 13.  Function id 41 is reserved; a key set to it does nothing. */
#define FN_SCOPE 40
#define FN_CAP   41
#define KF_N 14
static const u8 KF_IDS[KF_N]={0,1,0x1c,0xf,2,0x14,0x15,3,5,0x1d,0x1e,0x20,FN_SCOPE,0x1f};
static int kf_long(u8 key){ return !(key==0 || key==1 || key==2 || key==4); }
__attribute__((minsize)) void kf_tables(void){
  const u32 *n=(const u32*)(0x1fff9d28+0x18), *e=(const u32*)(0x1fff9d28+0x4c);
  for (int i=0;i<KF_N;i++){
    int j = i<12? i : i<13? 0 : 12;
    KF_NAMES[i]= i==12? (u32)"Scope/Waterfall" : n[j];
    KF_ENT[i*3]=e[j*3]; KF_ENT[i*3+1]=e[j*3+1]; KF_ENT[i*3+2]=e[j*3+2];
  }
}
__attribute__((minsize)) void kf_open(u8 *st){
  u8 id=st[1]; int lg=kf_long(st[2]); u16 row=0;
  for (u16 i=0;i<KF_N;i++) if (KF_IDS[i]==id){ row=i; break; }
  if (id==0x1f && !lg) row=0;
  *(u16*)(st+4)=row; st[0]= lg? KF_N : KF_N-1;
}
__attribute__((minsize)) void kf_sel(u8 *st){
  u16 row=*(u16*)(st+4); if (row>=KF_N) return;
  u8 id=KF_IDS[row]; if (id==0x1f && !kf_long(st[2])) id=0;
  st[1]=id;
}
/* side/top key function -> key code (stock 0x36680); Band Scope toggles the scope on press */
#define SK_MAP FN(0x36680,void(*)(u32,u8*))
void sk_map(u32 id,u8 *msg){
  if (id==FN_CAP) return;                /* reserved id 41: nothing */
  if (id==FN_SCOPE){
    u8 ev=msg[0xd];
    if (ev==2 || ev==3){ st_init(); scope_cycle(); }
    return;
  }
  SK_MAP(id,msg);
}

/* standby-screen key events (stock hidden-code handler 0x3b862): ev 1 = down, 2 = long press,
   3 = short release, 4 = release after long press.  Long press of the toggle key shows/hides the scope
   (and stops/starts the sweep); the key's own stock function is left alone. */
void key_hook(u32 key, u32 ev){
  st_init();
  if (!CFG.toggle_key || key!=CFG.toggle_key || ev!=2) return;
  scope_cycle();
}

/* ---------------- D003: side keys as PTT, by VFO view ---------------------------------------------
   Radio Setting -> 5 Key Function -> 4 "Side Key PTT" On: in the 2-VFO view SK1 transmits on the second panel's VFO, in
   the 3-VFO view SK1 on the second and SK2 on the third; the main PTT always transmits on the first
   (top) panel's VFO.  Single-VFO view: side keys and PTT are stock.  Every side key that went
   down as PTT also sends its release as a PTT release (releasing either key ends TX), so changing the
   view while holding a key cannot leave the radio in TX.  Not in Emergency / Weather Alert mode (stock rule).
   Side keys send the stock "Prog PTT" key code 0xd (same press/release events as stock Prog PTT); the
   PTT handler 0x38322 then asks ptt_target() which VFO to key. */
#define PTT_COUNT FN(0x3535a,u32(*)(void))   /* stock: number of VFOs shown */
/* 0x367a6 in the side-key translator 0x36770 (raw = key event: [1] key 0x13 TK/0x14 SK1/0x15 SK2,
   [4] u32 event 1 down, 2 long press, 3 short release, 4 release after long; msg+0xc = code|event<<8).
   returns 0 = stock handling, 1 = swallow, 2 = msg filled */
static u8 side_slot(u8 key){ return key==0x14? 1 : key==0x15? 2 : 0; }   /* panel slot = latch bit */
/* would a side-key down start TX? (feature on, 2/3-VFO view, panel exists, not Emergency 4 / Weather Alert 8) */
__attribute__((minsize)) static int side_would(u8 slot,u8 *r){
  u8 n=VFOLIST[0]; if (n>3) n=3;
  u8 rs= r? r[0xc] : 0;
  return S->ptt_on && S->layout>=2 && slot<n && rs!=4 && rs!=8;
}
__attribute__((minsize)) u32 side_ptt(u8 *raw,u8 *msg){
  st_init(); span_load();
  u8 slot=side_slot(raw[1]); u32 ev=*(u32*)(raw+4);
  if (!slot) return 0;
  if (ev==1){
    if (!side_would(slot,*(u8**)(msg+4))){ S->ptt_key&=(u8)~slot; return 0; }
    S->ptt_key|=slot; S->ptt_vfo=VFOLIST[3+slot]&3; S->ptt_mine=1;
    *(volatile u16*)(msg+0xc)=0x100|0xd; return 2;
  }
  if (!(S->ptt_key&slot)) return 0;
  if (ev==2) return 1;                       /* held: stay in TX, no long-press function */
  S->ptt_key&=(u8)~slot; S->ptt_mine=0;      /* D005: each held key is latched, so no stock function on its release */
  *(volatile u16*)(msg+0xc)=(u16)((ev<<8)|0xd); return 2;
}
/* D006: key lock.  The lock check in the translator (0x367a0, gate result 0 = locked) and the key
   dispatcher's skips (0x36906: Key Lock Mode 2 or Weather Alert -> translator not called) would drop
   side-key events.  This says whether the event is side-key PTT anyway: a down that starts TX (side keys
   transmit while locked, like the main PTT) or any event of a key held as PTT, so its release always
   ends TX. */
__attribute__((minsize)) u32 side_pass(u8 *raw,u8 *r){
  st_init(); span_load();
  u8 slot=side_slot(raw[1]); if (!slot) return 0;
  return *(u32*)(raw+4)==1? side_would(slot,r) : (S->ptt_key&slot);
}
/* D025: TX on a VFO that is not the selected one.  The stock PTT handler was written for TX on the
   selected VFO: its set-up after TX uses buffers that belong to the selected VFO, and in frequency mode it
   even works on the selected VFO by id.  Per VFO v (6-byte stride): +0xa2 zone, +0xb0 position in the zone,
   +0xb2 channel number, +0xb4 mode (0 channel, 2 frequency).  Shared: radio[0x13c] = zone list of the
   selected VFO (0x90 bytes, 0x3200a loads a zone), radio[0x144] = 37-byte record buffer, radio[0x140] =
   index of the last record loaded.
   - channel mode: a non-selected VFO's +0xb2 can come from the wrong zone list, and the handler then loads
     v's zone into the shared list and leaves it there.  zone_pre() loads v's own zone and re-resolves its
     channel BEFORE the TX set-up (the same two stock calls the handler makes after it, 0x3aea0 / 0x3aee2).
   - frequency mode: the handler calls module 6 case 4 (0x38492), which loads the SELECTED VFO's record and
     re-resolves the selected VFO at position <its id> - a selected VFO in channel mode jumps to the first
     channel of its zone (GMRS-01) and v's TX set-up never happens.  fm_post() runs the same steps for v.
   Both: the three shared buffers are saved first and put back when the handler exits (0x384a8, ptt_exit),
   so the selected VFO's display and state never change.  The selection never changes. */
#define ZONE_LOAD FN(0x3200a,u32(*)(u8*,u32,u32))                   /* (radio, list, zone) */
#define CH_LOAD   FN(0x31f1a,u32(*)(u8*,u32,u32,u32,u32,u32))       /* (radio, list, 0, 1, vfo, position) */
#define REC_LOAD  FN(0x3141c,u32(*)(u32,u32,u32,u32,u32))           /* (type 2 = VFO, index, 0, 0x25 bytes, out) */
#define POST      FN(0x157ba,u32(*)(u32,u32,u32,u32,u32,u32))       /* (ctx, module, arg, case, a, b) */
static void bcopy_(u8 *d,const u8 *s,u32 n){ for (u32 i=0;i<n;i++) d[i]=s[i]; }
__attribute__((minsize)) static void zone_pre(u8 *r,u32 v,u32 cur){
  if (!r || v>2 || cur>2 || v==cur) return;
  u8 *list=*(u8**)(r+0x13c), *rec=*(u8**)(r+0x144); if (!list || !rec) return;
  if (!S->zfix){                                          /* D027: already saved (a second key while TX) -> keep the first copy */
    bcopy_(S->zlist,list,0x90); bcopy_(S->zrec,rec,0x28); S->z140=*(u16*)(r+0x140);
    S->zfix=1;
  }
  u8 *p=r+6*v; if (p[0xb4]!=0) return;                   /* frequency mode: fm_post() does v's set-up */
  ZONE_LOAD(r,(u32)list,*(u16*)(p+0xa2));
  CH_LOAD(r,(u32)list,0,1,v,*(u16*)(p+0xb0));
}
/* 0x38492: the handler's frequency-mode set-up call POST(ctx, 6, 0, 4, 0, 0) */
__attribute__((minsize)) u32 fm_post(u32 ctx,u32 m,u32 a,u32 c,u32 s0,u32 s1){
  st_init();
  u8 *r=*(u8**)(ctx+4);
  if (m!=6 || c!=4 || !r || !S->txset) return POST(ctx,m,a,c,s0,s1);
  /* D028: stock module 6 case 4 uses the VFO's id as its position in the VFO list, but that list is in panel
     order: with the B/C pair shown (VFOLIST 1,2) id 1 = B reads entry 1 = C, so every PTT keyed the VFO below.
     Same for every PTT (also TX on the selected VFO): position = v's panel slot. */
  u32 v=S->txvfo&3, pos=v; u8 *list=*(u8**)(r+0x13c), *rec=*(u8**)(r+0x144);
  if (!list || !rec) return POST(ctx,m,a,c,s0,s1);
  { u8 n=VFOLIST[0]; if (n>3) n=3; for (u8 i=0;i<n;i++) if ((VFOLIST[3+i]&3)==v){ pos=i; break; } }
  REC_LOAD(2,v,0,0x25,(u32)rec);                        /* module 6 entry, for v instead of the selected VFO */
  if (POST(ctx,3,(u32)list,2,v,pos)!=0xffffffffu)        /* module 6 case 4 (0x3a682), for v at its panel slot */
    POST(ctx,3,0,4,v,list[0x10+2*pos]|(list[0x11+2*pos]<<8));
  return 0;
}
/* 0x384a8, the PTT handler's common exit; ctx = handler arg (radio = ctx+4) */
/* D027: not on the key-down that started TX: the radio keeps using the shared buffers while it transmits,
   so they are put back on the PTT release (or right away when TX was refused: radio[9] bit 1 cleared at
   0x3841e).  Putting them back at TX start made the side key transmit on the previous PTT press's VFO. */
__attribute__((minsize)) void ptt_exit(u32 ctx){
  st_init();
  if (!S->zfix) return;
  u8 *r=*(u8**)(ctx+4); if (!r) return;
  if (*(u8*)(ctx+0xd)==1 && (r[9]&2)) return;           /* TX running on v: keep v's buffers until release */
  S->zfix=0;
  u8 *list=*(u8**)(r+0x13c), *rec=*(u8**)(r+0x144); if (!list || !rec) return;
  bcopy_(list,S->zlist,0x90); bcopy_(rec,S->zrec,0x28); *(u16*)(r+0x140)=S->z140;
}
/* 0x383de in the PTT handler: code 0xc main PTT / 0xd Prog PTT, cur = selected VFO id -> VFO to key
   D025: r = radio; a VFO other than the selected one gets its own zone resolved first (zone_pre) */
__attribute__((minsize)) u32 ptt_target(u32 code,u32 cur,u8 *r){
  st_init();
  u32 v=cur;
  if (code==0xd){
    if (S->ptt_mine) v=S->ptt_vfo;
    else { u32 n=PTT_COUNT(); if (n>1){ v=cur+1; if (v>=n) v=0; } }   /* stock Prog PTT: next VFO */
  } else if (code==0xc && S->ptt_on && S->layout>=2 && VFOLIST[0]>=2) v=VFOLIST[3]&3;
  S->ptt_mine=0;
  if (code==0xc || code==0xd){ S->txvfo=(u8)v; S->txset=1; S->txidle=0; zone_pre(r,v,cur); }
  return v;
}

/* ---------------- D024: PTT Delay ---------------------------------------------------------------------
   Radio Setting -> 5 Key Function -> 5 "PTT Delay" (Off / 100..500 ms).  The Mmi task reads raw key
   messages from its queue (0x364c8: xQueueReceive(q, sp+0x10, 10 ticks)); pd_glue does that receive and
   asks pd_filter() first.  A PTT down (main PTT, or SK1/SK2 when it would key TX: Side Key PTT in the
   2/3-VFO view, or stock Prog PTT on that key) is held back.  Released before the delay ends: down and
   release are both dropped, so nothing happens at all (no TX, no key function).  Still held when the delay
   ends: the saved down message is handed to the stock code as if it had just arrived, and everything after
   it (TX, release) is stock.  A long-press event while waiting is dropped (PTT handlers ignore it while
   in TX anyway).  Timing uses the RTOS tick count; the queue wait is 10 ticks, so the delay is checked at
   least that often. */
#define RTOS_TICKS (*(volatile u32*)0x1fff94a0)   /* xTickCount (vTaskSetTimeOutState 0x12b6a: struct 0x1fff9494 + 0xc) */
static u32 pd_hz(void){   /* RTOS tick rate from SysTick: clock source bit 2 = core clock, else core / 8 */
  u32 clk=SYSCLK; if (!((*(volatile u32*)0xE000E010)&4)) clk/=8;
  u32 hz=clk/((SYST_LOAD&0xffffff)+1); return (hz<100 || hz>10000)? 1000 : hz;
}
__attribute__((minsize)) static int pd_is_ptt(u8 key,u8 *r){
  if (key==0x12) return 1;                                   /* main PTT */
  u8 slot=side_slot(key); if (!slot || !r) return 0;
  if (side_would(slot,r)) return 1;                          /* D003 Side Key PTT */
  u8 *st=*(u8**)(r+0x28);                                    /* stock Prog PTT: translator 0x368aa keys TX on the down */
  return st && st[key==0x14? 0x1c : 0x1e]==0x1f;
}
/* D025: with the backlight off (radio[8] bit 7 clear) the Mmi key path (0x3607e) uses a key's down only to
   light the screen and drops it (0x360a6); the main PTT is exempt because 0x36042 turns the light on first
   ([radio+0x8c] vtable +0x14 = 0xe52c(radio, level), level = settings[0x55]>>4).  A side key about to key TX
   gets the same treatment. */
__attribute__((minsize)) static void pd_light(u8 key,u8 *r){
  if (key==0x12 || !r || (r[8]&0x80)) return;
  u8 *st=*(u8**)(r+0x28); u32 vt=*(u32*)(r+0x8c); if (!st || !vt) return;
  u32 fn=*(u32*)(vt+0x14); if (!fn) return;
  ((void(*)(u8*,u32))fn)(r,(u32)(st[0x55]>>4));
}
/* D035: is the key physically down right now?  The stock key scanner (0xbf1e) keeps the last scan of its four
   special keys at 0x1fff92f8 + slot (slots 2..5 = 0x13, SK1 0x14, SK2 0x15, PTT 0x12; the key id while pressed,
   0 when released).  A quick main-PTT click could still key TX after the delay (its release was not matched to
   the held down), so the held down is only delivered while the key is still pressed. */
#define KEYSCAN ((volatile u8*)0x1fff92f8)
__attribute__((minsize)) static int pd_held(u8 key){
  if (key<0x12 || key>0x15) return 1;
  u8 slot= key==0x12? 5 : (u8)(key-0x11);
  return KEYSCAN[slot]==key;
}
/* raw = Mmi queue buffer, got = xQueueReceive result, r = radio; returns 1 = process raw, 0 = nothing to do */
__attribute__((minsize)) u32 pd_filter(u8 *raw,u32 got,u8 *r){
  st_init(); span_load();
  if (got!=1){
    if (!S->pd_key) return 0;
    u32 ms=(RTOS_TICKS-S->pd_t0)*1000u/pd_hz();
    if (ms<PD_MS[S->pd_idx&7] && ms<2000u) return 0;
    if (!pd_held(S->pd_key)){ S->pd_key=0; return 0; }      /* D035: let go already (release not seen): never TX */
    for (int i=0;i<12;i++) raw[i]=S->pd_raw[i];             /* delay over, key still held: deliver the down now */
    pd_light(S->pd_key,r); S->pd_key=0; return 1;
  }
  if (raw[0]!=1) return 1;                                   /* not a key message */
  u8 key=raw[1]; u32 ev=*(u32*)(raw+4);
  if (S->pd_key && key==S->pd_key){
    if (ev==3 || ev==4) S->pd_key=0;                         /* released in time: drop down + release */
    return 0;
  }
  if (ev==1 && !S->pd_key && (S->pd_idx || key!=0x12) && pd_is_ptt(key,r)){
    if (!S->pd_idx){ pd_light(key,r); return 1; }          /* D025: no delay - light the screen, key now */
    for (int i=0;i<12;i++) S->pd_raw[i]=raw[i];
    S->pd_t0=RTOS_TICKS; S->pd_key=key; return 0;
  }
  return 1;
}

/* P003: channel list VFO rows read the VFO record names, which the factory codeplug spells "VF0-A/B/C" (zero).
   The name filler (0x16e10) calls this instead of the record read 0x3141c(2,row,0,len,buf): always VFO-A/B/C. */
__attribute__((minsize)) void vfo_name(u32 type,u32 idx,u32 off,u32 len,u8 *buf){
  (void)type; (void)off;
  for (u32 i=0;i<len;i++) buf[i]= i<4? (u8)"VFO-"[i] : i==4? (u8)('A'+idx) : 0;
}
