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
#ifdef TEMPEST_CUSTOM_THEME
/* Direct Thumb branches leave more room for the skin and avoid indirect calls. */
extern void bk_write(u32,u32);
extern u32 bk_read(u32);
extern u32 GUI_SetColor(u32);
extern const void* GUI_SetFont(const void*);
extern int GUI_SetTextMode(int);
extern void GUI_FillRect(int,int,int,int);
extern void GUI_DispStrRect(const char*,const void*,int,int);
extern void WM_Invalidate(u32);
extern void WM_InvalAll(u32);
extern u32 WM_GetDlgItem(u32,int);
extern u8* ALLOC_LockH(u32);
extern void ALLOC_UnlockH(u8**);
extern void bk_setfreq(u32);
extern u32 WM_CreateChild(int,int,int,int,u32,u32,void*,int);
extern void WM_DefaultProc(void*);
extern u32 EE_WRITE(u32,u32,const u8*,u32);
extern u32 EE_READ(u32,u8*,u32);
extern int GUI_CharWidth(u32);
extern u32 GUI_NextChar(const char**);
extern void WM_DeleteWin(u32);
extern u32 GUI_CreateDialogBox(const void*,int,void*,u32,int,int);
extern u32 WM_GetDesktop(void);
extern u32 WM_GetClient(u32);
extern void WM_SendMsg(u32,u32);
extern void GUI_EndDialog(u32,int);
extern void HDR_SetTextColor(u32,u32);
extern void HDR_SetFont(u32,const void*);
extern void HDR_AddItem(u32,int,const char*,int);
extern void LB_SetSel(u32,int);
#else
#define bk_write   FN(0x96bc,void(*)(u32,u32))
#define bk_read    FN(0x9716,u32(*)(u32))
#define GUI_SetColor     FN(0x42ba6,u32(*)(u32))
#define GUI_SetFont      FN(0x42be0,const void*(*)(const void*))
#define GUI_SetTextMode  FN(0x42cd4,int(*)(int))
#define GUI_FillRect     FN(0x41ae8,void(*)(int,int,int,int))
#define GUI_DispStrRect  FN(0x411c8,void(*)(const char*,const void*,int,int))
#define WM_Invalidate    FN(0x498c0,void(*)(u32))
#define WM_InvalAll      FN(0x498c6,void(*)(u32))
#define WM_GetDlgItem    FN(0x493cc,u32(*)(u32,int))
#define ALLOC_LockH      FN(0x406f0,u8*(*)(u32))
#define ALLOC_UnlockH    FN(0x4079c,void(*)(u8**))
#define bk_setfreq FN(0x9fda,void(*)(u32))
#define WM_CreateChild   FN(0x48f98,u32(*)(int,int,int,int,u32,u32,void*,int))
#define WM_DefaultProc   FN(0x49108,void(*)(void*))
#define EE_WRITE FN(0xf218,u32(*)(u32,u32,const u8*,u32))
#define EE_READ FN(0xf2a4,u32(*)(u32,u8*,u32))
#define GUI_CharWidth FN(0x41d10,int(*)(u32))
#define GUI_NextChar FN(0x43010,u32(*)(const char**))
#define WM_DeleteWin FN(0x4a15c,void(*)(u32))     /* deferred delete, as GUI_EndDialog uses it */
#define GUI_CreateDialogBox FN(0x40c80,u32(*)(const void*,int,void*,u32,int,int))
#define WM_GetDesktop    FN(0x493b4,u32(*)(void))
#define WM_GetClient     FN(0x4939e,u32(*)(u32))   /* WM_GetClientWindow(hWin): sends WM_GET_CLIENT_WINDOW (0x17) */
#define WM_SendMsg       FN(0x49c4a,void(*)(u32,u32))
#define GUI_EndDialog    FN(0x41a00,void(*)(u32,int))
#define HDR_SetTextColor FN(0x45110,void(*)(u32,u32))
#define HDR_SetFont      FN(0x44f58,void(*)(u32,const void*))
#define HDR_AddItem      FN(0x44ad0,void(*)(u32,int,const char*,int))
#define LB_SetSel        FN(0x479f8,void(*)(u32,int))
#endif
#define RxPopup          FN(0x2b670,void(*)(u32,u32,u32,u32,u32))
#define DLG_MainCb       FN(0x146e4,void(*)(void*))
#define FONT16  ((const void*)0x6b020)
#define FONT10  ((const void*)0x6a580)       /* 10 px font of the 2-VFO panels */
#define FONT8   ((const void*)0x68928)

#define RXDRV   ((volatile u8*)0x1fff9260)   /* [0]b0 squelch open, [0xa] debounce, [0x10] REG30 shadow */
#define MAINDLG ((volatile u8*)0x1fff9518)   /* [0] layout 1/2/3, [8] -> ctx (+4 -> radio) */
#define RTOS_TICKS (*(volatile u32*)0x1fff94a0)   /* FreeRTOS xTickCount */
#define SYSCLK  (*(volatile u32*)0x1fff925c)
#define SYST_LOAD (*(volatile u32*)0xE000E014)
#define SYST_VAL  (*(volatile u32*)0xE000E018)

#define NMAX 49
#ifdef TEMPEST_CUSTOM_THEME
#define MDC_REG_COUNT 9
#define MDC_FRAME_WORDS 7
#define MDC_CAPTURE_COUNT 4
enum { COLOR_BG, COLOR_TEXT, COLOR_DIM, COLOR_SELECTED_BG, COLOR_RX_BG, COLOR_RX_FG, COLOR_MENU_BG,
       COLOR_VFO_A_BG, COLOR_VFO_A_FG, COLOR_VFO_B_BG, COLOR_VFO_B_FG, COLOR_VFO_C_BG, COLOR_VFO_C_FG,
       COLOR_STATUS_BG, COLOR_STATUS_FG, COLOR_ROLES };
#define COLOR_VFO_OVERRIDES ((0x3fu<<COLOR_VFO_A_BG)|(1u<<COLOR_SELECTED_BG))
enum { PAGE_CUSTOM=5, PAGE_PALETTE, PAGE_SWATCHES, PAGE_LED_SWATCHES, PAGE_PALETTE_RESET, PAGE_DEFAULTS_RESET, PAGE_LOGGING };
enum { LOG_MDC_MUTED, LOG_MDC_NO_AUDIO, LOG_MDC_ID, LOG_MDC_CRC, LOG_MDC_ID_UNVERIFIED };
enum { LOG_CAPACITY=8, LOG_VISIBLE=4, LOG_HEIGHT=90, MDC_HOLD_COUNT=3 };
typedef struct { u32 tick; u16 id; u8 kind; } radio_event_t;
typedef struct { u32 hz, started; u8 blocked; u16 timeout; } mdc_hold_t;
typedef struct {
  u32 ready, audio_open, sync, muted, restored;
  u16 vector, af_before, max_sample_gap, max_poll_gap;
  u8 source, blocked;
  u16 reserved;
} mdc_trace_t;
_Static_assert(sizeof(mdc_trace_t)==32,"MDC mute USB trace layout");
typedef struct {
  u32 hz, tick;
  u16 sequence, vector;
  u16 fifo[MDC_FRAME_WORDS];
  u16 drained_before_finish;
  u16 id;
  u8 result, payload_words;
} mdc_capture_t;
_Static_assert(sizeof(mdc_capture_t)==32,"MDC frame USB record layout");
enum { PALETTE_PRESET_ROW, PALETTE_RESET_ROW, PALETTE_FIRST_COLOR };
#if defined(TEMPEST_FONT_BANK) && !defined(TEMPEST_TAHOMA)
#define TEMPEST_FONT_PICKER
#define USER_TAKEOVER_ROW 7
#else
#define USER_TAKEOVER_ROW 6
#endif
#define USER_SOFTKEY_ROW (USER_TAKEOVER_ROW+1)
#define USER_CARDS_ROW (USER_TAKEOVER_ROW+2)
#define USER_MDC_ROW (USER_CARDS_ROW+1)
#define PROFILE_RESET_ROW (USER_MDC_ROW+1)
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
  u16 tn_val, dmr_rx_filters, tn_save, tone_reserved1; /* detected tone in 0.1 Hz or DCS octal value; saved REG_51 */
  u32 hw_tag;                          /* tone tag window over the receiving panel's top row (0 none) */
  u8 tn_slot, tag_slot, tag_sig, tag_pad; /* panel slot that last received; slot the tag sits on; what it shows */
  u8 tone_reserved2[4];                /* formerly capture / tone comparison state */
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
  u16 custom_led_phase, custom_led_restore;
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
  u8 mdc_armed;
  u16 mdc_af, mdc_timeout_ticks, mdc_probe_ticks;
  u16 mdc_saved[MDC_REG_COUNT], mdc_irq_mask;
  u8 mdc_setup, mdc_syncs, mdc_mutes, mdc_late, mdc_observed;
  u8 log_next, log_count;
  radio_event_t events[LOG_CAPACITY];
  u32 mdc_probe;
  u8 lcars_selected;
  s16 lcars_menu_row;
  u32 shutdown_window;
  mdc_trace_t mdc_trace;
  u32 mdc_ready, mdc_audio_open, mdc_last_sample, mdc_last_poll;
  u8 mdc_latch, mdc_frame_pending;
  volatile u8 mdc_awake_now, mdc_pause, mdc_log_dirty;
  u8 mdc_end_reason, mdc_frames, mdc_ids;
  u16 mdc_id;
  u8 mdc_id_unverified;
  u32 mdc_id_hz, mdc_id_tick;
  mdc_hold_t mdc_holds[MDC_HOLD_COUNT], *mdc_active, *mdc_latest;
  u8 mdc_card_slot, mdc_card_dirty;    /* one-based visible slot and repaint request */
  u8 lcars_text_slot, scan_empty_polls, scan_tone_matched, mdc_fifo_words;
  u32 scan_poll_tick;
  u8 mdc_fifo_matches;
  volatile u32 mdc_stock_flags;
  u16 mdc_stock_dtmf;
  u32 mdc_delivery_dtmf;
  volatile u8 mdc_frame_ready;
  u16 mdc_capture_sequence, mdc_frame_irqs;
  mdc_capture_t mdc_captures[MDC_CAPTURE_COUNT];
  u16 mdc_fifo[MDC_FRAME_WORDS];
#ifdef TEMPEST_MDC_DOS
  u8 mdc_dos;
#endif
  u8 lcars_flash;
#ifdef TEMPEST_TAHOMA
  u32 lcars_tx_dialog;
#endif
#ifdef TEMPEST_MDC_DOS
  u32 mdc_carrier_since;
  u16 mdc_tail_ticks, mdc_established_ticks;
#endif
#endif
} st_t;
#define S ((st_t*)0x2001B000)
/* Distinguish the larger Custom state even if the bootloader left the old RAM intact. */
#ifdef TEMPEST_CUSTOM_THEME
#ifdef TEMPEST_MDC_DOS
#define SMAGIC 0x5043002cu
#else
#define SMAGIC 0x5043002du
#endif
#else
#define SMAGIC 0x50430003u
#endif

static void st_init(void){
  if (S->magic == SMAGIC) return;
  u8 *p=(u8*)S; for (u32 i=0;i<sizeof(st_t);i++) p[i]=0;
  for (int i=0;i<NMAX;i++) S->dbm[i]=-200;
  S->meter_dbm=-200; S->home_dbm=-200; S->other_dbm=-200; S->meter_t=-2000; S->other_t=-2000; S->scope_off=(CFG.scope_on!=1); S->rxslot=0xff; S->mklast=0xff; S->magic=SMAGIC;
}

#ifdef TEMPEST_CUSTOM_THEME
void tempest_boot_init(void){
  S->magic=0;
  st_init();
}
#endif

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
#define PANEL_IDS ((const u32*)0x5a25c)       /* 13 widget groups x 3 panel slots (stock fill's id table) */
#define SELSLOT (*(volatile u8*)0x1fff9850)   /* highlighted panel slot */
#ifdef TEMPEST_CUSTOM_THEME
__attribute__((noinline))
#endif
static u8 *radio_ptr(void){
  u32 ctx=*(volatile u32*)(MAINDLG+8); return ctx? *(u8**)(ctx+4) : 0;
}
static u32 rd32(const u8*p){ return p[0]|(p[1]<<8)|(p[2]<<16)|((u32)p[3]<<24); }
#ifdef TEMPEST_CUSTOM_THEME
static u32 pd_hz(void);
#endif
#ifdef TEMPEST_USB_CONTROL
static void bcopy_(u8 *d,const u8 *s,u32 n);

__attribute__((noinline)) static u32 usb_mdc_trace(const u8 *packet){
  /* Stock appends CRC and sends synchronously from this local buffer. */
  enum { HEADER=20, TRACE=sizeof(mdc_trace_t), TAIL=8 };
  u32 aligned[(HEADER+TRACE+TAIL+6)/4];
  u8 *out=(u8*)aligned;
  bcopy_(out,packet,HEADER);
  out[12]=HEADER+TRACE+TAIL-14;
  out[13]=0;
  out[15]=3;
  bcopy_(out+HEADER,(const u8*)&S->mdc_trace,TRACE);
  u16 *tail=(u16*)(out+HEADER+TRACE);
  tail[0]=(u16)pd_hz();
  out[HEADER+TRACE-2]=S->mdc_frames;
  out[HEADER+TRACE-1]=S->mdc_ids;
  tail[1]=S->mdc_observed|0x30|(S->mdc_fifo_matches<<8);
  tail[2]=S->mdc_syncs|(S->mdc_mutes<<8);
  tail[3]=S->mdc_late|((S->mdc_latest!=0)<<8)|(S->mdc_awake_now<<9)|(S->mdc_end_reason<<10);
  return FN(0x303fc,u32(*)(u8*,u32))(out,HEADER+TRACE+TAIL);
}

__attribute__((noinline)) static u32 usb_mdc_frames(const u8 *packet){
  enum { HEADER=20, BYTES=HEADER+sizeof(S->mdc_captures) };
  u32 aligned[(BYTES+6)/4];
  u8 *out=(u8*)aligned;
  bcopy_(out,packet,HEADER);
  out[12]=BYTES-14;
  out[13]=0;
  out[15]=3;
  S->mdc_pause++;
  for (u32 i=0;i<MDC_CAPTURE_COUNT;i++){
    u32 slot=(S->mdc_capture_sequence+i)%MDC_CAPTURE_COUNT;
    bcopy_(out+HEADER+i*sizeof(mdc_capture_t),(const u8*)&S->mdc_captures[slot],sizeof(mdc_capture_t));
  }
  S->mdc_pause--;
  return FN(0x303fc,u32(*)(u8*,u32))(out,BYTES);
}

/* Reserved RDTP request on the already CRC-checked stock dispatcher.
   Send channel steps through the ordinary key queue. */
u32 usb_control(u8 *packet,u32 length){
  u32 (*reply)(u8*,u32)=FN(0x303fc,u32(*)(u8*,u32));
  if (length!=25 || packet[14]!=0xe1 || packet[15]!=2 || rd32(packet+20)!=0x31435054u)
    return reply(packet,length);

  const u8 *radio=radio_ptr();
  u8 action=packet[24],result=0;
  if (action==3) return usb_mdc_trace(packet);
  if (action==4) return usb_mdc_frames(packet);
  u8 slot=SELSLOT, band=slot<3 && slot<VFOLIST[0]? VFOLIST[3+slot] : 0xff;
  u32 hz=radio && band<3? rd32(radio+band*40+0xd5) : 0;
  if (action){
    result=3;
    if (action<=2){
      result=1;
      if (radio && *(volatile u32*)(MAINDLG+4) && radio[0xc]==2 && !radio[0xd] &&
          !(radio[8]&0x4a) && !(RXDRV[0]&1) && !S->wf && !*(volatile u8*)0x1fff9855u){
        u32 raw[3]={action==1? 0x0d01 : 0x0e01,3,0};
        u32 queue=*(volatile u32*)0x1fffaaf8u;
        if (queue) result=FN(0x1102a,u32(*)(u32,void*,u32,u32))(queue,raw,0,0)==1? 0 : 2;
      }
    }
  }
  packet[12]=14;
  packet[13]=0;
  packet[15]=3;
  packet[20]=action;
  packet[21]=result;
  packet[22]=band;
  packet[23]=radio? radio[0xd]==1? 2 : RXDRV[0]&1 : 0xff;
  packet[24]=(u8)hz;
  packet[25]=(u8)(hz>>8);
  packet[26]=(u8)(hz>>16);
  packet[27]=(u8)(hz>>24);
  return reply(packet,28);
}
#endif

/* scope on/off kept across power-off in bit 7 of global settings byte 0x49 (unused by stock and CHIRP:
   'rev_4'; every stock writer of 0x49 masks only bits 0-6).  Settings RAM copy = radio[0x28], loaded
   from EEPROM 0x9C (0x60 bytes) at boot; the stock page writer 0xf218(addr,_,buf,len) stores it back. */
#define SET_SCOPE 0x49
/* The receive record belongs to the frequency the stock scheduler is
   listening to, which can differ from the selected VFO during watch. */
static const u8 *channel_tone(const u8 *record,int tx){
  int tx_field=tx? !(record[0x1e]&0x18) : (record[0x1e]&8)!=0;
  return record+(tx_field? 0x1b : 0x18);
}
static int can_read_tone(void){
  const u8 *r=radio_ptr();
  const u8 *record=r? *(const u8 *const*)(r+0x144) : 0;
  return record && r[0xc]==2 && !(channel_tone(record,0)[0]&0xc0);
}
static u8 *settings_ptr(void){ u8 *r=radio_ptr(); return r? *(u8**)(r+0x28) : 0; }
/* scope span: 37 bars at 5 / 6.25 / 10 / 12.5 / 25 kHz.  Span code in EEPROM byte 0xFC (bits 0-2), just
   after the 0x60-byte settings block 0x9C..0xFB: no stock code reads or writes it (only the factory-reset
   copy of 100 bytes from 0xCCF4 covers it).  Code 0 (blank EEPROM / any other value) = 6.25 kHz. */
#define EE_SPAN 0xfc
/* D024: PTT Delay code in EEPROM byte 0xFD (also outside the 0x60-byte settings block; only the factory-reset
   copy covers it): 1..7 = row of PD_MS, anything else (blank 0x00 / 0xFF) = Off */
#define EE_PD 0xfd
#ifdef TEMPEST_CUSTOM_THEME
__attribute__((noinline)) static int scan_has_rx_tone(const u8 *radio){
  const u8 *record=*(const u8 *const*)(radio+0x144);
  return record && (channel_tone(record,0)[0]&0xc0);
}
#define EE_CUSTOM 0xfe
#define EE_CUSTOM_LED 0xff
#define CUSTOM_LED_LEGACY_TAG 0xd0
#define CUSTOM_LED_TAG 0x80
/* The factory scan callback runs nominally every 10 ms. */
#define STOCK_SCAN_TICKS 13
#define FAST_SCAN_TICKS 10
#define EMPTY_SCAN_TICKS 6
#define SCAN_RSSI_MARGIN 12             /* BK4819 RSSI units are 0.5 dB. */
#define SCAN_POLL_MAX_AGE 25u            /* RTOS ticks at 1 kHz, one stock RX poll plus margin. */
#define SLOW_FLASH_HALF_TICKS (4*STOCK_SCAN_TICKS)
#define SLOW_FLASH_PERIOD (2*SLOW_FLASH_HALF_TICKS)
/* The status light has red and green channels. The swatches are screen
   approximations; red_mix gives the share of the fixed brightness assigned to PA9. */
static const struct { const char *name; u32 rgb; u8 red_mix; } LED_COLORS[]={
  {"Green",0x35BA43u,0},{"Yellow-green",0x9AB933u,4},{"Amber",0xD6A123u,8},
  {"Orange",0xD96524u,12},{"Red",0xDF4141u,16}
};
#define LED_COLOR_COUNT (sizeof(LED_COLORS)/sizeof(LED_COLORS[0]))
enum { THEME_LCARS=3, CUSTOM_THEME=4, THEME_LOGGING_ROW=5 };
/* Keep User's existing EEPROM code 3 and use the next free code for LCARS.
   The same mapping translates in both directions. */
static u8 theme_code(u8 index){ return index<3? index : index^7u; }
#define LOGGING_TITLE "Logging Info"
#define CUSTOM_OPTION_TAG 0x40
#define CUSTOM_PREVIOUS_TAG 0xc0
#define CUSTOM_LEGACY_TAG 0xa0
#define CUSTOM_EXTRA_PALETTE 0x80
#define CUSTOM_PALETTE_MASK (0x23 | CUSTOM_EXTRA_PALETTE)
enum { PALETTE_LCARS=7, FIRST_EXTRA_PALETTE=8, STORED_LCARS=11,
       STORED_PALETTE_COUNT=12, CUSTOM_PALETTE_COUNT=8 };
/* Keep the EEPROM IDs stable. Old selections use these menu rows:
   Slate -> Dark; GitHub Light -> Stock; Glacier -> Paper; Midnight Plum -> Dracula. */
static const u8 PALETTE_ROWS[STORED_PALETTE_COUNT]={0,1,2,1,0,3,4,5,6,6,5,PALETTE_LCARS};
static const u8 PALETTE_IDS[CUSTOM_PALETTE_COUNT]={0,1,2,5,6,7,8,STORED_LCARS};
#define CUSTOM_STOCK_FONT 4
#define CUSTOM_HIDE_METER 8
#define CUSTOM_SLOW_FLASH 16
#define CUSTOM_DEFAULT (CUSTOM_STOCK_FONT|CUSTOM_SLOW_FLASH)  /* Stock colours and font, meter on */
static int custom_active(void){
  return S->magic==SMAGIC && (S->theme>=THEME_LCARS || (S->profile_mask&(1u<<S->theme)));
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
  if (S->theme==THEME_LCARS) return PALETTE_LCARS;
  if (S->theme!=CUSTOM_THEME) return S->theme;
  return S->palette_is_user? PALETTE_ROWS[S->palette_base] : custom_preset();
}
static int lcars_active(void){ return S->magic==SMAGIC && theme_palette()==PALETTE_LCARS; }
#ifdef TEMPEST_LCARS_KEYPRESS
/* The stock keyboard sound schedules one PWM note. Keep its speaker routing
   and stop timer, and reserve a note code for the sample from Keypress 3. */
enum { LCARS_KEYPRESS_NOTE=0xfffe, LCARS_KEYPRESS_MS=145,
       LCARS_KEYPRESS_LEAD_UPDATES=1500, LCARS_KEYPRESS_SAMPLES=912 };
typedef struct { u16 hz, padding; u32 ms; } beep_note_t;
typedef struct {
  u16 channel, position, phase, configured, length, reserved;
  volatile u16 *compare, *timer;
} keypad_pwm_t;

void lcars_keypress(void *radio, u32 backend, u32 speaker, u32 count, const beep_note_t *notes, u32 repeats){
  static const beep_note_t keypress={LCARS_KEYPRESS_NOTE,0,LCARS_KEYPRESS_MS};
  FN(0xf91c,void(*)(void*,u32,u32,u32,const beep_note_t*,u32))
    (radio,backend,speaker,count,lcars_active()? &keypress : notes,repeats);
}

void lcars_pwm_start(u32 timer, u32 channel, u32 hz){
  if (hz!=LCARS_KEYPRESS_NOTE){
    FN(0xc78a,void(*)(u32,u32,u32))(timer,channel,hz);
    return;
  }
  /* The stock initializer enables the priority-0xf0 PWM interrupt. Keep
     that IRQ masked until the first sample and its sentinel are installed. */
  u32 mask;
  __asm__ volatile("mrs %0, basepri; msr basepri_max, %1" : "=&r"(mask) : "r"(0xf0u) : "memory");
  FN(0xc78a,void(*)(u32,u32,u32))(timer,channel,4000);
  volatile keypad_pwm_t *pwm=(volatile keypad_pwm_t*)0x1fff934c;
  pwm->position=0;
  pwm->length=0;
  __asm__ volatile("msr basepri, %0" : : "r"(mask) : "memory");
}

void lcars_pwm_sample(volatile keypad_pwm_t *pwm){
#ifdef TEMPEST_TAHOMA
  const u8 *samples=(const u8*)0x6dae4u;  /* Freed by the fixed Tahoma ASCII face. */
#else
  const u8 *samples=(const u8*)0x7fdb4u;
#endif
  /* The stock compare ISR runs at 100 kHz. Start the 8 kHz clip
     after 15 ms for speaker settling, then hold neutral duty to stop. */
  u32 position=pwm->position;
  u32 value=16;
  if (position<LCARS_KEYPRESS_LEAD_UPDATES+LCARS_KEYPRESS_SAMPLES*25u/2u){
    if (position>=LCARS_KEYPRESS_LEAD_UPDATES){
      u32 bit=((position-LCARS_KEYPRESS_LEAD_UPDATES)*2u/25u)*5u;
      const u8 *packed=samples+(bit>>3);
      value=((packed[0]|((u32)packed[1]<<8))>>(bit&7u))&31u;
    }
    pwm->position=position+1;
  }
  *pwm->compare=(u32)pwm->timer[2]*value>>6;
}
#endif
static u16 active_palette_overrides(void){ return S->palette_is_user? S->palette_enabled : 0; }
enum { DISPLAY_TAKEOVER=2, DISPLAY_SOFTKEYS=4, DISPLAY_PLAIN_CARDS=8, PALETTE_NO_USER=16,
       PALETTE_RESET_PENDING=32, DISPLAY_MDC_MUTE=64, DISPLAY_LCARS_TITAN=128 };
static int lcars_titan(void){ return (S->custom_display&DISPLAY_LCARS_TITAN)!=0; }
static int custom_minimal(void){ return custom_active() && S->custom_minimal; }
static int hide_main_bar(void){
  return lcars_active() || S->sk_hide || (custom_active() && !(S->custom_display&DISPLAY_SOFTKEYS));
}
static int floating_cards(void){ return custom_active() && !(S->custom_display&DISPLAY_PLAIN_CARDS); }
static int custom_meter_hidden(void){ return CFG.enable && custom_active() && (S->custom_options&CUSTOM_HIDE_METER); }
#define SWATCH_COLS 6
/* 0 inherits the selected preset; it has no RGB value of its own. */
static const u32 SWATCH_RGB[]={
  0,0x000000u,0x232831u,0x626B76u,0xB4BDC7u,0xFFFFFFu,
  0x121E36u,0x1E3C8Cu,0x0000FFu,0x00B2EDu,0x77BBF7u,0xD8EAFFu,
  0x0D302Bu,0x125347u,0x138477u,0x35BA9Au,0x71DDBDu,0xD1F4DEu,
  0x352719u,0x674627u,0xA36F21u,0xD6A123u,0xFBCF62u,0xFFF0CCu,
  0x391D29u,0x6F2F48u,0xA83F57u,0xDF6477u,0xF4A9C6u,0xFFE1ECu,
  0x22132Fu,0x4C245Du,0x6436A3u,0x8954D6u,0xB592F0u,0xE4D5FAu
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
#define PROFILE_OPTIONS_MASK (CUSTOM_STOCK_FONT|CUSTOM_HIDE_METER|CUSTOM_SLOW_FLASH)
#define PROFILE_DISPLAY_MASK (DISPLAY_TAKEOVER|DISPLAY_SOFTKEYS|DISPLAY_PLAIN_CARDS|DISPLAY_MDC_MUTE)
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
static int palette_read(u8 *p,u8 *writable,int slot){
  if (!record_read(p,PALETTE_BYTES,EE_PALETTE,PALETTE_MAGIC,writable,slot) ||
      p[5]>=STORED_PALETTE_COUNT) return 0;
  for (int i=0;i<COLOR_ROLES;i++) if (p[7+i]>=SWATCH_COUNT) return 0;
  return 1;
}
static int palette_latest(u8 *a,u8 *b,u8 *writable){
  int valid_a=palette_read(a,writable,0), valid_b=palette_read(b,writable,1);
  if (!valid_a && !valid_b) return -1;
  return valid_b && (!valid_a || (u8)(b[4]-a[4])<128u);
}

/* Called by the picture splash before the normal UI state has been created. */
int lcars_boot_selected(void){
  u8 theme;
  if (!EE_READ(EE_SPAN,&theme,1)) return 0;
  theme>>=5;
  if (theme==theme_code(THEME_LCARS)) return 1;
  if (theme!=theme_code(CUSTOM_THEME)) return 0;
  u8 a[PALETTE_BYTES], b[PALETTE_BYTES], writable=0;
  int slot=palette_latest(a,b,&writable);
  if (slot>=0){
    const u8 *record=slot? b : a;
    if (record[6]&PALETTE_RESET_PENDING) return 0;
    if (record[6]&1) return record[5]==STORED_LCARS;
  }
  u8 options;
  return EE_READ(EE_CUSTOM,&options,1) && (options&0xe3)==(CUSTOM_EXTRA_PALETTE|(STORED_LCARS&3));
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
  int second=palette_latest(a,b,&S->palette_writable);
  if (second<0) return;
  const u8 *p=second? b : a;
  S->palette_slot=(u8)second;
  S->palette_generation=p[4];
  S->palette_base=p[5];
  S->palette_is_user=p[6]&1u;
  S->custom_display=p[6]&PROFILE_DISPLAY_MASK;  /* ignores the retired User scan-display bit */
  S->palette_have=!(p[6]&PALETTE_NO_USER);
  S->user_reset_pending=!!(p[6]&PALETTE_RESET_PENDING);
  apply_swatches(p+7);
}
static int record_commit(u32 address,u8 *p,int count){
  int slot=S->palette_slot^1u;
  if (!(S->palette_writable&(1u<<slot))) return 0;
  p[4]=S->palette_generation+1u;
  u16 crc=record_crc(p,count);
  p[count-2]=(u8)crc; p[count-1]=(u8)(crc>>8);
  if (!EE_WRITE(address+EE_PALETTE_PAGE*slot,1,p,count)) return 0;
  S->palette_slot=(u8)slot;
  S->palette_generation=p[4];
  return 1;
}
static int palette_commit(u8 base,u8 flags,const u8 *colors){
  u8 p[PALETTE_BYTES]={'T','M','P','1'};
  p[5]=base;
  p[6]=flags;
  for (int i=0;i<COLOR_ROLES;i++) p[7+i]=colors? colors[i] : 0;
  return record_commit(EE_PALETTE,p,PALETTE_BYTES);
}
static int palette_save(u8 base,u8 is_user,const u8 *colors){
  if (S->theme<CUSTOM_THEME){
    apply_swatches(colors);
    return profile_save();
  }
  u8 have=is_user || S->palette_have;
  u8 flags=is_user|(S->custom_display&PROFILE_DISPLAY_MASK)|(have? 0 : PALETTE_NO_USER);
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
  const unsigned legacy_scan=1u;
  if (!record_read(p,PROFILE_BYTES,profile_address(theme),PROFILE_MAGIC,writable,slot) ||
      (p[5]&~PROFILE_OPTIONS_MASK) || (p[6]&~(PROFILE_DISPLAY_MASK|legacy_scan|
      (theme==THEME_LCARS? DISPLAY_LCARS_TITAN : 0))) || (p[7]>>3)>=LED_COLOR_COUNT) return 0;
  for (int i=0;i<COLOR_ROLES;i++) if (p[8+i]>=SWATCH_COUNT) return 0;
  p[6]&=~legacy_scan;
  return 1;
}
static u32 profile_defaults_word(u8 theme){
  /* Options, display bits and scan/font options in profile record order. */
  if (theme==THEME_LCARS){
#if defined(TEMPEST_TAHOMA) || defined(TEMPEST_ANTONIO)
    return (2u<<16)|(DISPLAY_TAKEOVER<<8);
#else
    return CUSTOM_STOCK_FONT|(DISPLAY_TAKEOVER<<8);
#endif
  }
  return CUSTOM_STOCK_FONT|(PROFILE_DEFAULT_DISPLAY<<8);
}
static int profile_customized(const u8 *p,u8 theme){
  u32 changes=(rd32(p+4)>>8)^profile_defaults_word(theme);
#ifdef TEMPEST_TAHOMA
  /* Older profiles retain their font bits for compatibility. The fixed face
     is independent of those bits, so they cannot mark a theme customized. */
  changes&=~(CUSTOM_STOCK_FONT|(2u<<16));
#endif
  if (changes) return 1;
  for (int i=0;i<COLOR_ROLES;i++) if (p[8+i]) return 1;
  return 0;
}
static void profile_defaults(void){
  u32 defaults=profile_defaults_word(S->theme);
  S->custom_options=(u8)defaults;
  S->custom_display=(u8)(defaults>>8);
  set_scan_options((u8)(defaults>>16));
  apply_swatches(0);
}
static void profiles_load(void){
  S->profile_mask=0;
  for (u8 theme=0;theme<CUSTOM_THEME;theme++){
    u8 a[PROFILE_BYTES], b[PROFILE_BYTES], writable=0;
    int valid_a=profile_read(a,theme,&writable,0), valid_b=profile_read(b,theme,&writable,1);
    int second=valid_b && (!valid_a || (u8)(b[4]-a[4])<128u);
    const u8 *p=second? b : valid_a? a : 0;
    if (p && profile_customized(p,theme)) S->profile_mask|=(u8)(1u<<theme);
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
  u8 p[PROFILE_BYTES]={'P','R','F','1'};
  p[5]=S->custom_options; p[6]=S->custom_display; p[7]=scan_options();
  for (int i=0;i<COLOR_ROLES;i++) p[8+i]=S->palette_colors[i];
  if (!record_commit(profile_address(S->theme),p,PROFILE_BYTES)){
    profiles_load();
    return 0;
  }
  u8 bit=(u8)(1u<<S->theme);
  S->profile_mask=(S->profile_mask&~bit)|(profile_customized(p,S->theme)? bit : 0);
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
#define STOCK_SCAN_FLASH (*(const volatile u8*)0x1fffa8d9u)

static int custom_scan_led(void){
  if (!custom_active()) return 0;
  const volatile u8 *radio=(const volatile u8*)S->custom_scan_radio;
  return radio && radio[0xc]==3 && (radio[0xd]==0 || radio[0xd]==2);
}
#define STOCK_SCAN_STATE ((const volatile u8*)0x1fffab28u)
#define STOCK_SCAN_TX_CONDITION (*(const volatile u8*)0x20018c8au)

/* Use the stock decoder's accepted tone in the same RX poll that saw it. */
u32 custom_scan_tone(u8 *radio,const u8 *decode,u32 irq,u8 *result){
  u32 match=FN(0xa270,u32(*)(u8*,const u8*,u32,u8*))(radio,decode,irq,result);
  if (match && radio[0xc]==3 && (RXDRV[0]&1)) S->scan_tone_matched=1;
  return match;
}

u32 custom_scan_hold(const u8 *radio,u32 hang){
  if (radio[0xc]==3 && !STOCK_SCAN_STATE[0xb] &&
      (STOCK_SCAN_TX_CONDITION&0xf) && !S->scan_tone_matched){
    /* A carrier-only visit cannot start or extend the timer. Preserve a
       countdown already granted on the preceding matched visit. */
    return *(const volatile u16*)(STOCK_SCAN_STATE+0x10);
  }
  return hang;
}

static int scan_idle(const u8 *radio){
  return radio && radio[0xc]==3 && radio[0xd]==0 && !(RXDRV[0]&1);
}

/* The stock flush validates and clears these bounds. Its rectangle sender
   takes a pointer to the first visible pixel and uses a 160-pixel row stride. */
void scan_flush_lcd(int x0,int y0,int x1,int y1,const u16 *pixels){
  typedef void (*lcd_send_t)(int,int,int,int,const u16*);
  lcd_send_t send=FN(0xceb2,lcd_send_t);
  if (S->magic==SMAGIC && S->hdlg && scan_idle((const u8*)S->custom_scan_radio)){
    const volatile u16 *dirty=(const volatile u16*)0x1fff944cu;
    int left=dirty[0], top=dirty[1], right=dirty[2], bottom=dirty[3];
    if (left<=right && top<=bottom && right<=x1 && bottom<=y1){
      send(left,top,right,bottom,pixels+160*top+left);
      return;
    }
  }
  send(x0,y0,x1,y1,pixels);
}

static int scan_rssi_low(u32 rssi){
  return rssi && rssi+SCAN_RSSI_MARGIN <= *(const volatile u16*)(RXDRV+0x1c);
}

static int scan_can_check_empty(const u8 *radio){
  return !RXDRV[0xa] && !*(const volatile u16*)(RXDRV+0x22) && !(radio[8]&0x0a) && !(radio[9]&0x80);
}

/* Use the RSSI just written by the stock RX poll. Two low samples after
   a retune are required, and near-threshold signals keep their normal dwell. */
static void scan_sample(const u8 *radio){
  if (!S->custom_scan_fast || !scan_idle(radio) || !scan_can_check_empty(radio) ||
      !scan_rssi_low(*(const u16*)(radio+0x1e))){
    S->scan_empty_polls=0;
    return;
  }
  const u32 now=RTOS_TICKS;
  if (now-S->scan_poll_tick>SCAN_POLL_MAX_AGE) S->scan_empty_polls=0;
  S->scan_poll_tick=now;
  if (S->scan_empty_polls<2) S->scan_empty_polls++;
}

/* Keep stock in charge of advancing the list, RX holds and resume policy. */
u32 custom_scan_interval(const void *ctx,u32 elapsed){
  if (custom_scan_led() && (S->custom_options&CUSTOM_SLOW_FLASH)){
    u8 next=S->custom_blink_ticks+1u;
    S->custom_blink_ticks=next>=SLOW_FLASH_PERIOD? 0 : next;
  }
  /* Only advance early at the two intended checkpoints. If either
     passes without a hop, the stock deadline still resets the counter. */
  if ((elapsed!=EMPTY_SCAN_TICKS && elapsed!=FAST_SCAN_TICKS) ||
      !custom_active() || !S->custom_scan_fast) return STOCK_SCAN_TICKS;
  const u8 *radio=*(const u8 *const*)((const u8*)ctx+4);
  if (!scan_idle(radio) || !*(const u8 *const*)(radio+0x144)) return STOCK_SCAN_TICKS;
  if (elapsed==EMPTY_SCAN_TICKS && S->scan_empty_polls==2 && scan_can_check_empty(radio) &&
      RTOS_TICKS-S->scan_poll_tick<=SCAN_POLL_MAX_AGE &&
      (bk_read(0x30)&1u) && scan_rssi_low(bk_read(0x67)&0x1ffu) &&
      !(bk_read(0x0c)&0xc402u)){      /* hardware squelch, CTCSS or either DCS polarity */
    S->scan_empty_polls=0;
    return EMPTY_SCAN_TICKS;
  }
  return elapsed==FAST_SCAN_TICKS && !scan_has_rx_tone(radio)? FAST_SCAN_TICKS : STOCK_SCAN_TICKS;
}
void custom_scan_pa9(void *ctx,u32 on){
  if (custom_scan_led() && S->custom_led_active){ S->custom_led_red=(u8)on; return; }
  STOCK_SCAN_PA9(ctx,on);
}
void custom_scan_status(void *ctx,u32 on){
  if (custom_scan_led()) return;
  u8 *radio=*(u8**)((u8*)ctx+4);
  const u32 *vtable=*(const u32**)(radio+0x8c);
  ((void(*)(u32,u32))vtable[6])(0,on);
}
static void mdc_fast_poll(void);
void custom_systick(void){
  mdc_fast_poll();
  if (!custom_scan_led()){
    if (S->magic==SMAGIC && S->custom_led_active){
      /* Preserve any new stock writes across the handoff. The stock PA13
         driver caches its requested state, even if it skipped a GPIO write. */
      u16 out=SCAN_LED_OUT;
      u16 scan_output=(u16)S->custom_led_output<<9;
      u16 owned=(SCAN_PA9|SCAN_PA13)&~(out^scan_output);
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
    S->custom_led_phase=0;
    S->custom_led_active=1;
  }
  int lit=(S->custom_options&CUSTOM_SLOW_FLASH)?
    S->custom_blink_ticks<SLOW_FLASH_HALF_TICKS : STOCK_SCAN_FLASH;
  u8 on=0;
  if (lit){
    /* Keep one LED channel on throughout the lit phase. The accumulator
       divides those ticks between red and green for the mixed colors. */
    unsigned phase=S->custom_led_phase+LED_COLORS[S->custom_led_color].red_mix;
    on=phase>=16u? SCAN_PA9>>9 : SCAN_PA13>>9;
    S->custom_led_phase=(u16)(phase&15u);
  }
  u8 previous=S->custom_led_output;
  if (on!=previous){
    if (previous&~on) SCAN_LED_CLEAR=(u16)(previous&~on)<<9;
    if (on&~previous) SCAN_LED_SET=(u16)(on&~previous)<<9;
    S->custom_led_output=on;
  }
}
#ifdef TEMPEST_FONT_BANK
#define CUSTOM_FONT_BANK ((const u32*)0x7c740u)
#ifdef TEMPEST_NATIVE_DIGITS
#define CUSTOM_FONT_MAX_RANGES 16u
#else
#define CUSTOM_FONT_MAX_RANGES 48u
#endif
#define CUSTOM_FONT_MAGIC 0x31544643u  /* CFT1 */
#ifdef TEMPEST_TYPEFACE
#define TYPEFACE_BANK ((const u32*)0x7cc70u)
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
#ifdef TEMPEST_FONT_PICKER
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
#endif
#else
#define theme_palette() (S->theme)
#endif
static const u16 SPAN_STEP[5]={6250,5000,10000,12500,25000};
#ifdef TEMPEST_CUSTOM_THEME
__attribute__((noinline))
#endif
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
      S->custom_options=(p&(CUSTOM_HIDE_METER|CUSTOM_SLOW_FLASH))|CUSTOM_STOCK_FONT|palette;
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
#ifdef TEMPEST_CUSTOM_THEME
  u8 saved=b>>5;
  S->theme=saved<=4? theme_code(saved) : 0;       /* erased 0xFF remains Stock */
  theme_settings_load();
#else
  S->theme = (u8)((b>>5)&3);                      /* D020: bits 5-6 = theme */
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

#ifdef TEMPEST_CUSTOM_THEME
enum {
  MDC_SYNC = 1u<<1, MDC_FIFO = 1u<<12, MDC_FINISHED = 1u<<13,
  MDC_IRQS = MDC_SYNC|MDC_FIFO|MDC_FINISHED,
  MDC_STOCK_DTMF = 0x0800, MDC_IRQ_HANDLED = 0x10000,
  MDC_SYNC_32 = 1u<<3, MDC_RX = 0x1000|MDC_SYNC_32, MDC_SYNC_STATUS = 0xc0,
  MDC_CARRIER = 1u<<1,  /* BK4819 REG_0C hardware squelch result */
  MDC_SEEN_IRQ=1, MDC_SEEN_RX=2, MDC_SEEN_POLL=4, MDC_SEEN_SYNC=8,
  MDC_FROM_LATCH=1, MDC_FROM_IRQ, MDC_FROM_COALESCED, MDC_FROM_FIFO=5,
  MDC_FROM_DOS=6,
  MDC_AF_MODE = 0x0f00, MDC_AF_FM = 0x0100, MDC_TIMEOUT_MS = 125, MDC_PROBE_MS = 250,
  MDC_TONE_SLOT = 1, MDC_TONE_ENABLES = 0x8080,
  MDC_DISPLAY_TICKS = 10000
};

enum { MDC_END_DEADLINE=1, MDC_END_RX_EXIT, MDC_END_REPLACED=7, MDC_END_TONE=5, MDC_END_CONFIG=6 };

/* Match the last four on-air sync bytes as in OneOfEleven's BK4819 driver.
   The seven FIFO words then contain the payload only. */
static const struct { u16 value; u8 reg; } MDC_REGS[MDC_REG_COUNT] = {
  {MDC_RX,0x59}, {0x00e0,0x70}, {0x3065,0x72}, {0x3f03,0x58},
  {0x7240,0x5a}, {0x99a7,0x5b}, {0x5625,0x5c}, {0x0201,0x5e},
  {(2*MDC_FRAME_WORDS-1)<<8,0x5d}
};

static int mdc_enabled(void){
  return custom_active() && (S->custom_display&DISPLAY_MDC_MUTE);
}

static void logging_refresh(void){
  if (S->pg_which==PAGE_LOGGING && S->pg_ov) WM_Invalidate(S->pg_ov);
}

static void log_event(u8 kind,u16 id){
  u8 slot=S->log_next;
  S->events[slot]=(radio_event_t){RTOS_TICKS,id,kind};
  S->log_next=(u8)((slot+1)%LOG_CAPACITY);
  if (S->log_count<LOG_CAPACITY) S->log_count++;
  S->mdc_log_dirty=1;
}

extern void mdc_bk_write_raw(u32 reg,u32 value);

#ifdef TEMPEST_MDC_DOS
enum { MDC_DOS_MODE = 0x8c61 };
enum { MDC_TRAILING_MS = 225 };

static void mdc_dos_set(int on){
  S->mdc_dos=(u8)on;
  if (!on) mdc_bk_write_raw(0x24,0);
  /* The HA1UV stock driver initializes these two slots to 0x006f/0x106b.
     The trial 1200/1800 Hz coefficients follow the stock detector table. */
  mdc_bk_write_raw(0x09,on? 0x0050 : 0x006f);
  mdc_bk_write_raw(0x09,on? 0x101d : 0x106b);
  if (on) mdc_bk_write_raw(0x24,MDC_DOS_MODE);
}
#endif

static u32 mdc_owned_irqs(void){
#ifdef TEMPEST_MDC_DOS
  if (S->mdc_dos) return MDC_IRQS|MDC_STOCK_DTMF;
#endif
  return MDC_IRQS;
}

static void mdc_rearm(void){
  S->mdc_frame_pending=0;
  S->mdc_frame_irqs=0;
  bk_write(0x59,0xc000|MDC_SYNC_32);    /* Clear both FSK FIFOs before enabling RX. */
  bk_write(0x59,MDC_RX);
  S->mdc_fifo_words=0;
}

static void mdc_sync(u8 source){
  if (source<MDC_FROM_DOS){
    S->mdc_latch=S->mdc_frame_pending=1;
    S->mdc_observed|=MDC_SEEN_SYNC;
  }
  if (S->mdc_syncs<255) S->mdc_syncs++;
  if (source==MDC_FROM_FIFO && S->mdc_fifo_matches<255) S->mdc_fifo_matches++;
  S->mdc_trace.ready=S->mdc_ready;
  S->mdc_trace.audio_open=S->mdc_audio_open;
  S->mdc_trace.sync=RTOS_TICKS;
  S->mdc_trace.muted=S->mdc_trace.restored=0;
  S->mdc_trace.vector=0;
  S->mdc_trace.source=source;
  S->mdc_trace.blocked=S->mdc_end_reason=0;
  S->mdc_trace.af_before=(u16)bk_read(0x47);
}

static void mdc_note_mute(void){
  mdc_hold_t *hold=S->mdc_active;
  if (hold->blocked) return;
  hold->blocked=1;
  if (hold==S->mdc_latest){
    S->mdc_trace.blocked=1;
    S->mdc_trace.muted=RTOS_TICKS;
  }
  if (S->mdc_mutes<255) S->mdc_mutes++;
  S->mdc_log_dirty=1;
}

static void mdc_gate(mdc_hold_t *hold,u16 af){
  S->mdc_active=hold;
  S->mdc_af=af;
  if ((af&MDC_AF_MODE)==MDC_AF_FM){
    mdc_bk_write_raw(0x47,af&~MDC_AF_MODE);
    if (!(bk_read(0x47)&MDC_AF_MODE)) mdc_note_mute();
  }
}

static void mdc_ungate(void){
  if (!S->mdc_active) return;
  S->mdc_active=0;
  if ((S->mdc_af&MDC_AF_MODE)==MDC_AF_FM) mdc_bk_write_raw(0x47,S->mdc_af);
}

static void mdc_finish(mdc_hold_t *hold,u8 reason){
  if (hold==S->mdc_active) mdc_ungate();
  if (hold==S->mdc_latest){
    S->mdc_latest=0;
    S->mdc_trace.restored=RTOS_TICKS;
    S->mdc_end_reason=reason;
  }
  log_event(hold->blocked? LOG_MDC_MUTED : LOG_MDC_NO_AUDIO,0);
  hold->hz=0;
}

/* Deadline expiry and RX shutdown both retire parked holds without
   affecting the FM gate of an unrelated frequency. */
__attribute__((minsize,noinline)) static void mdc_end_holds(u8 reason){
  u32 now=RTOS_TICKS;
  for (mdc_hold_t *hold=S->mdc_holds;hold<S->mdc_holds+MDC_HOLD_COUNT;hold++){
    if (!hold->hz) continue;
    if (reason==MDC_END_DEADLINE && now-hold->started<hold->timeout){
#ifdef TEMPEST_MDC_DOS
      /* End an extended hold early only after stock has shut the audio gate. */
      if (now-hold->started<S->mdc_timeout_ticks || hold!=S->mdc_active ||
          (S->mdc_af&MDC_AF_MODE)==MDC_AF_FM || (RXDRV[0]&1)) continue;
#else
      continue;
#endif
    }
    mdc_finish(hold,reason);
  }
}

static void mdc_begin(u8 source){
  if (!S->home) return;
  mdc_hold_t *slot=S->mdc_holds;
  for (mdc_hold_t *hold=S->mdc_holds;hold<S->mdc_holds+MDC_HOLD_COUNT;hold++){
    if (!hold->hz){ slot=hold; break; }
    if ((s32)(hold->started-slot->started)<0) slot=hold;
  }
  if (slot->hz) mdc_finish(slot,MDC_END_REPLACED);
  mdc_sync(source);
  u16 timeout=S->mdc_timeout_ticks;
#ifdef TEMPEST_MDC_DOS
  /* An established carrier with FM audio open suggests an end-of-call burst. */
  if (S->mdc_dos && S->mdc_carrier_since && (RXDRV[0]&1) &&
      S->mdc_trace.sync-S->mdc_carrier_since>=S->mdc_established_ticks &&
      (S->mdc_trace.af_before&MDC_AF_MODE)==MDC_AF_FM) timeout=S->mdc_tail_ticks;
#endif
  *slot=(mdc_hold_t){.hz=S->home,.started=S->mdc_trace.sync,.timeout=timeout};
  S->mdc_latest=slot;
  mdc_gate(slot,S->mdc_trace.af_before);
  S->mdc_log_dirty=1;
}

__attribute__((minsize,noinline)) static void mdc_disarm(u8 reason){
  S->mdc_pause++;
  S->mdc_awake_now=0;
  mdc_ungate();
  /* A watch hop releases the hardware gate and keeps the old deadline. */
  if (reason) mdc_end_holds(reason);
  if (!S->mdc_armed){ S->mdc_pause--; return; }
  S->mdc_armed=0;
  S->mdc_setup=S->mdc_latch=S->mdc_fifo_words=0;
  u32 mask=bk_read(0x3f);
  bk_write(0x3f,(mask&~mdc_owned_irqs())|S->mdc_irq_mask);
#ifdef TEMPEST_MDC_DOS
  if (S->mdc_dos) mdc_dos_set(0);
#endif
  for (u32 i=0;i<MDC_REG_COUNT;i++){
    u32 reg=MDC_REGS[i].reg;
    if (bk_read(reg)==MDC_REGS[i].value) bk_write(reg,S->mdc_saved[i]);
  }
  S->mdc_log_dirty=1;
  S->mdc_pause--;
}

/* Follow stock's latest AF selection. Guard FM audio even when the
   sync arrived before stock was ready to open the receive speaker. */
__attribute__((minsize)) void mdc_write_guarded(u32 reg,u32 value){
  if (S->magic!=SMAGIC || !S->mdc_armed){
    mdc_bk_write_raw(reg,value);
    return;
  }
  S->mdc_pause++;
  if (reg==0x70){
    if (value&MDC_TONE_ENABLES) mdc_disarm(MDC_END_TONE);
    else {
      /* Stock can clear the tone generator during a same-channel RX restart. */
      S->mdc_saved[MDC_TONE_SLOT]=(u16)value;
      value=MDC_REGS[MDC_TONE_SLOT].value;
    }
  } else if (reg==0x3f){
    u32 owned=mdc_owned_irqs();
    S->mdc_irq_mask=(u16)(value&owned);
    value|=owned;
#ifdef TEMPEST_MDC_DOS
  } else if (reg==9){
    if (S->mdc_dos){
      S->mdc_pause--;
      return;
    }
  } else if (reg==0x24){
    if (S->mdc_dos){
      if (value) mdc_disarm(MDC_END_TONE);
      else value=MDC_DOS_MODE;
    }
#endif
  } else {
    if (S->mdc_active) S->mdc_af=(u16)value;
    if ((value&MDC_AF_MODE)==MDC_AF_FM){
      S->mdc_audio_open=RTOS_TICKS;
      if (S->mdc_active){
        if (S->mdc_active==S->mdc_latest && !S->mdc_trace.audio_open) S->mdc_trace.audio_open=S->mdc_audio_open;
        mdc_note_mute();
        value&=~MDC_AF_MODE;
      }
    }
  }
  mdc_bk_write_raw(reg,value);
  S->mdc_pause--;
}

static int mdc_configured(void){
#ifdef TEMPEST_MDC_DOS
  if (S->mdc_dos && bk_read(0x24)!=MDC_DOS_MODE) return 0;
#endif
  for (u32 i=0;i<MDC_REG_COUNT;i++)
    if (bk_read(MDC_REGS[i].reg)!=MDC_REGS[i].value) return 0;
  u32 owned=mdc_owned_irqs();
  return (bk_read(0x3f)&owned)==owned;
}

static void mdc_mark_awake(void){
#ifdef TEMPEST_MDC_DOS
  S->mdc_carrier_since=0;
#endif
  S->mdc_awake_now=1;
  if (!S->mdc_active){
    S->mdc_latch=S->mdc_audio_open=0;
    if (S->mdc_latest) mdc_end_holds(MDC_END_DEADLINE);
    for (mdc_hold_t *hold=S->mdc_holds;hold<S->mdc_holds+MDC_HOLD_COUNT;hold++){
      if (hold->hz && hold->hz==S->home){
        S->mdc_latch=1;
        mdc_gate(hold,(u16)bk_read(0x47));
        break;
      }
    }
  }
  S->mdc_ready=S->mdc_last_sample=S->mdc_last_poll=RTOS_TICKS;
}

static int mdc_rx_allowed(const u8 *radio){
  if (!CFG.enable || !mdc_enabled() || !radio || radio[0xd]==1 || (radio[8]&2)) return 0;
  if (radio[0xc]==2) return 1;
  if (radio[0xc]!=3) return 0;
  /* Keep the stock decoder and its interrupts during a coded scan dwell. */
  return !scan_has_rx_tone(radio);
}

__attribute__((minsize,noinline)) static void mdc_arm(void){
  /* Tone 2 and other FSK users share these registers. */
  if ((bk_read(0x70)&MDC_TONE_ENABLES) || (bk_read(0x58)&1)) return;
  for (u32 i=0;i<MDC_REG_COUNT;i++){
    u32 reg=MDC_REGS[i].reg;
    S->mdc_saved[i]=(u16)bk_read(reg);
    if (i) bk_write(reg,MDC_REGS[i].value);
  }
  mdc_rearm();
#ifdef TEMPEST_MDC_DOS
  if (!bk_read(0x24)) mdc_dos_set(1);
#endif
  u32 mask=bk_read(0x3f), owned=mdc_owned_irqs();
  S->mdc_irq_mask=(u16)(mask&owned);
  bk_write(0x3f,mask|owned);
  S->mdc_armed=1;
  S->mdc_probe=RTOS_TICKS;
  u32 hz=pd_hz();
  S->mdc_timeout_ticks=(u16)((hz*MDC_TIMEOUT_MS+999)/1000);
  S->mdc_probe_ticks=(u16)((hz*MDC_PROBE_MS+999)/1000);
#ifdef TEMPEST_MDC_DOS
  S->mdc_tail_ticks=(u16)((hz*MDC_TRAILING_MS+999)/1000);
  S->mdc_established_ticks=(u16)((hz*3+3)/4);  /* 750 ms, rounded up to a scheduler tick */
#endif
  mdc_mark_awake();
  S->mdc_setup=mdc_configured()? 1 : 2;
  S->mdc_log_dirty=1;
}

static void mdc_awake(void){
  if (!mdc_rx_allowed(radio_ptr())){
    if (S->magic==SMAGIC) mdc_disarm(MDC_END_RX_EXIT);
    return;
  }
  if (S->mdc_armed){
    /* An RX restart on the same frequency can arrive during a frame. */
    if (!S->mdc_awake_now){
      mdc_rearm();
      mdc_mark_awake();
    }
  } else mdc_arm();
}

/* These are the final writes of stock RX setup and battery-save wake, respectively. */
__attribute__((minsize)) void mdc_rx_start(u32 unused,u32 power){
  (void)unused;
  S->mdc_pause++;
  bk_write(0x30,power);
  if (power&1) mdc_awake();
  S->mdc_pause--;
}

__attribute__((minsize)) void mdc_rx_power(u32 unused,u32 power){
  (void)unused;
  S->mdc_pause++;
  if (!(power&4)){
    S->mdc_awake_now=0;
    mdc_ungate();
  }
  bk_write(0x37,power);
  if ((power&4) && (RXDRV[0x10]&1)) mdc_awake();
  S->mdc_pause--;
}

static void mdc_gap(u32 *last,u16 *max){
  u32 now=RTOS_TICKS, gap=now-*last;
  *last=now;
  if (gap>*max) *max=(u16)(gap>65535? 65535 : gap);
}

static u32 mdc_handle_irq(u32 flags);

/* Service the modem before the stock scheduler runs. The sync latch also
   catches a prefix even if the BK has no pending interrupt by this point. */
__attribute__((minsize,noinline)) static void mdc_fast_poll(void){
  if (S->magic!=SMAGIC || S->mdc_pause) return;
  if (S->mdc_latest) mdc_end_holds(MDC_END_DEADLINE);
  if (!S->mdc_awake_now) return;
#ifdef TEMPEST_MDC_DOS
  if (S->mdc_dos){
    if (!(RXDRV[0]&1)) S->mdc_carrier_since=0;
    else if (!S->mdc_carrier_since) S->mdc_carrier_since=RTOS_TICKS;
  }
#endif
  u32 gap=RTOS_TICKS-S->mdc_last_sample;
  mdc_gap(&S->mdc_last_sample,&S->mdc_trace.max_sample_gap);
  u32 status=bk_read(0x0b);
  if (!(status&MDC_SYNC_STATUS)) S->mdc_latch=0;
  else if (!S->mdc_latch && !S->mdc_active && gap<S->mdc_timeout_ticks/2) mdc_begin(MDC_FROM_LATCH);

  if (!(bk_read(0x0c)&1)) return;
  bk_write(2,0);
  u32 flags=bk_read(2);
  /* Preserve the stock symbol before frame processing can rearm the modem. */
  if (flags&~mdc_owned_irqs()&MDC_STOCK_DTMF) S->mdc_stock_dtmf=(u16)bk_read(0x0b);
  S->mdc_stock_flags|=mdc_handle_irq(flags)&(~MDC_IRQS|S->mdc_irq_mask);
}

__attribute__((minsize)) u32 mdc_poll(const u8 *radio){
  if (S->magic!=SMAGIC) return bk_read(0x0c);
  S->mdc_pause++;
  if (!mdc_rx_allowed(radio)) mdc_disarm(MDC_END_RX_EXIT);
  else if (!(bk_read(0x30)&1)) mdc_disarm(0);
  else if (!S->mdc_armed){
    mdc_arm();
  }
  u32 status=bk_read(0x0c);
  if (S->mdc_awake_now){
    u8 old=S->mdc_observed;
    mdc_gap(&S->mdc_last_poll,&S->mdc_trace.max_poll_gap);
    S->mdc_observed|=MDC_SEEN_POLL|((RXDRV[0]&1)<<1)|(status&MDC_SEEN_IRQ);
    if (old!=S->mdc_observed) S->mdc_log_dirty=1;
    if (!(status&1) && (S->mdc_frame_pending || S->mdc_fifo_words) &&
        RTOS_TICKS-S->mdc_trace.sync>=S->mdc_probe_ticks) mdc_rearm();
    if (!(status&1) && !S->mdc_active && RTOS_TICKS-S->mdc_probe>=S->mdc_probe_ticks){
      S->mdc_probe=RTOS_TICKS;
      if (!mdc_configured()){
        mdc_disarm(MDC_END_CONFIG);
        S->mdc_setup=2;
      }
    }
  }
  /* A prior modem-only IRQ has already been handled. No native event
     needs replay, unless it interrupted a poll that was already in flight. */
  if (S->mdc_stock_flags==MDC_IRQ_HANDLED) S->mdc_stock_flags=0;
  status|=(u16)S->mdc_stock_flags!=0;
  S->mdc_pause--;
  if (S->mdc_log_dirty){
    S->mdc_log_dirty=0;
    logging_refresh();
  }
  return status;
}

enum {
  MDC_PTT_ID=1, MDC_CRC_OK=2, MDC_DECODED=4,
  MDC_INFO_BYTES=7, MDC_BITS=16*MDC_FRAME_WORDS
};

static u32 mdc_wire_index(u32 bit){ return (bit%16)*MDC_FRAME_WORDS+bit/16; }

static void mdc_unpack(const u16 *frame,u32 invert,u8 *fields){
  for (u32 i=0;i<2*MDC_INFO_BYTES;i++) fields[i]=0;
  u32 bit=1;
  for (u32 i=0;i<MDC_BITS;i++){
    u32 word=frame[i/16]^invert;
    bit^=(word>>((i&8)|(7-i%8)))&1u;
    u32 j=mdc_wire_index(i);
    fields[j/8]|=(u8)(bit<<(j%8));
  }
}

static int mdc_crc_ok(const u8 *fields){
  u32 crc=0;
  for (u32 i=0;i<4;i++){
    crc^=fields[i];
    for (u32 j=0;j<8;j++) crc=(crc>>1)^((crc&1)? 0x8408 : 0);
  }
  return (crc^0xffffu)==(u32)(fields[4]|fields[5]<<8);
}

static u8 mdc_ptt(const u8 *fields,u16 *id){
  *id=(u16)(fields[2]<<8|fields[3]);
  if (fields[1]==0x80 ? fields[0]<=1 : fields[1]==0 && fields[0]==1) return MDC_PTT_ID;
  return 0;
}

/* MDC protects the seven information bytes with systematic parity at
   delays 0, 2, 5 and 6. See the OneOfEleven MDC1200 interoperability vector. */
static u32 mdc_parity(u32 history){
  return (history^(history>>2)^(history>>5)^(history>>6))&1;
}

static int mdc_parity_ok(const u8 *fields){
  u32 history=0;
  for (u32 i=0;i<8*MDC_INFO_BYTES;i++){
    history=(history<<1)|((fields[i/8]>>(i%8))&1u);
    if (mdc_parity(history)!=((fields[MDC_INFO_BYTES+i/8]>>(i%8))&1u)) return 0;
  }
  return 1;
}

static int mdc_repair_mark(u8 *fields){
  /* One wrong differential mark inverts every decoded bit after it.
     Walk back through the wire order and try each possible breakpoint. */
  int crc_ok=0;
  for (int i=MDC_BITS-1;i>=0;i--){
    u32 j=mdc_wire_index((u32)i);
    fields[j/8]^=(u8)(1u<<(j%8));
    if (j<48) crc_ok=mdc_crc_ok(fields);
    if (crc_ok && mdc_parity_ok(fields)) return 1;
  }
  for (u32 i=0;i<2*MDC_INFO_BYTES;i++) fields[i]=~fields[i];
  return 0;
}

static void mdc_correct_fec(u8 *fields){
  u32 history=0, syndrome=0;
  for (u32 i=0;i<8*MDC_INFO_BYTES;i++){
    history=(history<<1)|((fields[i/8]>>(i%8))&1u);
    syndrome=(syndrome<<1)|(mdc_parity(history)^((fields[MDC_INFO_BYTES+i/8]>>(i%8))&1u));
    u32 matches=((syndrome>>7)&1)+((syndrome>>5)&1)+((syndrome>>2)&1)+((syndrome>>1)&1);
    if (i>=7 && matches>=3){
      u32 corrected=i-7;
      fields[corrected/8]^=(u8)(1u<<(corrected%8));
      syndrome^=0xa6;
    }
  }
}

static u8 mdc_decode_frame(const u16 *frame,u16 *id){
  u8 fields[2][2*MDC_INFO_BYTES];
  u8 provisional=0;
  for (u32 polarity=0;polarity<2;polarity++){
    u16 candidate;
    mdc_unpack(frame,polarity? 0xffffu : 0,fields[polarity]);
    u8 result=mdc_ptt(fields[polarity],&candidate);
    if (mdc_crc_ok(fields[polarity])){
      *id=candidate;
      return result|MDC_CRC_OK;
    }
    if (result && !provisional){
      *id=candidate;
      provisional=result;
    }
  }
  for (u32 polarity=0;polarity<2;polarity++){
    u8 *data=fields[polarity];
#ifndef TEMPEST_MDC_DOS
    if (!mdc_repair_mark(data))
#endif
      mdc_correct_fec(data);
    if (mdc_crc_ok(data)) return mdc_ptt(data,id)|MDC_CRC_OK;
  }
  return provisional;
}

/* The newest captured frame takes priority if the radio task falls behind.
   Always drain and rearm in the receiver service, even with a pending decode. */
static void mdc_receive_frame(void){
  mdc_capture_t *capture=&S->mdc_captures[S->mdc_capture_sequence%MDC_CAPTURE_COUNT];
  capture->sequence=++S->mdc_capture_sequence;
  capture->tick=RTOS_TICKS;
  capture->hz=S->home;
  capture->vector=S->mdc_frame_irqs;
  capture->drained_before_finish=S->mdc_fifo_words;
  capture->result=0;
  capture->id=0;
  capture->payload_words=MDC_FRAME_WORDS;
  u32 i=0;
  for (;i<S->mdc_fifo_words;i++) capture->fifo[i]=S->mdc_fifo[i];
  for (;i<MDC_FRAME_WORDS;i++) capture->fifo[i]=(u16)bk_read(0x5f);
  S->mdc_frame_ready=1;
  mdc_rearm();
  if (S->mdc_frames<255) S->mdc_frames++;
  S->mdc_log_dirty=1;
}

__attribute__((minsize,noinline)) static void mdc_decode_pending(void){
  if (!S->mdc_frame_ready) return;
  u16 frame[MDC_FRAME_WORDS];
  S->mdc_pause++;
  u16 sequence=S->mdc_capture_sequence;
  mdc_capture_t *capture=&S->mdc_captures[(sequence-1u)%MDC_CAPTURE_COUNT];
  u32 hz=capture->hz;
  for (u32 i=0;i<MDC_FRAME_WORDS;i++) frame[i]=capture->fifo[i];
  S->mdc_frame_ready=0;
  S->mdc_pause--;
  u16 id=0;
  u8 result=mdc_decode_frame(frame,&id);
  S->mdc_pause++;
  if (capture->sequence==sequence){
    capture->id=result&MDC_PTT_ID? id : 0;
    capture->result=result|MDC_DECODED;
  }
  if (!(result&MDC_PTT_ID)){
    if (!(result&MDC_CRC_OK)) log_event(LOG_MDC_CRC,0);
  } else {
    S->mdc_id=id;
    S->mdc_id_unverified=!(result&MDC_CRC_OK);
    S->mdc_id_hz=hz;
    S->mdc_id_tick=RTOS_TICKS;
    S->mdc_card_dirty=1;
    if (S->mdc_ids<255) S->mdc_ids++;
    log_event(S->mdc_id_unverified? LOG_MDC_ID_UNVERIFIED : LOG_MDC_ID,id);
  }
  S->mdc_pause--;
}

__attribute__((minsize,noinline)) static void mdc_handle_flags(u32 flags){
  S->mdc_observed|=MDC_SEEN_IRQ;
  S->mdc_frame_irqs|=(u16)(flags&MDC_IRQS);
  if ((flags&MDC_SYNC) && !S->mdc_active && !S->mdc_latch){
    int coalesced=flags&MDC_FINISHED;
    mdc_begin(coalesced? MDC_FROM_COALESCED : MDC_FROM_IRQ);
    if (coalesced && S->mdc_late<255) S->mdc_late++;
  }
  if ((flags&(MDC_FIFO|MDC_FINISHED))==MDC_FIFO && S->mdc_fifo_words<MDC_FRAME_WORDS){
    /* The threshold is one word. Gate before draining the first word. */
    if (!S->mdc_fifo_words && !S->mdc_frame_pending && !S->mdc_active)
      mdc_begin(MDC_FROM_FIFO);
    S->mdc_fifo[S->mdc_fifo_words++]=(u16)bk_read(0x5f);
  }
  S->mdc_trace.vector|=(u16)flags;
  if (flags&MDC_FINISHED) mdc_receive_frame();
}

static u32 mdc_handle_irq(u32 flags){
  u32 handled=flags&mdc_owned_irqs();
  if (!handled) return flags;
#ifdef TEMPEST_MDC_DOS
  if (S->mdc_dos && (flags&MDC_STOCK_DTMF)){
    /* Qualify the tone before stock tone squelch can open the speaker. */
    if (S->mdc_awake_now && !S->mdc_active && (bk_read(0x0c)&MDC_CARRIER)){
      u32 code=(bk_read(0x0b)>>8)&15u;
      if (code<2){
        mdc_begin((u8)(MDC_FROM_DOS+code));
        S->mdc_trace.vector=(u16)flags;
        S->mdc_observed|=MDC_SEEN_IRQ;
      }
    }
    flags&=~MDC_STOCK_DTMF;
  }
#endif
  if (S->mdc_awake_now && (flags&MDC_IRQS)) mdc_handle_flags(flags);
  return flags|MDC_IRQ_HANDLED;
}

/* Stock still services a hardware IRQ if the system interrupt has yet to
   run. The native task also consumes flags already acknowledged there. */
__attribute__((minsize)) u32 mdc_flags(u32 reg){
  if (S->magic!=SMAGIC){
    u32 flags=bk_read(reg);
    bk_write(reg,0);
    return flags;
  }
  S->mdc_pause++;
  u32 flags=S->mdc_stock_flags;
  S->mdc_stock_flags=0;
  S->mdc_delivery_dtmf=0;
  if ((u16)flags){
    if (flags&MDC_STOCK_DTMF) S->mdc_delivery_dtmf=MDC_IRQ_HANDLED|S->mdc_stock_dtmf;
  } else if (!S->mdc_armed){
    flags=bk_read(reg);
    bk_write(reg,0);
  } else if (!flags || (bk_read(0x0c)&1)){
    bk_write(reg,0);
    flags=bk_read(reg);
    if (flags&~mdc_owned_irqs()&MDC_STOCK_DTMF) S->mdc_delivery_dtmf=MDC_IRQ_HANDLED|bk_read(0x0b);
    flags=mdc_handle_irq(flags);
  }
  S->mdc_pause--;
  return flags;
}

__attribute__((minsize)) u32 mdc_dtmf_status(u32 reg){
  if (S->magic==SMAGIC && S->mdc_delivery_dtmf){
    u32 status=S->mdc_delivery_dtmf;
    S->mdc_delivery_dtmf=0;
    return (u16)status;
  }
  return bk_read(reg);
}

static void format_mdc_id(char *b,u16 id,int unverified){
  static const char hex[]="0123456789ABCDEF";
  b[0]='M'; b[1]='D'; b[2]='C'; b[3]=':';
  for (int i=7;i>=4;i--,id>>=4) b[i]=hex[id&15];
  b[8]=unverified? '?' : 0;
  b[9]=0;
}

static int mdc_visible(void){
  return S->mdc_id_hz && RTOS_TICKS-S->mdc_id_tick<MDC_DISPLAY_TICKS && mdc_enabled();
}
#endif

#ifdef TEMPEST_DMR_CAPTURE
enum { BK_AF_FILTERS = 0x2b, BK_RX_FILTER_BYPASS = 0x0700 };

static void dmr_capture_release(void){
  if (!S->dmr_rx_filters) return;
  u32 filters=bk_read(BK_AF_FILTERS);
  if ((filters&BK_RX_FILTER_BYPASS)==BK_RX_FILTER_BYPASS)
    bk_write(BK_AF_FILTERS,(filters&~BK_RX_FILTER_BYPASS)|(S->dmr_rx_filters&BK_RX_FILTER_BYPASS));
  S->dmr_rx_filters=0;
}

/* Bench output for an external decoder. Monitor opens the audio path before a burst. */
static void dmr_capture_update(const u8 *radio){
  if (CFG.enable && S->layout==1 && VFOLIST[0]==1 && S->scope_off && S->hdlg &&
      radio[0xc]==2 && radio[0xd]!=1 && (radio[8]&0x0a)==2){
    if (!S->dmr_rx_filters){
      u32 filters=bk_read(BK_AF_FILTERS);
      S->dmr_rx_filters=(filters&BK_RX_FILTER_BYPASS)|1;
      bk_write(BK_AF_FILTERS,filters|BK_RX_FILTER_BYPASS);
    }
  } else {
    dmr_capture_release();
  }
}
#endif

static void release_tone_probe(void);
/* stock RX setup calls this instead of bk_setfreq: remember the home channel */
void hf_hook(u32 hz){
  st_init();
#ifdef TEMPEST_CUSTOM_THEME
  S->scan_empty_polls=0;
  S->scan_tone_matched=0;
#endif
  if (S->home!=hz){
#ifdef TEMPEST_DMR_CAPTURE
    dmr_capture_release();
#endif
    release_tone_probe();
    S->tn_kind=S->tn_rxt=S->tn_hold=0;
#ifdef TEMPEST_CUSTOM_THEME
    mdc_disarm(0);
#endif
    S->home=hz; S->quiet=0; S->settle=2;
  }
  bk_setfreq(hz);
}

static void retune(u32 hz){
  bk_setfreq(hz);
  bk_write(0x30,0);
  bk_write(0x30,*(volatile u16*)(RXDRV+0x10));
}

#ifdef TEMPEST_CUSTOM_THEME
__attribute__((noinline))
#endif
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
#ifdef TEMPEST_CUSTOM_THEME
  /* A scope hop restarts REG_30 and breaks the on-channel sync search. */
  if (mdc_enabled()) return;
#endif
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
#ifdef TEMPEST_CUSTOM_THEME
  scan_sample(r);
#endif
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
#ifdef TEMPEST_CUSTOM_THEME
extern u32 GO_HOME(u32,u32,u32,u32);
#else
#define GO_HOME          FN(0x14fd8,u32(*)(u32,u32,u32,u32))
#endif
static void main_rebuild(void);

static char *utoa_(u32 v,char*p);
void tag_update(void);
int bw_label(char *b);
static int bw_warn(void);
#define C_AMB 0xFFFFAA00u
/* The stock receiver owns tone-squelch configuration. Use the detector
   only on an open, uncoded channel outside channel scan. */
#define CX_RESULT  FN(0xb39e,u32(*)(u32*,u16*))
#define DCS_INDEX  FN(0x35498,u32(*)(u32,u32))
#define CTCSS_TAB  ((const u16*)0x678e4)  /* 0.1 Hz */
#define DCS_TAB    ((const u16*)0x67948)

static void release_tone_probe(void){
  if (!S->tn_scan) return;
  S->tn_scan=0;
  if (bk_read(0x51)==0x300) bk_write(0x51,S->tn_save);
}

void tone_tick(int tx){
  if (tx){
    S->tn_scan=S->tn_rxt=S->tn_hold=S->tn_kind=0;
    return;
  }
  if (!can_read_tone()){
    release_tone_probe();
    S->tn_rxt=S->tn_hold=S->tn_kind=0;
    return;
  }
  if (!S->rx){
    release_tone_probe();
    if (S->tn_rxt){ S->tn_rxt=0; S->tn_hold=45; }
    else if (S->tn_hold && !--S->tn_hold){ S->tn_kind=0; S->dirty=1; }
    return;
  }
  if (!S->tn_rxt){ S->tn_kind=0; S->tn_hold=0; S->dirty=1; }
  S->tn_rxt=1;
  u16 r51=(u16)bk_read(0x51);
  if (r51&0x8000){ S->tn_scan=S->tn_kind=0; return; }
  if (r51!=0x300){ S->tn_save=r51; bk_write(0x51,0x300); S->tn_scan=1; return; }
  if (!S->tn_scan) return;
  u32 dcs=0; u16 ctc=0; u32 k=CX_RESULT(&dcs,&ctc);
  if (k==1 && ctc>=600 && ctc<=2600){
    u16 v=ctc; s32 best=0x7fff;            /* nearest standard tone within 1 %, else the measured value */
    for (int i=0;i<50;i++){ s32 e=(s32)ctc-CTCSS_TAB[i]; if (e<0)e=-e; if (e*100<=(s32)CTCSS_TAB[i] && e<best){ best=e; v=CTCSS_TAB[i]; } }
    if (S->tn_kind!=1 || S->tn_val!=v){ S->tn_kind=1; S->tn_val=v; S->dirty=1; }
  } else if (k==2){
    u32 kind=2, i=DCS_INDEX(dcs,2); if (i>=105){ kind=3; i=DCS_INDEX(dcs^0x7fffffu,2); }   /* inverted: complement, then normal search */
    if (i<105 && (S->tn_kind!=kind || S->tn_val!=DCS_TAB[i])){ S->tn_kind=(u8)kind; S->tn_val=DCS_TAB[i]; S->dirty=1; }
  }
}

static int format_tone(char *b,u32 kind,u32 value){
  if (!kind) return 0;
  if (kind==1){
    b[0]='P'; b[1]='L'; b[2]=' ';
    char *p=utoa_(value/10,b+3); *p++='.'; *p++='0'+value%10; *p=0;
  } else {
    b[0]='D'; b[1]='P'; b[2]='L'; b[3]=' ';
    b[4]='0'+((value>>6)&7); b[5]='0'+((value>>3)&7); b[6]='0'+(value&7);
    b[7]=kind==2? 'N' : 'I'; b[8]=0;
  }
  return 1;
}
int tone_label(char *b){
#ifdef TEMPEST_CUSTOM_THEME
  if (lcars_active() && !S->rx) return 0;
#endif
  return S->tn_kind && can_read_tone() && format_tone(b,S->tn_kind,S->tn_val);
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
static int lcars_home_chrome(void);
static void lcars_status_tick(int refresh_meter);
#endif

/* called from the radio tick (odd ticks, polls run on even ones); r = radio struct */
void scope_tick(u8 *r){
  st_init(); th_install();
#ifdef TEMPEST_DMR_CAPTURE
  dmr_capture_update(r);
#endif
#ifdef TEMPEST_CUSTOM_THEME
  S->custom_scan_radio=(u32)r;
  if ((S->mdc_armed || S->mdc_latest) && !mdc_rx_allowed(r)) mdc_disarm(MDC_END_RX_EXIT);
  mdc_decode_pending();
#endif
  if (!CFG.enable) return;
  S->tick++;
  if (S->nohop<255) S->nohop++;
  int tx = (r[0xd]==1);
  { u8 *ch=*(u8**)(r+0x144); S->corr = !ch ? -7 : ((ch[0xf]&3)==3 ? -19 : -25); }
  u8 rx=!tx && (RXDRV[0]&1);
#ifdef TEMPEST_CUSTOM_THEME
  /* The BK carrier flag can rise before a coded scan channel opens audio. */
  if (r[0xc]==3) rx=r[0xd]==3 || r[0xd]==4;
#endif
  int rx_changed=rx!=S->rx;
  if (rx_changed){ S->rx=rx; S->dirty=1; S->tick=0; }
  if (S->rebuild){ S->rebuild=0; main_rebuild(); }
  if (S->mkhold && !--S->mkhold) S->wfnew=1;   /* D010: manual marker released after ~5 s */
  int haswin = S->hw_scope || S->hw_meter;
  if (!haswin){
#ifdef TEMPEST_CUSTOM_THEME
    lcars_status_tick(rx_changed);
#endif
    S->quiet=0;
    return;
  }
#ifdef TEMPEST_CUSTOM_THEME
  /* While the scanner is between receptions, the LCARS status bar has
     no S-meter to update. */
  int idle_lcars_scan=r[0xc]==3 && !rx && !tx && lcars_home_chrome();
#else
  const int idle_lcars_scan=0;
#endif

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
#ifdef TEMPEST_CUSTOM_THEME
  tag_update();
#else
  if (CFG.tone_decode || CFG.bw_detect) tag_update();
#endif
  if (tx){ S->meter_dbm=-200; S->meter_t=-2000; S->home_dbm=-200; S->quiet=0; S->intx=1; S->dirty=1; }
  else if (S->settle){ S->settle--; }
  else if (S->nohop<=CFG.meter_gap){ if (S->mdue<255) S->mdue++; }  /* receiver still settling after a hop */
  else if (!idle_lcars_scan){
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
  int redraw=(S->tick%rt)==0 && S->dirty;
  if (redraw){
    S->dirty=0;
    if (S->hw_meter && !idle_lcars_scan) WM_Invalidate(S->hw_meter);
    if (S->hw_scope && S->hw_scope!=S->hw_meter) WM_Invalidate(S->hw_scope);
  }
  if ((S->tick%rt)==0 && S->wfnew && S->hw_wf){ S->wfnew=0; WM_Invalidate(S->hw_wf); }   /* D009: new row / new centre */
#ifdef TEMPEST_CUSTOM_THEME
  activity_update();
  lcars_status_tick(rx_changed || (rx && redraw && (r[8]&0x80)));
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
  { {0,0,0},{255,230,206},{255,243,227},                                    /* LCARS */
    {{0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0}},
    {{215,161,215},{156,156,255},{255,160,119},{228,123,121},{255,178,71}} },
  { {0,0,0},{222,239,251},{235,245,255},                                    /* LCARS Titan */
    {{0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0}},
    {{137,168,199},{104,214,240},{192,215,236},{238,98,80},{255,173,122}} },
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
  const theme_t *t=&THEMES[palette-1+(palette==PALETTE_LCARS && lcars_titan())];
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
#ifdef TEMPEST_CUSTOM_THEME
extern void TH_SETCOLOR(u32);
#else
#define TH_SETCOLOR FN(0x55008,void(*)(u32))
#endif
#ifdef TEMPEST_CUSTOM_THEME
extern void TH_SETBK(u32);
#else
#define TH_SETBK    FN(0x54f50,void(*)(u32))
#endif
#ifdef TEMPEST_CUSTOM_THEME
extern u32 TH_C2I(u32);
#else
#define TH_C2I      FN(0x45728,u32(*)(u32))
#endif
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
/* Share the rectangle wrapper across the skin to leave room in the flash cave. */
#ifdef TEMPEST_CUSTOM_THEME
__attribute__((noinline))
#endif
static void fill(u32 c,int x0,int y0,int x1,int y1){ if(x1<x0||y1<y0)return; GUI_SetColor(c); GUI_FillRect(x0,y0,x1,y1); }
#ifdef TEMPEST_CUSTOM_THEME
/* The fixed Tahoma build reserves more flash for the detailed layouts. */
#ifdef TEMPEST_TAHOMA
#define LCARS_DETAILED 1
#else
#define LCARS_DETAILED 0
#endif
#define LCARS_BLACK 0xFD000000u
typedef struct { u32 band[3], ink[3], accent, meter, text, red, dim; } lcars_palette_t;
static const lcars_palette_t LCARS_COLORS[]={
  {{0xFDFF9A67u,0xFDCE9AFFu,0xFD8C9AFFu},{0xFDFFD0B9u,0xFDECD3FFu,0xFDCCD4FFu},
   0xFDFF9700u,0xFDFFCA5Au,0xFDFFF3D6u,0xFDEF594Du,0xFD32263Cu},
  {{0xFDC0D7ECu,0xFD89A8C7u,0xFD68D6F0u},{0xFDE7F1FBu,0xFDC9DCEDu,0xFDBEF1FCu},
   0xFDFFAD7Au,0xFD69D9F5u,0xFDEBF5FFu,0xFDEE6250u,0xFD233849u}
};
#define LCARS_PALETTE (LCARS_COLORS[lcars_titan()])
#define LCARS_BAND (LCARS_PALETTE.band)
#define LCARS_PEACH (LCARS_BAND[0])
#define LCARS_LAVENDER (LCARS_BAND[1])
#define LCARS_BLUE (LCARS_BAND[2])
#define LCARS_AMBER (LCARS_PALETTE.accent)
#define LCARS_CORAL (LCARS_PALETTE.red)
#define LCARS_GOLD (LCARS_PALETTE.meter)
#define LCARS_CREAM (LCARS_PALETTE.text)
enum { LCARS_VFO_GAP=4, LCARS_INSET=20, LCARS_RAIL_RX=2,
       LCARS_RAIL_TX=4, LCARS_RX_HALF_TICKS=16 };

/* Blend just the geometry edges against the black canvas. Text keeps its
   one-bit glyphs. Scanline coverage is from the approved 160x128 rail. */
static u32 lcars_edge(u32 color,u32 coverage){
  u32 value=LCARS_BLACK;
  for (int shift=0;shift<24;shift+=8)
    value|=((((color>>shift)&255u)*coverage+127)/255)<<shift;
  return value;
}
static u32 lcars_rail_ink(u32 color,int style){
  if (!(S->tick&LCARS_RX_HALF_TICKS)){
    if (style&LCARS_RAIL_RX) return 0xFDFFFFFFu;
    if (style&LCARS_RAIL_TX) return LCARS_CORAL;
  }
  return color;
}

static void lcars_rail(u32 color,int x,int top,int right,int bottom,int style){
  static const u8 full_left[]={0,1,1,1,2,2,3,4,5,6,7,8,10,13,16,22};
  static const u8 full_right[]={14,14,14,14,14,14,14,14,14,14,15,16,17};
  static const u8 left_edges[]={
    0,227,0,179,0,104,0,247,16,0,136,0,223,12,0,251,56,0,
    251,84,0,247,84,0,227,56,0,159,16,0,191,56,0,247,167,60,0,
    243,179,100,20,0,227,211,183,147,104,48,4,0
  };
  static const u8 right_edges[]={
    0,0,0,0,0,0,0,8,0,68,0,187,0,144,0,167,24,0,247,155,80,28,0,251,136,0,247,0,251,136,0
  };
  color=lcars_rail_ink(color,style);
  if (top<=bottom-16) fill(color,x,top,x+14,bottom-16);
  const u8 *left=left_edges,*end=right_edges;
  for (int row=0;row<16;row++){
    int y=bottom-15+row;
    int l=x+full_left[row], r=row<13? x+full_right[row] : right-1-(row!=14);
    if (y>=top) fill(color,l,y,r,y);
    for (;*left;left++){
      --l;
      if (y>=top) fill(lcars_edge(color,*left),l,y,l,y);
    }
    ++left;
    for (;*end;end++){
      ++r;
      if (y>=top) fill(lcars_edge(color,*end),r,y,r,y);
    }
    ++end;
  }
}

static unsigned lcars_band(unsigned slot){
  unsigned v=slot<VFOLIST[0]? VFOLIST[3+slot]&3u : slot;
  return v<3? v : 0;
}
static void lcars_badge(u32 color,int x,int y,int w,const char *value);
static char *utoa_(u32 v,char*p);
static void lcars_top(void);
static int lcars_home_chrome(void){ return LCARS_DETAILED && lcars_active() && S->scope_off; }
static void lcars_block(u32 color,int x,int y,int right,int bottom);
static u32 lcars_vfo_color(unsigned slot);
static u32 lcars_vfo_ink(unsigned slot){ return LCARS_PALETTE.ink[lcars_band(slot)]; }

static void lcars_menu_footer(const char *key);
/* Keep the shared text wrapper out of line in the flash-constrained skin. */
static __attribute__((noinline)) void text(const char *s,int x0,int y0,int x1,int y1,int al);

#if LCARS_DETAILED
void lcars_main_menu(u32 *m){
  FN(0x1530c,void(*)(u32*))(m);
  if (!lcars_active()) return;
  if (m[0]==0x1d){
    u32 list=WM_GetDlgItem(m[1],0x888);
    FN(0x47148,void(*)(u32,u32))(list,13);
  }
  if (m[0]==0x0f) lcars_menu_footer("Select");
}

/* LISTVIEW supplies live stock labels and scroll positions. Override only
   its main-menu row artwork, leaving row heights and keyboard handling stock. */
static int lcars_main_cells(const int *item){
  int command=item[1], row=item[2], column=item[3], y=item[5];
  if (row<0 || (command!=5 && command!=1))
    return FN(0x46d9e,int(*)(const int*))(item);
  int selected=row==S->lcars_menu_row;
  if (command==5 && !column){
    fill(LCARS_BLACK,0,y,159,item[7]);
    if (selected){
      lcars_block(LCARS_AMBER,7,y,153,y+11);
      fill(LCARS_BLACK,13,y+5,15,y+7);
    } else fill(LCARS_BAND[row%3],8,y+2,11,y+9);
  }
  if (command==1 && column==1 && item[9]){
    const char *label=*(const char *const*)((const u8*)item[9]+0x1c);
    if (label){
      GUI_SetColor(selected? LCARS_BLACK : LCARS_CREAM);
      GUI_SetFont(FONT10);
      text(label,21,y+1,148,y+10,12);
    }
  }
  return 0;
}

#endif

#define STATUS_COLORS ((1u<<COLOR_STATUS_BG)|(1u<<COLOR_STATUS_FG)|(1u<<COLOR_BG))
extern void STOCK_LISTVIEW_PAINT(u32,u8*,void*);
void custom_listview_paint(u32 window,u8 *list,void *message){
  if (!lcars_active()){
    STOCK_LISTVIEW_PAINT(window,list,message);
    return;
  }
  /* The stock painter uses color indices 1 and 2 for selected and
     selected-with-focus. The locked list object owns both color arrays. */
  static const u32 flat_effect[]={0,0x4fa87,0x4fa87,0x4fa87,0x4fa87};
  u32 *effect=(u32*)(list+0x2c), saved_effect=*effect;
  *effect=(u32)flat_effect;
  u32 *paper=(u32*)(list+0x44), *ink=(u32*)(list+0x54);
  u32 paper1=paper[1], paper2=paper[2], ink1=ink[1], ink2=ink[2];
  paper[1]=paper[2]=LCARS_PEACH;
  ink[1]=ink[2]=LCARS_BLACK;
#if LCARS_DETAILED
  u32 *owner=(u32*)(list+0x38), saved=*owner;
  if (window && ((s16*)list)[1]==27 && saved==0x46d9f){
    S->lcars_menu_row=(s16)FN(0x46d70,int(*)(u32))(window);
    *owner=(u32)lcars_main_cells;
  }
#endif
  STOCK_LISTVIEW_PAINT(window,list,message);
#if LCARS_DETAILED
  *owner=saved;
#endif
  *effect=saved_effect;
  paper[1]=paper1; paper[2]=paper2;
  ink[1]=ink1; ink[2]=ink2;
}

extern void STOCK_STATUS_CB(void*);
extern void STOCK_BUTTON_PAINT(u32,void*);
extern void STOCK_TEXT_PAINT(u32);
extern void STOCK_BITMAP24(int,int,int,int,const u8*,const void*,int,int);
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
enum { STATUS_TX_EXPANDED = 0x881 };

static u16 status_child(u32 h){
  if (S->magic!=SMAGIC || !S->status_window) return 0;
  u8 *win=ALLOC_LockH(h);
  if (!win) return 0;
  u32 parent=*(const u32*)(win+0x18);  /* WM's parent handle; assigned at 0x4a3f8 */
  u16 id=*(const u16*)(win+0x30);
  ALLOC_UnlockH(&win);
  return parent==S->status_window? id : 0;
}
void custom_status_cb(void *m){
  u32 event=((u32*)m)[0], h=((u32*)m)[1];
  if (event==0x1d){ st_init(); S->status_window=h; }
  if (event==0x0b && h==S->status_window) S->status_window=0;
  if (event==0x0f && custom_status_colors()){
    u8 saved=S->status_paint;
    S->status_paint=1;
    fill(TRAW(th_map(C_BG,1)),0,0,159,15);
    if (LCARS_DETAILED && lcars_active()) lcars_top();
    else STOCK_STATUS_CB(m);
    S->status_paint=saved;
    return;
  }
  STOCK_STATUS_CB(m);
}
void custom_status_button(u32 h,void *m){
  u8 saved=S->status_paint;
  u16 id=status_child(h);
  if (id==STATUS_TX_EXPANDED) return;
  if (id && custom_status_colors()){
    /* The native antenna, signal bars, speaker, scan and charger widgets. */
    if (LCARS_DETAILED && lcars_active() && id!=0x864 &&
        ((id>=0x862 && id<=0x869) || id==0x882)) return;
    S->status_paint=1;
  }
  STOCK_BUTTON_PAINT(h,m);
  S->status_paint=saved;
}
enum { PANEL_CHANNEL=1, PANEL_CHANNEL_LABEL=3, PANEL_FREQUENCY=5,
       VFO_PAINT_MDC=6, VFO_PAINT_HIDE=7 };

void custom_status_text(u32 h){
  u8 saved=S->status_paint;
  u8 name_saved=S->vfo_name_paint;
  u8 slot_saved=S->lcars_text_slot;
  S->vfo_name_paint=0;
  S->lcars_text_slot=0;
  u8 *win=ALLOC_LockH(h);
  if (win){
    u32 parent=*(const u32*)(win+0x18);
    u16 id=*(const u16*)(win+0x30);
    ALLOC_UnlockH(&win);
    if (parent && parent==S->status_window && custom_status_colors()){
      if (LCARS_DETAILED && lcars_active() && id==0x829){
        S->vfo_name_paint=name_saved;
        S->lcars_text_slot=slot_saved;
        return;
      }
      S->status_paint=1;
    }
    if (parent && parent==S->hdlg && custom_active()){
      if (lcars_active()){
        for (unsigned band=0;band<3;band++){
          if (id==PANEL_IDS[3*4+band] || id==PANEL_IDS[3*PANEL_FREQUENCY+band] ||
              id==PANEL_IDS[3*PANEL_CHANNEL+band] || id==PANEL_IDS[3*PANEL_CHANNEL_LABEL+band]){
            S->lcars_text_slot=(u8)(band+1);
            break;
          }
        }
      }
      u8 slot=S->mdc_card_slot;
      if (slot && id==PANEL_IDS[3*PANEL_FREQUENCY+slot-1]) S->vfo_name_paint=VFO_PAINT_MDC;
      else if (slot && (id==PANEL_IDS[3*PANEL_CHANNEL+slot-1] ||
                        id==PANEL_IDS[3*PANEL_CHANNEL_LABEL+slot-1])) S->vfo_name_paint=VFO_PAINT_HIDE;
      else if (S->layout==1){
        if (id==0x823) S->vfo_name_paint=1;
        else if (lcars_home_chrome() && !custom_minimal()){
          if (id==0x842) S->vfo_name_paint=3;
          if (id==0x81e) S->vfo_name_paint=4;
          if (id==0x81b) S->vfo_name_paint=5;
        }
      } else if ((id==0x823 || id==0x828 || id==0x82b) && lcars_active() && !custom_minimal()){
        S->vfo_name_paint=2;
      }
    }
  }
  STOCK_TEXT_PAINT(h);
  S->lcars_text_slot=slot_saved;
  S->vfo_name_paint=name_saved;
  S->status_paint=saved;
}
#endif
static void text(const char*s,int x0,int y0,int x1,int y1,int al){ rect_t r={x0,y0,x1,y1}; GUI_DispStrRect(s,&r,al,0); }
#ifdef TEMPEST_CUSTOM_THEME
extern void STOCK_TEXT_DRAW(const char*,const rect_t*,int,int,int);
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
#ifdef TEMPEST_FONT_PICKER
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

__attribute__((noinline)) static void draw_vfo_text(const char *name,const rect_t *r,int align,int wrap,int rotation){
  if (S->vfo_name_paint==VFO_PAINT_HIDE) return;
  if (S->vfo_name_paint==VFO_PAINT_MDC){
    char label[10];
    format_mdc_id(label,S->mdc_id,S->mdc_id_unverified);
    const void *font=GUI_SetFont(r->x1-r->x0>=61 && r->y1-r->y0>=9? FONT10 : FONT8);
    STOCK_TEXT_DRAW(label,r,align,0,rotation);
    GUI_SetFont(font);
    return;
  }
  if (LCARS_DETAILED && S->vfo_name_paint>=3 && name && *name){
    char zone[8]="Z";
    int pill=S->vfo_name_paint-3;
    if (!pill){
      const u8 *radio=radio_ptr();
      unsigned z=radio? *(const u16*)(radio+0xa2+6*lcars_band(0)) : 16;
      if (z<16){ *utoa_(z+1,zone+1)=0; name=zone; }
      else name="All";
    }
    if (pill==2) name=*name=='H'? "Hi" : *name=='L'? "Lo" : "Med";
    lcars_badge(LCARS_BAND[(pill+1)%3],r->x0,r->y0,r->x1-r->x0+1,name);
    return;
  }
  if (S->vfo_name_paint==2 && (S->scope_off || S->layout==3 || r->y1-r->y0<15)){
    const void *font=GUI_SetFont(lcars_home_chrome()?
      (S->layout==3? FONT16 : FONT_NAME20) : (const void*)0x6fd28u);
    STOCK_TEXT_DRAW(name,r,S->scope_off? 12 : align,wrap,rotation);
    GUI_SetFont(font);
    return;
  }
  if (S->vfo_name_paint==1 && name){
    const u8 *font=GUI_SetFont(0);
    if (font && *(const u32*)font==0x402a5u && (font[24]==24 || font[24]==20) &&
        draw_wrapped_name(name,r,font)) return;
    if (lcars_active() && S->scope_off) align=12;
  }
  STOCK_TEXT_DRAW(name,r,align,wrap,rotation);
}
void custom_vfo_name_draw(const char *name,const rect_t *r,int align,int wrap,int rotation){
  u8 slot=S->lcars_text_slot;
  u32 saved=slot? GUI_SetColor(lcars_vfo_ink(slot-1)) : 0;
  draw_vfo_text(name,r,align,wrap,rotation);
  if (slot) GUI_SetColor(saved);
}
#endif
static char *utoa_(u32 v,char*p){ char t[12];int n=0; do{t[n++]='0'+v%10;v/=10;}while(v); while(n)*p++=t[--n]; *p=0; return p; }

#ifdef TEMPEST_CUSTOM_THEME
__attribute__((noinline))
#endif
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
#ifdef TEMPEST_CUSTOM_THEME
u32 custom_radio_ink(void){
  return lum(th_map(0xFFFFFFFFu,1))<1200? 0xFDFFFFFFu : 0;
}
#endif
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

#ifdef TEMPEST_CUSTOM_THEME
/* Match the receiving frequency to a visible VFO. */
static u8 freq_slot(u32 hz){
  u8 *rp=radio_ptr();
  if (!rp || !hz) return 0xff;
  for (u8 i=0;i<VFOLIST[0] && i<3;i++){
    u32 id=VFOLIST[3+i]&3;
    if (id<3 && rd32(rp+id*40+0xd5)==hz) return i;
  }
  return 0xff;
}
static char home_letter(void){
  u8 slot=freq_slot(S->home);
  return slot==0xff? 0 : (char)('A'+(VFOLIST[3+slot]&3));
}
#else
static char home_letter(void){
  u8 *rp=radio_ptr(); if (!rp || !S->home) return 0;
  u8 n=VFOLIST[0]; if (n>3) n=3;
  for (u8 i=0;i<n;i++){ u32 id=VFOLIST[3+i]&3; if (rd32(rp+id*40+0xd5)==S->home) return (char)('A'+id); }
  return 0;
}
#endif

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

#ifdef TEMPEST_CUSTOM_THEME
static const u8 LCARS_DIVIDER[][2]={{5,35},{38,63},{66,77},{80,86}};

/* Mirror the LCARS elbow. The horizontal leg shares the status strip's bottom rows. */
static void lcars_battery_sweep(u32 color){
  static const u8 rows[][2]={
    {111,154},{111,154},{111,154},{111,154},{110,154},{110,153},
    {108,153},{106,152},{103,151},{89,150},{89,148},{89,145}
  };
  u32 edge=lcars_edge(color,128);
  fill(color,111,1,154,3);
  for (int y=4;y<16;y++){
    const u8 *row=rows[y-4];
    int left=row[0],right=row[1];
    if (left!=111 && left!=89) fill(edge,left-1,y,left-1,y);
    fill(color,left,y,right,y);
    if (right<154) fill(edge,right+1,y,right+1,y);
  }
}

__attribute__((noinline)) static void lcars_invalidate(int left,int top,int right,int bottom){
  const rect_t rect={left,top,right,bottom};
  FN(0x49840,void(*)(u32,const rect_t*))(S->status_window,&rect);
}

static void lcars_draw_bands(void){
  const u32 colors[]={LCARS_LAVENDER,LCARS_BLUE,LCARS_AMBER,LCARS_CORAL};
  for (unsigned i=0;i<4;i++)
    fill(S->lcars_flash==i+1? 0xFDFFFFFFu : colors[i],
         LCARS_DIVIDER[i][0],13,LCARS_DIVIDER[i][1],15);
}

__attribute__((noinline)) static void lcars_status_tick(int refresh_meter){
  if (!LCARS_DETAILED || !S->status_window || !lcars_active()) return;
  if (refresh_meter) lcars_invalidate(3,0,33,12);
  const u8 *radio=radio_ptr();
  if (!radio || !(radio[8]&0x80)) return;
  unsigned next=0;
  if (S->hw_meter && S->scope_off && radio[0xc]==2 && !radio[0xd] && !S->rx){
    unsigned second=RTOS_TICKS/1000u;
    if (second&1u) next=((second>>1)&3u)+1;
  }
  if (S->lcars_flash!=next){
    S->lcars_flash=(u8)next;
    lcars_invalidate(5,13,86,15);
  }
}
#endif

__attribute__((minsize)) static void draw_meter(int w){
#ifdef TEMPEST_CUSTOM_THEME
  if (LCARS_DETAILED && lcars_active() && !S->hw_wf){
    if (!S->scope_off && custom_meter_hidden()) return;
    fill(TRAW(th_map(C_BG,1)),0,0,159,LCARS_VFO_GAP-1);
    return;
  }
#endif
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
#ifdef TEMPEST_CUSTOM_THEME
  if (mdc_enabled()){
    GUI_SetFont(FONT8); GUI_SetTextMode(2); GUI_SetColor(C_FG);
    text("MDC monitoring",0,y0,w-1,y1,14);
    return;
  }
#endif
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
#ifdef TEMPEST_CUSTOM_THEME
static void lcars_block(u32 color,int x,int y,int right,int bottom){
  static const u8 steps[]={4,2,1,1};
  static const u8 edges[4][3]={{239,160,16},{239,16},{160},{239}};
  fill(color,x,y+4,right,bottom-4);
  for (int row=0;row<4;row++){
    int l=x+steps[row], r=right-steps[row], t=y+row, b=bottom-row;
    GUI_SetColor(color);
    GUI_FillRect(l,t,r,t);
    GUI_FillRect(l,b,r,b);
    for (int i=0;i<3 && edges[row][i];i++){
      GUI_SetColor(lcars_edge(color,edges[row][i]));
      GUI_FillRect(l-1-i,t,l-1-i,t);
      GUI_FillRect(r+1+i,t,r+1+i,t);
      GUI_FillRect(l-1-i,b,l-1-i,b);
      GUI_FillRect(r+1+i,b,r+1+i,b);
    }
  }
}

static void lcars_badge(u32 color,int x,int y,int w,const char *value){
  lcars_block(color,x,y,x+w-1,y+11);
  GUI_SetColor(LCARS_BLACK);
  GUI_SetFont(w>=55 || w<=39? FONT10 : FONT8); GUI_SetTextMode(2);
  text(value,x+2,y+1,x+w-3,y+10,14);
}

static void lcars_menu_title(const char *title){
  fill(LCARS_BLACK,0,0,159,23);
  lcars_rail(LCARS_LAVENDER,5,6,55,22,0);
  fill(LCARS_BLUE,57,20,91,22);
  fill(LCARS_AMBER,94,20,134,22);
  fill(LCARS_CORAL,137,20,154,22);
  GUI_SetFont(FONT16);
  if (FN(0x41e1e,int(*)(const char*))(title)>129) GUI_SetFont(FONT10);
  GUI_SetColor(LCARS_AMBER); GUI_SetTextMode(2);
  text(title,26,3,154,18,13);
}

static void lcars_menu_footer(const char *key){
  fill(LCARS_BLACK,0,105,159,127);
  lcars_badge(0xFDFF9A6Bu,5,112,87,key);
  lcars_badge(LCARS_LAVENDER,94,112,61,"Exit");
}

static u32 lcars_vfo_color(unsigned slot){ return LCARS_BAND[lcars_band(slot)]; }

static void lcars_top(void){
  const u8 *const *ctx=*(const u8 *const *const*)0x1fff9c54u;
  const u8 *radio=ctx? ctx[1] : radio_ptr();
  if (!radio) return;
  unsigned pct=radio[0x19];   /* the factory percentage shown by the status text widget */
  if (pct>100) pct=100;
  u32 charge=pct>60? 0xFD81DC9Du : pct>=30? 0xFDFFCA5Au : 0xFDF17266u;
  lcars_battery_sweep(charge);
  lcars_draw_bands();
  if (radio[8]&0x11u){
    static const u8 bolt[]={0x24,0x13,0x13,0x06,0x23,0x22,0x12,0x11};
    for (int row=0;row<8;row++)
      fill(LCARS_BLACK,115+(bolt[row]>>4),3+row,114+(bolt[row]>>4)+(bolt[row]&15),3+row);
  }
  char label[8], *end_label=utoa_(pct,label);
  *end_label++='%'; *end_label=0;
  GUI_SetFont(FONT8); GUI_SetTextMode(2); GUI_SetColor(LCARS_BLACK);
  text(label,124,3,149,10,1);

  if (S->hdlg && S->rx && !S->txon && !custom_meter_hidden() && !S->hw_activity){
    u32 want=want_freq();
    s32 t=want && S->home!=want? S->other_t : S->meter_t;
    sname_t(t,label);
    GUI_SetColor(LCARS_GOLD);
    text(label,3,0,33,8,2);
    int level=dbm_x(t/10,8);
    for (int i=0;i<8;i++) fill(i<level? LCARS_GOLD : LCARS_PALETTE.dim,3+4*i,9,5+4*i,11);
  }
}
#endif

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
    if (!S->txon && tone_label(t)){ fill(C_RX,53,0,106,9); GUI_SetColor(0xFFFFFFFFu); text(t,53,1,106,9,2); } }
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
  if (m->MsgId==0x0f && S->hdlg==m->hWin && S->layout>=1 && S->layout<=3 &&
      (floating_cards() || lcars_active()))
    paint_card_backdrop();
#endif
  if (m->MsgId!=0x1d || !CFG.enable) return;     /* WM_INIT_DIALOG */
  st_init(); scope_load(); th_install();
  u8 lay=MAINDLG[0];
  u32 ctx=*(volatile u32*)(MAINDLG+8);
  if (ctx){ u8 *radio=*(u8**)(ctx+4); if (radio && (radio[0xa]&0x40)) return; }
  S->layout=lay; S->hw_meter=0; S->hw_scope=0; S->hw_wf=0; S->hdlg=m->hWin; S->rxslot=0xff; S->hw_tag=0; S->tag_slot=0xff;
  int meter_height=16;
#ifdef TEMPEST_CUSTOM_THEME
  S->mdc_card_slot=0;
  if (lcars_home_chrome()) meter_height=LCARS_VFO_GAP;
#endif
  if (lay==1){
    S->hw_meter=WM_CreateChild(0,0,160,meter_height,m->hWin,3,(void*)cb_win,0);  /* SHOW|HASTRANS */
    S->hw_scope=WM_CreateChild(0,82,160,30,m->hWin,3,(void*)cb_win,0);
  } else if (lay==3 || (lay==2 && CFG.watch_view)){
    /* 2- and 3-VFO views: full meter on top (y0, same place as the single-VFO screen), panels re-laid out
       to y16..84 (2 VFOs: build_scope.py, 34/35 px; 3 VFOs: build_vfo3.py, 23 px each), labelled scope y85 */
    u32 meter_flags=2;
#ifdef TEMPEST_CUSTOM_THEME
    if (custom_meter_hidden()) meter_flags=3;   /* TX can still paint over reclaimed space */
#endif
    S->hw_meter=WM_CreateChild(0,0,160,meter_height,m->hWin,meter_flags,(void*)cb_win,0);
    if (!S->scope_off)                       /* D008/D011: scope off: cards fill the area, no scope window */
      S->hw_scope=WM_CreateChild(0,85,160,27,m->hWin,3,(void*)cb_win,0);
  }
  if (lay!=1) S->wf=0;                         /* D034: waterfall only in the single-VFO view */
#ifndef TEMPEST_CUSTOM_THEME
  { u32 t=*(volatile u32*)0x1fff94a0;          /* D036: xTickCount; lower than at the last init = the radio restarted */
    if (t<S->boot_t){
      S->wf=0; S->mkhold=0;   /* RAM state survives a reset */
    }
    S->boot_t=t; }
#endif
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
#ifdef TEMPEST_CUSTOM_THEME
static void shutdown_paint(wmmsg_t *m){
  if (m->MsgId!=0x0f){
    if (m->MsgId==0x0b && S->shutdown_window==m->hWin) S->shutdown_window=0;
    WM_DefaultProc(m);
    return;
  }
  /* Coverage captured from the approved 160x128 mockup. Each edge byte
     encodes the first solid pixel and the number of partial pixels. */
  static const u8 outer[]={
    0x21,0x21,0x21,0x21,0x21,0x21,0x22,0x22,0x22,0x23,0x23,0x44,
    0x24,0x45,0x25,0x46,0x47,0x27,0x28,0x49,0x4a,0x4b,0x4c,0x4e,
    0x4f,0x71,0x73,0x75,0x78,0xde,
  };
  static const u8 inner[]={
    0x00,0x00,0x00,0x00,0x10,0x10,0x10,0x10,0x11,0x11,0x21,0x22,
    0x23,0x24,0x25,0x36,0x49,
  };
  static const u8 coverage[]={
    0xdf,0xcf,0xaf,0x88,0x54,0x14,0x1c,0x38,0xd7,0x74,0x90,0xbb,
    0x3c,0x24,0xdb,0x9f,0x74,0xfb,0x30,0xef,0x10,0xd3,0x0c,0x80,
    0xaf,0x04,0xef,0x10,0xaf,0x0c,0x68,0xd3,0x30,0xc7,0x04,0xfb,
    0x9f,0x24,0xf3,0x28,0xbb,0x74,0x38,0x14,0x60,0x90,0xab,0x04,
    0xc3,0x04,0xab,0x04,0x90,0x04,0xf3,0x60,0xc7,0x28,0xef,0x68,
    0x04,0xef,0x80,0x10,0xdb,0x74,0x10,0xd7,0x90,0x3c,0xdf,0xcf,
    0xaf,0x88,0x54,0x1c,
  };
  static const u8 blocks[][5]={
    {0,0,21,17,3}, {0,21,21,32,2}, {0,36,21,97,1},
    {72,115,101,127,2}, {105,115,138,127,0}, {142,115,159,127,3}
  };
  fill(LCARS_BLACK,0,0,159,127);
  for (u32 i=0;i<sizeof(blocks)/sizeof(blocks[0]);i++){
    const u8 *block=blocks[i];
    fill(block[4]==3? LCARS_CORAL : LCARS_BAND[block[4]],block[0],block[1],block[2],block[3]);
  }
  const u8 *edge=coverage;
  for (int i=0;i<(int)sizeof(outer);i++){
    int y=98+i, left=outer[i]&31, right=i<(int)sizeof(inner)? 21+(inner[i]&15) : 68;
    fill(LCARS_LAVENDER,left,y,right,y);
    for (int n=outer[i]>>5;n;n--){
      --left;
      fill(lcars_edge(LCARS_LAVENDER,*edge++),left,y,left,y);
    }
    if (i<(int)sizeof(inner)){
      for (int n=inner[i]>>4;n;n--){
        ++right;
        fill(lcars_edge(LCARS_LAVENDER,*edge++),right,y,right,y);
      }
    }
  }
  GUI_SetColor(LCARS_AMBER);
  GUI_SetFont(FONT_NAME24); GUI_SetTextMode(2);
  text("POWER OFF",36,47,159,70,0);
}

/* Only the power-off call site uses this window. Stock still owns the
   shutdown countdown and hardware power-off call. */
extern void stock_shutdown_open(u32,u32,const char*,const char*);
extern void stock_shutdown_close(void);

void lcars_shutdown_open(u32 target,u32 delay,const char *title,const char *body){
  if (lcars_active()){
    if (!S->shutdown_window)
      S->shutdown_window=WM_CreateChild(0,0,160,128,0,2,(void*)shutdown_paint,0);
    if (S->shutdown_window) return;
  }
  stock_shutdown_open(target,delay,title,body);
}

void lcars_shutdown_close(void){
  u32 window=S->shutdown_window;
  if (window){
    S->shutdown_window=0;
    WM_DeleteWin(window);
  } else stock_shutdown_close();
}

#ifdef TEMPEST_TAHOMA
/* Draw over the factory toast as its child. The stock timer still deletes
   the parent, and the stock TX decision stays at the original call site. */
static void lcars_tx_dialog_cb(wmmsg_t *m){
  if (m->MsgId==0x0f){
    fill(LCARS_BLACK,0,0,139,93);
    lcars_rail(LCARS_CORAL,5,6,134,87,0);
    lcars_badge(LCARS_CORAL,25,16,28,"TX");
    GUI_SetFont(FONT16); GUI_SetColor(LCARS_CREAM);
    text("Not permitted",25,39,134,61,0);
  } else {
    if (m->MsgId==0x0b) S->lcars_tx_dialog=0;
    WM_DefaultProc(m);
  }
}

void lcars_tx_denied_open(u32 target,u32 delay,const char *title,const char *body){
  stock_shutdown_open(target,delay,title,body);
  u32 toast=*(volatile u32*)0x1fff9a28u;
  if (toast && lcars_active() && !S->lcars_tx_dialog)
    S->lcars_tx_dialog=WM_CreateChild(0,0,140,94,toast,2,(void*)lcars_tx_dialog_cb,0);
}

void lcars_toast_cb(wmmsg_t *m){
  /* A different toast can replace this message before the stock timer ends. */
  if (m->MsgId==0x409 && S->lcars_tx_dialog &&
      rd32((const u8*)0x20016462u)!=0x69207854u)  /* Stock body no longer starts with "Tx i". */
    WM_DeleteWin(S->lcars_tx_dialog);
  FN(0x1adf0,void(*)(wmmsg_t*))(m);
}
#endif

static int activity_wanted(void){
  return custom_active() && (S->custom_display&DISPLAY_TAKEOVER) && S->hdlg &&
         (S->rx || S->txon) && (!lcars_active() || S->layout==1 || (LCARS_DETAILED && !S->txon));
}
static int configured_tone(const u8 *record,int tx,char *label){
  if (!record) return 0;
  const u8 *tone=channel_tone(record,tx);
  u32 kind=tone[0]>>6, value=((tone[0]&0xf)<<8)|tone[1];
  if (kind==1 && value<50) value=CTCSS_TAB[value];
  return format_tone(label,kind,value);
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
      const char *name=n? channel : band;
      const u8 *record=*(const u8* const*)(r+0x144);
      int show_id=!tx && mdc_visible() && S->mdc_id_hz==S->home;
      if (LCARS_DETAILED && lcars_active()){
        char tone[12], label[12];
        u32 accent=LCARS_BAND[v];
        u32 ink=LCARS_PALETTE.ink[v];
        fill(TRAW(th_map(C_BG,1)),0,0,159,111);
        lcars_rail(accent,5,LCARS_VFO_GAP,153,104,tx? LCARS_RAIL_TX : LCARS_RAIL_RX);
        lcars_badge(tx? LCARS_CORAL : LCARS_AMBER,26,11,30,tx? "TX" : "RX");
        if (!tx && tone_label(tone)) lcars_badge(LCARS_LAVENDER,99,11,55,tone);
        const rect_t headline={24,29,153,53};
        GUI_SetFont(FONT_NAME20); GUI_SetColor(ink);
        if (!draw_wrapped_name(name,&headline,GUI_SetFont(0))) text(name,24,29,153,53,12);
        if (show_id) format_mdc_id(label,S->mdc_id,S->mdc_id_unverified);
        else {
          u32 freq=tx? rd32(r+40*v+(record && (record[0x1e]&0x18)? 0xd5 : 0xd9)) : S->home;
          fmt_f(freq,label);
          for (char *end=label;*end;end++) if (!end[1]) *end=0;
        }
        GUI_SetFont((const void*)0x6fd28u); GUI_SetColor(ink);
        text(label,26,56,103,69,12);
        if (tx){
          static const char *const levels[]={"Low","Mid","High"};
          unsigned power=tx_pw();
          GUI_SetFont(FONT8); GUI_SetColor(LCARS_CORAL);
          text("TX POWER",103,57,152,69,13);
          for (unsigned i=0;i<3;i++){
            int x=26+44*i, width=i==0? 39 : 40;
            lcars_badge(i==power? LCARS_CORAL : LCARS_BAND[(i+1)%3],x,79,width,levels[i]);
            fill(i==power? LCARS_CORAL : 0xFD7B759Cu,x+9,94,x+29,95);
          }
        } else {
          s32 t=want_freq() && S->home!=want_freq()? S->other_t : S->meter_t;
          if (!custom_meter_hidden()){
            sname_t(t,label);
            GUI_SetFont(FONT10);
            text(label,116,56,152,69,13);
          }
          if (custom_meter_hidden()) return;
          int level=dbm_x(t/10,12);
          for (int i=0;i<12;i++){
            int x=26+i*10, height=i<8? 5+i : 13;
            fill(i<level? LCARS_AMBER : i==level? LCARS_GOLD : 0xFD2D2031u,x,89-height,x+6,88);
          }
          GUI_SetColor(LCARS_CREAM); GUI_SetFont(FONT8);
          text("S1",26,92,40,100,12); text("S5",59,92,74,100,12);
          text("S9",92,92,108,100,12); text("+20",130,92,153,100,12);
        }
        return;
      }
      u32 bg=tx? 0xFFC80000u : color_choice(COLOR_RX_BG,C_RX);
      u32 fg=tx? C_BG : color_choice(COLOR_RX_FG,C_BG);
      fill(bg>>24==0xFD? bg : TBG(bg),0,0,159,111);
      GUI_SetTextMode(2); GUI_SetColor(fg);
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
        char freq[12];
        if (show_id) format_mdc_id(freq,S->mdc_id,S->mdc_id_unverified);
        else fmt_f(S->home,freq);
        text(freq,4,72,155,85,14);
      }
      char label[12];
      if (tx? configured_tone(record,1,label) : tone_label(label)){
        GUI_SetFont(FONT16);
        text(label,4,88,155,105,14);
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
#ifdef TEMPEST_CUSTOM_THEME
extern void WIN_SetBkColor(u32,u32);
#else
#define WIN_SetBkColor   FN(0x44f0e,void(*)(u32,u32))
#endif
#ifdef TEMPEST_CUSTOM_THEME
extern void TEXT_SetColor(u32,u32);
#else
#define TEXT_SetColor    FN(0x48756,void(*)(u32,u32))
#endif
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
    if (S->txon && lcars_active()){ *col=2; return 0; }
    if (S->layout==1 && S->rx && !S->txon && custom_active() &&
        (lcars_active() || (active_palette_overrides()&((1u<<COLOR_RX_BG)|(1u<<COLOR_RX_FG))))) return 0;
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
#ifdef TEMPEST_CUSTOM_THEME
  if (lcars_active() && S->hdlg && S->scope_off && S->lcars_selected!=SELSLOT){
    u32 old=WM_GetDlgItem(S->hdlg,0x85b+S->lcars_selected);
    u32 selected=WM_GetDlgItem(S->hdlg,0x85b+SELSLOT);
    if (old) WM_Invalidate(old);
    if (selected) WM_Invalidate(selected);
    S->lcars_selected=SELSLOT;
    S->dirty=1;
  }
#endif
  if (!force && want==S->rxslot && col==S->hlcol){
#ifdef TEMPEST_CUSTOM_THEME
    if (col && !(S->tick&(LCARS_RX_HALF_TICKS-1)) && S->hdlg &&
        !S->hw_activity && !S->hw_wf && lcars_active()){
      u32 card=WM_GetDlgItem(S->hdlg,0x85b+want);
      if (card) WM_Invalidate(card);
    }
#endif
    return;
  }
  if (S->rxslot!=0xff && S->rxslot!=want) panel_paint(S->rxslot,0);
  if (want!=0xff) panel_paint(want,col);
  S->rxslot=want; S->hlcol=col;
}
/* wrappers for the stock panel fill (0x19148) and background (0x1925c) calls: they repaint the panels
   in stock colours, so the receiving panel is made green again right after */
#ifdef TEMPEST_CUSTOM_THEME
extern void PANEL_FILL(u32,u32,u32,u32,u32);
#else
#define PANEL_FILL FN(0x19148,void(*)(u32,u32,u32,u32,u32))
#endif
#ifdef TEMPEST_CUSTOM_THEME
extern void PANEL_BG(u32,u32,u32);
#else
#define PANEL_BG   FN(0x1925c,void(*)(u32,u32,u32))
#endif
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
  return GUI_CreateDialogBox(tpl,n,cb,parent,x0,y0);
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
#define BS_TPL 0x2001BA00u   /* RAM copy of the dialog template (4 x 28 bytes) */
#ifdef TEMPEST_CUSTOM_THEME
enum { VFO_CARD_MARGIN=5, VFO_CARD_GAP=3, VFO_CARD_SHADOW=2, VFO_CARD_PAD_Y=1,
       VFO_CARD_WIDTH=160-2*VFO_CARD_MARGIN-VFO_CARD_SHADOW };
static void lcars_home_layout(int count,int minimal){
  /* LCD y coordinates translated to the main client's origin at y=16. */
  static const u8 top[3][3]={{LCARS_VFO_GAP,0,0},{LCARS_VFO_GAP,56,0},{LCARS_VFO_GAP,39,74}};
  static const u8 last[3][3]={{104,0,0},{51,104,0},{34,69,104}};
  static const u8 single[12][4]={
    {160,0,1,1},{26,70,105,20},{26,12,24,13},{53,12,39,13},{26,29,128,41},
    {94,12,10,10},{105,12,10,10},{116,12,10,10},{160,0,1,1},
    {128,12,26,13},{160,0,1,1},{160,0,1,1}
  };
  for (int slot=0;slot<count;slot++){
    s16 *card=(s16*)(SKRAM+(2+13*slot)*28+10);
    int y=top[count-1][slot], bottom=last[count-1][slot];
    card[0]=5; card[1]=y; card[2]=149; card[3]=bottom-y+1;
    for (int k=1;k<13;k++){
      s16 *r=card+14*k;
      if (minimal){
        r[0]=160;
        if (k==5){
          if (count==1) r[3]=48;
          r[0]=25; r[1]=(s16)(y+(card[3]-r[3])/2); r[2]=127;
        }
        continue;
      }
      if (count==1){
        for (int j=0;j<4;j++) r[j]=single[k-1][j];
        continue;
      }
      int detail=count==3? 14 : 22;
      r[0]=160; r[1]=y; r[2]=1; r[3]=1;
      if (k==2){ r[0]=25; r[1]=y+detail; r[2]=57; r[3]=11; }
      if (k==5){ r[0]=24; r[1]=y; r[2]=111; r[3]=detail; }
      if (k==4){ r[0]=82; r[1]=y+detail; r[2]=20; r[3]=11; }
      if (k==10){ r[0]=142; r[1]=y+1; r[2]=12; r[3]=12; }
    }
  }
  for (int k=2+13*count;k<5+13*count;k++) ((s16*)(SKRAM+k*28+10))[1]=200;
}
static const u8 *custom_vfo_cards(const u8 *tpl,int n){
  int compact=custom_meter_hidden(), minimal=custom_minimal(), cards=floating_cards(), lcars=lcars_active();
  if ((n!=18 && n!=31 && n!=44) || (!compact && !minimal && !cards && !lcars && (n!=18 || !custom_active()))) return tpl;
  int count=(n-5)/13;
  if (count==2 && !CFG.watch_view) compact=0;
  const s16 *root=(const s16*)(tpl+10);
  if (root[0]!=0 || root[1]!=16 || root[2]!=160 || root[3]!=112) return tpl;
  if (*(const u16*)(tpl+2*28+12)!=16) compact=0;
  for (int c=0;c<count;c++)
    if (*(const u16*)(tpl+(2+13*c)*28+8)!=0x85b+c) return tpl;
  if (tpl!=SKRAM) for (int i=0;i<n*28;i++) SKRAM[i]=tpl[i];
  if (cards || lcars) *(s16*)(SKRAM+28+10)=160;   /* use the parent canvas in place of the stock frame */
  if (lcars_home_chrome()){
    lcars_home_layout(count,minimal);
    return SKRAM;
  }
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
      int inset=c==0? (lcars? 1 : VFO_CARD_MARGIN) : 0;
      card[0]=VFO_CARD_MARGIN; card[2]=VFO_CARD_WIDTH;
      card[1]+=(s16)inset;
      card[3]-=(s16)(inset+(lcars && count==3? 1 : VFO_CARD_GAP)+(lcars? 0 : VFO_CARD_SHADOW));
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
    if (lcars){
      if (count==3 && !minimal){
        /* The compact stock layout overlaps the name and the metadata row. */
        s16 *name=card+14*5;
        name[1]=(s16)(card[1]+8);
        if (name[3]>card[3]-10) name[3]=(s16)(card[3]-10);
      }
      /* Reserve the rail and its bottom rule without shrinking short labels. */
      int left=card[0]+LCARS_INSET, right=card[0]+card[2]-2;
      for (int k=1;k<13;k++){
        s16 *r=card+14*k;
        if (r[0]>=right){ r[0]=160; continue; }
        if (r[0]<left) r[0]=(s16)left;
        if (r[0]+r[2]>right) r[2]=(s16)(right-r[0]);
        int bottom=card[1]+card[3]-r[3]-(cards? 2 : 3);
        if (r[1]>bottom && bottom>=card[1]) r[1]=(s16)bottom;
      }
      if (!minimal){
        s16 *freq=card+14*2, *channel=card+14*4, *name=card+14*5;
        channel[0]=(s16)left;
        channel[2]=(s16)(card[14*6]-channel[0]-2);
        int freq_right=card[14*11]-3;
        if (freq[0]+freq[2]>freq_right) freq[2]=(s16)(freq_right-freq[0]);
        if (count==3) name[2]=(s16)(freq[0]-name[0]-3);
        if (count==2 && name[1]+name[3]+2>freq[1])
          name[3]=(s16)(freq[1]-name[1]-2);
      }
      card[14*3]=card[14*11]=160;
      if (count==1) card[14*8]=card[14*12]=160;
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
  /* Stock menus use the same title widget on both full and short
     dialogs. Some lists have no soft-key widget in their own template. */
  if (lcars_active() && !((const s16*)(t+10))[1] &&
      *(const u32*)(t+28)==HDR_CREATE && *(const u16*)(t+36)==0x85a){
    if (t!=SKRAM) for (int i=0;i<n*28;i++) SKRAM[i]=t[i];
    s16 *title=(s16*)(SKRAM+28+10);
    title[3]=24;
    if (n>2){
      s16 *list=title+14;
      u32 kind=*(const u32*)(t+56);
      if (LCARS_DETAILED && ((u32)tpl==0x59c58u || ((u32)tpl==BS_TPL && S->pg_which==2))){
        list[14]=160;
        list[0]=0; list[1]=27; list[2]=160; list[3]=78;
      } else if (kind==LB_CREATE || kind==0x47687u){
        int top=kind==LB_CREATE? 27 : 24;
        if (list[1]<top){ list[3]-=top-list[1]; list[1]=top; }
      } else if (list[1]>=16 && list[1]<24){
        int extra=24-list[1];
        for (int i=2;i<n;i++){
          s16 *r=title+14*(i-1);
          if (r[1]>=16 && r[1]<94) r[1]+=(s16)extra;
        }
      }
    }
    return SKRAM;
  }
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
__attribute__((minsize)) static void main_rebuild(void){
  u32 h=*(volatile u32*)(MAINDLG+4), ctx=*(volatile u32*)(MAINDLG+8);
#ifdef TEMPEST_CUSTOM_THEME
  if (!h || !ctx || !S->hdlg || (MAINDLG[0]<2 && !hide_main_bar() && !custom_active())) return;
#else
  if (!h || !ctx || (MAINDLG[0]<2 && !S->sk_hide) || !S->hdlg) return;
#endif
  WM_SendMsg(WM_GetClient(h),0x400);     /* stock close of the main screen (0x14820) */
  GO_HOME(ctx,0,3,0);                       /* standby re-open: new main screen with the new layout */
}

/* ---------------- Radio Setting -> 15 "Band Scope" (one list, stock Battery Display page style) ----- */
#ifdef TEMPEST_CUSTOM_THEME
#define HDR_SetItemText  FN(0x44fc4,void(*)(u32,int,const char*))
#endif
#ifdef TEMPEST_CUSTOM_THEME
extern void LB_SetSpacing(u32,int);
#else
#define LB_SetSpacing    FN(0x4791a,void(*)(u32,int))
#endif
#ifdef TEMPEST_CUSTOM_THEME
extern void LB_SetFont(u32,const void*);
#else
#define LB_SetFont       FN(0x478e4,void(*)(u32,const void*))
#endif
#ifdef TEMPEST_CUSTOM_THEME
extern void LB_Insert(u32,const char*,int);
#else
#define LB_Insert        FN(0x47948,void(*)(u32,const char*,int))
#endif
#define TPL_LIST ((const void*)0x5cef0)       /* stock Battery Display template: window, header, listbox, soft keys */

/* the tag is a small transparent child of the main dialog, placed over the panel's top row from the
   panel's power widget (0x81b + slot: single y16 h16, 2/3 VFOs h10, any card size) at x92..145.
   Re-created only when the slot changes; repainted when the text changes. */
static void tag_cb(wmmsg_t *m);
/* D031: two tags share this code: k=0 tone (x92..145, panel top row), k=1 narrow/wide
   (1/2 VFOs: freq row x110..145 left of the stock W/N letter; 3 VFOs: top row x58..89, left of the tone tag) */
#ifdef TEMPEST_CUSTOM_THEME
static int tag_text(int k,char *b){
  if (k) return bw_label(b);
  return tone_label(b);
}
static int tag_warn(int k){ return k && bw_warn(); }
#else
static int tag_text(int k,char *b){ return k? bw_label(b) : tone_label(b); }
#define tag_warn(k) ((k) && bw_warn())
#endif
static u8 str_sig(const char *b,int x){ u32 h=7u+(u32)x; while (*b) h=h*31u+(u8)*b++; return (u8)(h^(h>>8)^(h>>16))|1; }
static void tag_drop(int k){ u32 *hw= k? &S->hw_bw : &S->hw_tag; if (*hw){ u32 h=*hw; *hw=0; WM_DeleteWin(h); } if (k) S->bw_slot=0xff; else S->tag_slot=0xff; }
static int win_rect(u32 h,s16 *r){ u8 *p=ALLOC_LockH(h); if (!p) return 0; for (int i=0;i<4;i++) r[i]=((s16*)p)[i]; ALLOC_UnlockH(&p); return 1; }
#ifdef TEMPEST_CUSTOM_THEME
static u32 card_canvas(void){
  return lcars_active()? th_map(C_BG,1) : th_map(color_choice(COLOR_MENU_BG,C_BAR),1);
}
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
  if (lcars_active()) return;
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
  int lcars=lcars_active();
  if (!lcars && !floating_cards()){ stock_paint(h); return; }
  u8 *win=ALLOC_LockH(h);
  if (!win){ stock_paint(h); return; }
  const s16 *r=(const s16*)win;
  int right=r[2]-r[0], bottom=r[3]-r[1];
  unsigned id=*(const u16*)(win+0x30), slot=id-0x85bu;
  u32 parent=*(const u32*)(win+0x18), paper=*(const u32*)(win+0x38);
  u32 items=lcars && id==0x85a && bottom==23? *(u32*)(win+0x4c) : 0;
  ALLOC_UnlockH(&win);
  if (items){
    u8 *item=FN(0x40922,u8*(*)(u32,u32))(items,0);
    if (item){
      const char *title=(const char*)item+12;
      lcars_menu_title(rd32(item+12)==0x756e654d && !title[4]? "MENU" : title);
      ALLOC_UnlockH(&item);
      return;
    }
  }
  if (!parent || parent!=S->hdlg || slot>=3 || slot>=S->layout || bottom<2*CARD_CORNER_ROWS){
    stock_paint(h);
    return;
  }
  if (lcars){
    u32 color=lcars_vfo_color(slot);
    int style=slot==S->rxslot? S->hlcol*2 : 0;
    fill(paper>>24==0xfd? paper : TBG(paper),0,0,right,bottom);
    if (slot==SELSLOT || S->layout==1) lcars_rail(color,0,0,right,bottom,style);
    else fill(lcars_rail_ink(color,style),0,0,14,bottom);
    if (LCARS_DETAILED && S->scope_off){
      char band[2]={(char)('A'+lcars_band(slot)),0};
      GUI_SetFont(FONT8); GUI_SetColor(LCARS_BLACK); GUI_SetTextMode(2);
      text(band,3,3,11,12,14);
      if (S->layout>1){
        int y=S->layout==2? 23 : 13;
        if (y>bottom-14) y=bottom-14;
        if (style) lcars_badge(style==LCARS_RAIL_TX? LCARS_CORAL : LCARS_AMBER,
                               126,y,23,style==LCARS_RAIL_TX? "TX" : "RX");
      }
    }
    return;
  }
  if (right+1!=VFO_CARD_WIDTH){ stock_paint(h); return; }
  /* Tactical uses a flat fill. Other palettes keep the stock bevel. */
  if (theme_palette()==2) fill(paper>>24==0xfd? paper : TBG(paper),0,0,right,bottom);
  else stock_paint(h);
  paint_card_corners(right,bottom);
}

/* HEADER_SetFont recomputes the height from the stock font and frame.
   Preserve the space arranged by sk_tpl for the LCARS title. */
void custom_header_resize(u32 h,int height){
  if (lcars_active()){
    u8 *win=ALLOC_LockH(h);
    if (*(const u16*)(win+0x30)==0x85a) height=24;
    ALLOC_UnlockH(&win);
  }
  FN(0x44f96,void(*)(u32,int))(h,height);
}
#endif
static void tag_one(int k,u8 slot){
  u32 *hw= k? &S->hw_bw : &S->hw_tag; u8 *ts= k? &S->bw_slot : &S->tag_slot; u8 *sg= k? &S->bw_sig : &S->tag_sig; u8 *pd= k? &S->bw_pad : &S->tag_pad;
  char b[16]; u8 sig= tag_text(k,b)? str_sig(b,tag_warn(k)) : 0;
  if (!sig) slot=0xff;
  if (slot==0xff){ if (*hw) tag_drop(k); *sg=0; return; }
  if (!*hw || *ts!=slot){
    tag_drop(k);
    int wid= (k && S->layout<3)? (int)PANEL_IDS[5*3+slot] : 0x81b+slot;
#ifdef TEMPEST_CUSTOM_THEME
    int lcars=!k && lcars_home_chrome();
    if (lcars) wid=0x85b+slot;
#endif
    u32 hwid=WM_GetDlgItem(S->hdlg,wid); s16 rw[4], rd[4];
    if (!hwid || !win_rect(hwid,rw) || !win_rect(S->hdlg,rd)) return;
    int y=rw[1]-rd[1], h=rw[3]-rw[1]+1; if (h>16){ y+=h-16; h=16; } if (h<8||y<0) return;
    int x=92, w=54;
#ifdef TEMPEST_CUSTOM_THEME
    if (lcars){
      y=rw[1]-rd[1]+(S->layout==1? 1 : S->layout==2? 23 : 13);
      x=S->layout==1? 99 : 82;
      w=S->layout==1? 55 : 49;
      h=12;
    }
#endif
    if (k){ if (S->layout>=3) x= CFG.bw_diag? 46:58; else x= CFG.bw_diag? 98:110; w=(S->layout>=3? 90:146)-x; }
    *hw=WM_CreateChild(x,y,w,h,S->hdlg,3,(void*)tag_cb,0);       /* SHOW|HASTRANS: only the box is drawn */
    *ts=slot; *sg=sig; return;
  }
  if (sig!=*sg){ *sg=sig; WM_Invalidate(*hw); }
  else if (S->layout>=2 && ((S->rxslot==slot)!=*pd)){ *pd=(S->rxslot==slot); WM_Invalidate(*hw); }   /* panel green <-> stock: swap the tag colours */
}
#ifdef TEMPEST_CUSTOM_THEME
static void mdc_invalidate_card(u8 slot){
  static const u8 groups[]={PANEL_FREQUENCY,PANEL_CHANNEL,PANEL_CHANNEL_LABEL};
  for (u32 i=0;i<sizeof(groups);i++){
    u32 widget=WM_GetDlgItem(S->hdlg,PANEL_IDS[3*groups[i]+slot-1]);
    if (widget) WM_Invalidate(widget);
  }
}

static void mdc_update_card(void){
  u8 slot=0;
  if (S->hdlg && !S->txon && !S->hw_wf && mdc_visible() && !custom_minimal())
    slot=(u8)(freq_slot(S->mdc_id_hz)+1u);
  u8 previous=S->mdc_card_slot;
  if (slot==previous && !S->mdc_card_dirty) return;
  S->mdc_card_dirty=0;
  S->mdc_card_slot=slot;
  if (!S->hdlg) return;
  if (previous && previous!=slot) mdc_invalidate_card(previous);
  if (slot) mdc_invalidate_card(slot);
  if (S->hw_activity) WM_Invalidate(S->hw_activity);
}
#endif

void tag_update(void){
  if (S->layout<2) S->tn_slot=0; else if (S->rx && S->rxslot!=0xff) S->tn_slot=S->rxslot;
#ifdef TEMPEST_CUSTOM_THEME
  mdc_update_card();
#endif
  u8 slot=S->tn_slot;
#ifdef TEMPEST_CUSTOM_THEME
  if (custom_minimal() || activity_wanted()) slot=0xff;
#endif
  if (!S->hdlg || !S->hw_meter || S->hw_wf || S->txon) slot=0xff;
  tag_one(0, CFG.tone_decode? slot : 0xff);
  tag_one(1, CFG.bw_detect? slot : 0xff);
  if (S->hw_wf){                                                     /* D031: the waterfall info line shows them instead (W1) */
    char b[16]; u8 w=0;
    if (!S->txon){ if (tone_label(b)) w=str_sig(b,0); if (bw_label(b)) w=(u8)(w*13u+str_sig(b,bw_warn())); }
    if (w!=S->wf_sig){ S->wf_sig=w; S->wfnew=1; }                    /* repainted on the next redraw tick */
  }
}
static void tag_cb(wmmsg_t *m){
  int k= m->hWin==S->hw_bw? 1 : m->hWin==S->hw_tag? 0 : -1;
  if (m->MsgId==0x0f && k>=0){
    char b[16]; if (!tag_text(k,b)) return;
    s16 r[4]; if (!win_rect(m->hWin,r)) return;
    int h=r[3]-r[1], w=r[2]-r[0];
#ifdef TEMPEST_CUSTOM_THEME
    if (!k && lcars_home_chrome()){
      fill(LCARS_BLACK,0,0,w,h);
      lcars_badge(LCARS_LAVENDER,0,0,w+1,b);
      return;
    }
#endif
    int green = S->layout>=2 && S->rxslot==(k? S->bw_slot : S->tag_slot) && S->hlcol==1;   /* panel already green: white tag */
    u32 bg= green? 0xFFFFFFFFu : C_RX, fg= green? C_RX : 0xFFFFFFFFu;
    if (tag_warn(k)){ bg=C_AMB; fg=0xFF000000u; }     /* signal is not what the channel is set to (D038: tone too) */
    fill(bg,0,0,w,h);
    GUI_SetFont((S->layout==3 || (k && CFG.bw_diag))? FONT8 : FONT10);
    GUI_SetTextMode(2); GUI_SetColor(fg);
    text(b,0,0,w,h,2|12);                                    /* centred both ways */
    return;
  }
  if (m->MsgId==0x0b){ if (m->hWin==S->hw_tag) S->hw_tag=0; if (m->hWin==S->hw_bw) S->hw_bw=0; }      /* WM_DELETE (dialog closed) */
  WM_DefaultProc(m);
}
#define FONT_SK ((const void*)0x69558)
#define BS_N 6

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
  ,"LCARS","User",LOGGING_TITLE
#endif
};
#ifdef TEMPEST_CUSTOM_THEME
static const char *const CUSTOMIZED_THEMES[]={"Stock (Customized)","Dark (Customized)","Tactical (Customized)","LCARS (Customized)"};
static const char *const PROFILE_TITLES[]={"Customize Stock","Customize Dark","Customize Tactical","Customize LCARS"};
static int palette_first_color(void){ return S->theme==CUSTOM_THEME? PALETTE_FIRST_COLOR : 0; }
#define PALETTE_NAMES(entry) \
  entry("Preset: ","Stock") entry("Preset: ","Dark") entry("Preset: ","Tactical") \
  entry("","Solarized Light") entry("","One Dark") entry("","Dracula") entry("","Paper") entry("","LCARS")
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
  case 0: if (S->theme==THEME_LCARS) return lcars_titan()? "Variant: Titan" : "Variant: TNG";
          return S->theme<CUSTOM_THEME? PALETTE_SETTING_LABELS[theme_palette()] :
                 S->palette_is_user? "Palette (User)" : PALETTE_SETTING_LABELS[custom_preset()];
  case 1: return S->custom_options&CUSTOM_HIDE_METER? "S-meter: Off" : "S-meter: On";
  case 2: return S->custom_options&CUSTOM_SLOW_FLASH? "Scan LED: Slow flash" : "Scan LED: Stock";
  case 3: return S->custom_scan_fast? "Scan speed: Fast" : "Scan speed: Stock";
  case 4: return SCAN_LED_COLOR_TITLE;
  case 5: return "Minimal view";
  case USER_TAKEOVER_ROW: return (S->custom_display&DISPLAY_TAKEOVER)? "RX/TX screen: On" : "RX/TX screen: Off";
  case USER_SOFTKEY_ROW: return (S->custom_display&DISPLAY_SOFTKEYS)? "Main soft keys: Show" : "Main soft keys: Hide";
  case USER_CARDS_ROW: return floating_cards()? "VFO cards: Floating" : "VFO cards: Stock";
  case USER_MDC_ROW: return (S->custom_display&DISPLAY_MDC_MUTE)? "MDC Mute: On" : "MDC Mute: Off";
  case PROFILE_RESET_ROW: return S->theme==THEME_LCARS? "Palette (LCARS)" : PROFILE_RESET_TITLE;
  case PROFILE_RESET_ROW+1: return PROFILE_RESET_TITLE;
#ifdef TEMPEST_FONT_PICKER
#ifdef TEMPEST_NATIVE_DIGITS
  case 6: return S->custom_options&CUSTOM_STOCK_FONT? "Font: Stock" :
#ifdef TEMPEST_TYPEFACE
#ifdef TEMPEST_MICRO_GROTESK
    S->custom_typeface? "Font: Micro Grotesk" :
#elif defined(TEMPEST_ANTONIO)
    S->custom_typeface? "Font: Antonio" :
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
  if (row==0 && S->theme==THEME_LCARS){
    S->custom_display^=DISPLAY_LCARS_TITAN;
    return profile_save();
  }
  if (row>=USER_TAKEOVER_ROW && row<=USER_MDC_ROW){
    u8 previous=S->custom_display;
    u8 flag=row==USER_MDC_ROW? DISPLAY_MDC_MUTE : (u8)(DISPLAY_TAKEOVER<<(row-USER_TAKEOVER_ROW));
    S->custom_display^=flag;
    u8 base=S->palette_have? S->palette_base : PALETTE_IDS[custom_preset()];
    if (palette_save(base,S->palette_is_user,S->palette_colors)) return 1;
    S->custom_display=previous;
    return 0;
  }
  u8 options=S->custom_options, scan=scan_options();
  switch (row){
  case 1: options^=CUSTOM_HIDE_METER; break;
  case 2: options^=CUSTOM_SLOW_FLASH; break;
  case 3: scan^=4u; break;
  case 5: scan^=1u; break;
#ifdef TEMPEST_FONT_PICKER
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
  if (S->pg_which==PAGE_CUSTOM) return PROFILE_RESET_ROW+1+(S->theme==THEME_LCARS);
  if (S->pg_which==PAGE_PALETTE_RESET) return CUSTOM_PALETTE_COUNT;
  if (S->pg_which==PAGE_DEFAULTS_RESET) return 1;
  if (S->pg_which==PAGE_LOGGING) return 6;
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
#ifdef TEMPEST_CUSTOM_THEME
extern int GUI_Exec(void);
#else
#define GUI_Exec    FN(0x41a24,int(*)(void))     /* stock: paint every invalid window now */
#endif
/* Theme code in EEPROM 0xFC. The lower five bits store other settings. */
__attribute__((minsize)) static void th_apply(u8 row){
#ifdef TEMPEST_CUSTOM_THEME
  if (row>CUSTOM_THEME) return;
  u8 b=0; EE_READ(EE_SPAN,&b,1); b=(u8)((b&0x1f)|(theme_code(row)<<5));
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
  int lcars=lcars_active();
  u32 canvas=lcars? LCARS_BLACK : 0xFFF3F4F6u;
  u32 ink=lcars? LCARS_PEACH : 0xFF111820u;
  fill(TRAW(canvas),0,0,139,93);
  GUI_SetFont(FONT10); GUI_SetTextMode(2);
  if (S->pg_which==PAGE_PALETTE){
    int top=S->pg_val>5? S->pg_val-5 : 0;
    int first_color=palette_first_color();
    for (int row=top;row<top+6 && row<pg_n();row++){
      int y=(row-top)*14, selected=row==S->pg_val;
      if (selected){
        if (lcars) lcars_block(LCARS_PEACH,0,y+1,139,y+12);
        else fill(TRAW(0xFF1F4774u),0,y,139,y+13);
      }
      GUI_SetColor(TRAW(selected? (lcars? LCARS_BLACK : C_BG) : ink)); text(pg_txt(row),6,y+2,110,y+12,0);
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
  int height=led? 12 : 10;
  for (int i=0;i<count;i++){
    int x=(led? 16 : 5)+22*(i%SWATCH_COLS), y=(led? 32 : 2)+(height+3)*(i/SWATCH_COLS);
    int selected=i==S->pg_val;
    u32 c=led? LED_COLORS[i].rgb : i? SWATCH_RGB[i] : role_default(S->palette_role);
    fill(TRAW(selected? ink : 0xFF909AA4u),x,y,x+19,y+height);
    if (selected) fill(TRAW(0xFFFFFFFFu),x+1,y+1,x+18,y+height-1);
    fill(TRAW(c),x+2,y+2,x+17,y+height-2);
    if (i==saved){
      GUI_SetFont(FONT8); GUI_SetColor(TRAW(lum(c)<1200? 0xFFFFFFFFu : ink));
      text("*",x+2,y+2,x+17,y+height-2,2);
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

static void paint_logging(void){
  const char *state=!mdc_enabled()? "Off" : S->mdc_setup==2? "Check modem" :
                    S->mdc_active? "Guarding" : S->mdc_awake_now? "Ready" : "Waiting";
  fill(TBG(C_BG),0,0,139,LOG_HEIGHT-1);
  GUI_SetFont(FONT10); GUI_SetTextMode(2); GUI_SetColor(C_FG);
  text("MDC modem",5,1,76,13,0);
  text(state,76,1,134,13,1);

  const char *const labels[]={"Match","Mute","Frame","ID"};
  const u8 totals[]={S->mdc_syncs,S->mdc_mutes,S->mdc_frames,S->mdc_ids};
  GUI_SetFont(FONT8);
  for (int i=0;i<4;i++){
    char number[4];
    int x=5+i*33;
    text(labels[i],x,15,x+31,24,2);
    utoa_(totals[i],number);
    text(number,x,23,x+31,32,2);
  }
  fill(C_DIM,5,33,134,33);

  GUI_SetFont(FONT10);
  GUI_SetColor(C_FG);
  u8 count=S->log_count, next=S->log_next;
  if (!count){
    char trace[]="Poll0 RX0 IRQ0 Sync0";
    u8 seen=S->mdc_observed;
    trace[4]+=!!(seen&MDC_SEEN_POLL);
    trace[8]+=!!(seen&MDC_SEEN_RX);
    trace[13]+=!!(seen&MDC_SEEN_IRQ);
    trace[19]+=!!(seen&MDC_SEEN_SYNC);
    text(trace,5,35,134,48,0);
  }
  for (int row=0;row<LOG_VISIBLE && S->pg_val+row<count;row++){
    u32 index=(next+LOG_CAPACITY-1-S->pg_val-row)%LOG_CAPACITY;
    radio_event_t event=S->events[index];
    char id[10];
    const char *label;
    switch (event.kind){
      case LOG_MDC_MUTED: label="MDC muted"; break;
      case LOG_MDC_NO_AUDIO: label="MDC no audio"; break;
      case LOG_MDC_ID:
      case LOG_MDC_ID_UNVERIFIED:
        format_mdc_id(id,event.id,event.kind==LOG_MDC_ID_UNVERIFIED);
        label=id;
        break;
      default: label="MDC CRC failed"; break;
    }
    u32 age=(RTOS_TICKS-event.tick)/1000u;
    char elapsed[12], *p=utoa_(age>=60? age/60 : age,elapsed);
    *p++=age>=60? 'm' : 's'; *p=0;
    int y=34+12*row;
    text(label,5,y,104,y+12,0);
    text(elapsed,105,y,134,y+12,1);
  }
}
#endif
__attribute__((minsize)) static void bs_list_cb(wmmsg_t *m){
  if (m->MsgId!=0x0f){ WM_DefaultProc(m); return; }
#ifdef TEMPEST_CUSTOM_THEME
  if (S->pg_which==PAGE_LOGGING){ paint_logging(); return; }
  if (S->pg_which>=PAGE_PALETTE && S->pg_which<PAGE_PALETTE_RESET){ paint_palette(); return; }
#endif
  u8 n=pg_n(), saved=S->pg_which==4? S->sk_hide : S->pg_which==3? S->pd_idx : S->pg_which==2? S->theme : S->pg_which? 0xff : bs_current();
#ifdef TEMPEST_CUSTOM_THEME
  if (S->pg_which==PAGE_CUSTOM && S->custom_minimal) saved=5;
  if (S->pg_which==PAGE_PALETTE_RESET) saved=user_base_row();
#endif
  u8 top= S->pg_val>5? S->pg_val-5 : 0;            /* D024: 6 rows visible, the list scrolls with the selection */
  if (n>top+6) n=top+6;
#ifdef TEMPEST_CUSTOM_THEME
  int lcars=lcars_active(), lcars_theme=LCARS_DETAILED && lcars && S->pg_which==2;
  if (lcars_theme) fill(LCARS_BLACK,0,0,159,77);
  else
#endif
  fill(TBG(C_BG),0,0,139,93);
  GUI_SetFont(FONT10); GUI_SetTextMode(2);
  for (int i=top;i<n;i++){
    int y=(i-top)*
#ifdef TEMPEST_CUSTOM_THEME
        (lcars_theme? 13 : 14)
#else
        14
#endif
        , cur=(i==S->pg_val);
#ifdef TEMPEST_CUSTOM_THEME
    if (lcars){
      if (lcars_theme){
        if (cur) lcars_block(LCARS_AMBER,7,y,153,y+11);
        else fill(LCARS_BAND[(i-top)%3],8,y+2,11,y+9);
        if (cur || i==saved) fill(cur? LCARS_BLACK : LCARS_AMBER,13,y+5,15,y+7);
      } else {
        if (cur) lcars_block(LCARS_PEACH,0,y+1,139,y+12);
        else fill(LCARS_LAVENDER,0,y+2,1,y+11);
        if (i==saved) fill(cur? LCARS_BLACK : LCARS_PEACH,6,y+6,8,y+8);
      }
    } else
#endif
    {
      if (cur) fill(TBG(C_BAR),0,y,139,y+13);
      if (i==saved) for (int r=0;r<6;r++) for (int c=0;c<7;c++) if (TICK[r]>>c&1)
        fill(cur? 0xFFFFFFFFu : 0xFF009600u,3+c,y+4+r,3+c,y+4+r);
    }
    u32 ink=cur? 0xFFFFFFFFu : C_FG;
#ifdef TEMPEST_CUSTOM_THEME
    if (lcars && cur) ink=LCARS_BLACK;
#endif
    int x=13;
#ifdef TEMPEST_CUSTOM_THEME
    if (lcars_theme){
      GUI_SetColor(cur? LCARS_BLACK : LCARS_CREAM);
      text(pg_txt(i),21,y+1,148,y+10,12);
    } else
#endif
    { GUI_SetColor(ink); text(pg_txt(i),x,y+2,136,y+12,0); }
#ifdef TEMPEST_CUSTOM_THEME
    if (!S->pg_which){ GUI_SetColor(cur? ink : C_DIM); text(BS_STEP[i],13,y+2,136,y+12,1); }
#else
    if (!S->pg_which){ GUI_SetColor(cur? 0xFFFFFFFFu : C_DIM); text(BS_STEP[i],13,y+2,136,y+12,1); }
#endif
#ifdef TEMPEST_CUSTOM_THEME
    if (S->pg_which==PAGE_CUSTOM && i==4){
      fill(TRAW(0xFF697481u),116,y+2,133,y+11);
      fill(TRAW(LED_COLORS[S->custom_led_color].rgb),117,y+3,132,y+10);
    }
#endif
  }
#ifdef TEMPEST_CUSTOM_THEME
  if ((S->pg_which==PAGE_PALETTE_RESET || S->pg_which==PAGE_DEFAULTS_RESET || S->pg_which==PAGE_CUSTOM) && S->pg_changed==2){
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
__attribute__((noinline))
static const char *theme_softkey(void){
  return S->pg_val==THEME_LOGGING_ROW? "Open" : S->pg_val==S->theme? "Customize" : "Select";
}
static void update_theme_softkey(u32 client){
  HDR_SetItemText(WM_GetDlgItem(client,0x85e),0,theme_softkey());
  if (lcars_active()) WM_Invalidate(client);
}
#endif
__attribute__((minsize)) static void bs_cb(wmmsg_t *m){
  u32 id=(u32)m->MsgId;
#ifdef TEMPEST_CUSTOM_THEME
  if (LCARS_DETAILED && id==0x0f && S->pg_which==2 && lcars_active()){
    lcars_menu_footer(theme_softkey());
    return;
  }
#endif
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
    if (S->pg_which==PAGE_LOGGING) title=LOGGING_TITLE;
#endif
    HDR_AddItem(h,0xa0,title,0xe);
    h=WM_GetDlgItem(m->hWin,0x80a);
    LB_SetSpacing(h,14); LB_SetFont(h,FONT10);   /* row pitch 14 px: all 6 rows fit above the soft keys (stock 0x16 showed 3) */
#ifdef TEMPEST_CUSTOM_THEME
    if (S->pg_which!=PAGE_SWATCHES && S->pg_which!=PAGE_LED_SWATCHES && S->pg_which!=PAGE_LOGGING)
#endif
    {
      for (int i=0;i<pg_n();i++) LB_Insert(h,S->pg_which? pg_txt(i) : "",i);
      LB_SetSel(h,S->pg_val);
    }
    int list_height=94,list_width=140;
#ifdef TEMPEST_CUSTOM_THEME
    if (S->pg_which==PAGE_LOGGING) list_height=LOG_HEIGHT;
    if (LCARS_DETAILED && S->pg_which==2 && lcars_active()){
      LB_SetSpacing(h,13); list_width=160; list_height=78;
    }
#endif
    S->pg_ov=WM_CreateChild(0,0,list_width,list_height,h,2,(void*)bs_list_cb,0);   /* D012: opaque overlay over the whole listbox (both pages) */
    if (!S->pg_which
#ifdef TEMPEST_CUSTOM_THEME
      && !(LCARS_DETAILED && lcars_active())
#endif
  ) WM_CreateChild(0,18,160,8,m->hWin,3,(void*)bs_hdr_cb,0);  /* D017: 2 px gap below the blue title bar (was y16, abutting it) */
    h=WM_GetDlgItem(m->hWin,0x85e);
    WIN_SetBkColor(h,0xFF00B2EDu); HDR_SetTextColor(h,0xFF000000u); HDR_SetFont(h,FONT_SK);
#ifdef TEMPEST_CUSTOM_THEME
    HDR_AddItem(h,0x50,S->pg_which==PAGE_LOGGING? "" : S->pg_which>=PAGE_PALETTE_RESET? "Reset" : S->pg_which==2? theme_softkey() : "Select",0xe);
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
#ifdef TEMPEST_CUSTOM_THEME
    if (S->pg_which==PAGE_LOGGING){
      if (id==0x402 && S->pg_val) S->pg_val--;
      if (id==0x403 && S->pg_val+LOG_VISIBLE<S->log_count) S->pg_val++;
      logging_refresh();
      return;
    }
#endif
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
    if (S->pg_which==PAGE_LOGGING) return 1;
    if (S->pg_which>=PAGE_CUSTOM && S->theme==CUSTOM_THEME && S->user_reset_pending && !finish_user_reset())
      return show_save_error();
    if (S->pg_which==2){
      if (S->pg_val==THEME_LOGGING_ROW){
        WM_SendMsg(WM_GetClient(S->pg_hwin),0x401);
        pg_module(ctx,0,3,PAGE_LOGGING);
      } else if (S->pg_val==S->theme){
        WM_SendMsg(WM_GetClient(S->pg_hwin),0x401);
        pg_module(ctx,0,3,PAGE_CUSTOM);
      } else {
        int lcars=lcars_active();
        th_apply(S->pg_val);
        if (lcars!=lcars_active()){
          WM_SendMsg(WM_GetClient(S->pg_hwin),0x401);
          pg_module(ctx,0,3,2);
          return 1;
        }
        update_theme_softkey(S->pg_client);
        WM_InvalAll(S->pg_hwin); GUI_Exec();
      }
      return 1;
    }
    if (S->pg_which==PAGE_CUSTOM){
      int lcars=S->theme==THEME_LCARS;
      if (S->pg_val==(lcars? PROFILE_RESET_ROW : 0)){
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
      if (S->pg_val==PROFILE_RESET_ROW+lcars){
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
    if (which==PAGE_CUSTOM || which==PAGE_LOGGING) S->pg_val=0;
    if (which==PAGE_PALETTE_RESET) S->pg_val=user_base_row();
    if (which==PAGE_DEFAULTS_RESET) S->pg_val=0;
    if (which==PAGE_PALETTE) S->pg_val=S->palette_row;
    if (which==PAGE_SWATCHES) S->pg_val=S->palette_is_user? S->palette_colors[S->palette_role] : 0;
    if (which==PAGE_LED_SWATCHES) S->pg_val=S->custom_led_color;
#endif
    { const u8 *src=(const u8*)TPL_LIST; u8 *dst=(u8*)BS_TPL;   /* stock template, but its listbox has 3 rows */
      for (int i=0;i<4*28;i++) dst[i]=src[i];
      *(u32*)(dst+2*28+20) = (*(const u32*)(src+2*28+20) & ~0xffu) | (pg_n()>6? 6 : pg_n());
#ifdef TEMPEST_CUSTOM_THEME
      if (which==PAGE_LOGGING){
        *(s16*)(dst+2*28+12)=18;
        *(s16*)(dst+2*28+16)=LOG_HEIGHT;
      }
#endif
    }   /* Para low byte = row count (D024: at most 6 shown) */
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
