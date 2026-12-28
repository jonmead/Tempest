/* SPDX-License-Identifier: GPL-3.0-or-later
   Copyright (C) 2026 Tempitor. Part of Tempest, see LICENSE and NOTICE at the repository root. */
  .syntax unified
  .thumb
  .section .text.start,"ax"
  .global CFG
  .align 2
#ifdef TEMPEST_CUSTOM_THEME
  .section .text.custom_theme,"ax"
#if defined(TEMPEST_FONT_BANK) && !defined(TEMPEST_TAHOMA)
  .global custom_font_glue
  .thumb_func
custom_font_glue:
  push {r0, r1, r2, r3, r4, lr}
  ldr r0, [sp, #40]      @ original stack argument at sp+16: glyph bitmap
  bl custom_font_bitmap
  str r0, [sp, #40]
  pop.w {r0, r1, r2, r3, r4, lr}
  ldr ip, =0x45745
  bx ip
  .ltorg
#endif

#ifdef TEMPEST_TYPEFACE
  .global custom_typeface_glue
  .thumb_func
custom_typeface_glue:
  push {r1, r2, r3, lr}
  bl custom_typeface_face
  pop.w {r1, r2, r3, lr}
  push {r4, r5, r6, lr}  @ replay GUI_SetFont's entry
  mov r4, r0
  ldr ip, =0x42be5
  bx ip
  .ltorg
#endif
  .global custom_card_paint_glue
  .thumb_func
custom_card_paint_glue:
  mov r0, r5
  mov r1, r4
  b.w custom_card_paint

  .global battery_percent_glue
  .thumb_func
battery_percent_glue:
  ldrb r1, [r4, #0x19]  @ stock percentage, used only to format the label
  cmp r1, #100
  it hi
  movhi r1, #100
  udiv r0, r1, r5       @ replay the stock tens calculation
  bx lr

  .global custom_radio_indicator_glue
  .thumb_func
custom_radio_indicator_glue:
  ldr ip, [r4, #8]       @ row being painted
  cmp ip, r7            @ stock selected row
  bne 2f
  push {r0-r3, r4, lr}
  bl custom_radio_ink
  cbz r0, 1f
  str r0, [sp, #32]      @ center mark color in the caller's third stack argument
  mov.w r0, #0xfd000000
  str r0, [sp, #28]      @ inner ring behind the center mark
1:
  pop.w {r0-r3, r4, lr}
2:
  ldr ip, =0x441b5       @ stock radio circle painter, with original geometry
  bx ip

  .global custom_scan_status_glue
  .thumb_func
custom_scan_status_glue:
  mov r0, r5
  ldrb r1, [r4, #1]
  pop.w {r4, r5, r6, lr}
  b.w custom_scan_status

  .global scan_menu_key_glue
  .thumb_func
scan_menu_key_glue:
  push {r4, lr}
  ldr ip, =0x2cead
  blx ip
  pop.w {r4, lr}
  mov r4, r0             @ return the Scan Set key handler's consumed result
  bx lr

  .global custom_scan_interval_glue
  .thumb_func
custom_scan_interval_glue:
  push {r1, lr}
  mov r0, r6
  bl custom_scan_interval    @ r1 is the incremented factory scan counter
  mov r2, r0
  pop.w {r1, lr}
  udiv r0, r1, r2
  bx lr

  .global custom_scan_hold_glue
  .thumb_func
custom_scan_hold_glue:
  ldrh.w r1, [sb, #0xe]  @ configured stock hang delay
  mov r0, r5            @ stock scan callback's radio
  b.w custom_scan_hold

  .global mdc_poll_glue
  .thumb_func
mdc_poll_glue:
  mov r0, r4           @ radio context from the stock receive routine
  b.w mdc_poll

  .global mdc_irq_glue
  .thumb_func
mdc_irq_glue:
  push {r4, lr}
  bl mdc_flags
  pop.w {r4, lr}
  cmp.w r0, #0x10000  @ marked: MDC acknowledged and read the vector
  blo 1f
  uxth r0, r0
  tst.w r0, #0x0800   @ stock can retry 500 times looking for DTMF
  it eq
  moveq r5, #1        @ MDC IRQ alone must not start that retry loop
1:
  bx lr

  .global mdc_bk_write_glue
  .thumb_func
mdc_bk_write_glue:
  cmp r0, #0x47
  beq 2f
  cmp r0, #0x3f
  beq 2f
#ifdef TEMPEST_MDC_DOS
  cmp r0, #0x24
  beq 2f
  cmp r0, #9
  bne 3f
  cmp.w r1, #0x2000
  blo 2f
  b mdc_bk_write_raw
3:
#endif
  cmp r0, #0x70
  bne mdc_bk_write_raw
2:
  b.w mdc_write_guarded

  .global mdc_bk_read_glue
  .thumb_func
mdc_bk_read_glue:
  adr.w ip, mdc_bk_read_stock
  orr ip, ip, #1
  b mdc_bk_transfer

  .global mdc_bk_write_raw
  .thumb_func
mdc_bk_write_raw:
  adr.w ip, mdc_bk_write_stock
  orr ip, ip, #1

mdc_bk_transfer:
  push {r4, lr}
  mrs r4, primask
  cpsid i                 @ keep each BK serial transfer indivisible
  blx ip
  msr primask, r4
  pop {r4, pc}

mdc_bk_read_stock:
  push {r4, r5, r6, lr}
  mov r5, r0
  ldr ip, =0x971b
  bx ip

mdc_bk_write_stock:
  push.w {r4, r5, r6, r7, r8, lr}
  ldr ip, =0x96c1
  bx ip
  .ltorg

  .global custom_systick_glue
  .thumb_func
custom_systick_glue:
  push {r4, lr}
  bl custom_systick
  pop.w {r4, lr}
  ldr ip, =0x13e17
  bx ip
  .ltorg
  .section .text.start,"ax"
#endif
CFG:
  .word 0x31504353    @ magic 'SCP1'
  .word 1             @ enable
  .word 6250          @ step_hz
  .word 18            @ half_points  (37 bars, +-112.5 kHz)
  .word 2500          @ dwell_us
  .word 1             @ hop_ticks
  .word 1             @ pts_per_hop
  .word 5             @ redraw_ticks
  .word 0             @ rssi_cal_db
  .word -130          @ floor_dbm
  .word -70           @ top_dbm
  .word 3             @ quiet_ticks
  .word 1             @ watch_view
  .word 25            @ recentre_ticks (~0.5 s)
  .word 3             @ dw_pts (points per hop with two VFOs watched)
  .word 1             @ dw_quiet
  .word 1             @ toggle_key (internal code: key 0 = 1)
  .word 1             @ scope_on at power-on
  .word 1             @ even_hops
  .word 2             @ meter_gap
  .word 2             @ meter_every
  .word 10            @ lock_margin (D015: dB a peak must stand above the sweep average to dwell)
  .word 1             @ tone_decode (D021)
  .word 0             @ tone_diag (unused since the panel tag)
  .word 0             @ bw_detect (D031; D033: off, shelved - no BK4819 reading separates N/W)
  .word 2             @ bw_diag (D031: 1 raw peaks; D032: 2 live averages 6F/65/63)
  .word 0             @ bw_src (0 REG_64, 1 REG_6F)
  .word 10            @ bw_scale_n (0.1 kHz per 1000 raw, narrow channel)
  .word 10            @ bw_scale_w (same, wide channel)
  .word 35            @ bw_thresh (0.1 kHz)
  .word 200           @ bw_min (raw)
  .word 4             @ bw_skip (odd ticks after squelch opens)

@ entered from 0x101e6 (b.w) in the radio tick: r0 = tick counter, r4 = radio,
@ r5 = rx cfg, stack holds {r4,r5,r6,lr} of the stock function 0x101a2
  .global tick_glue
  .thumb_func
tick_glue:
  lsls r0, r0, #31
  bne 1f
  mov r1, r5            @ even tick: run the stock RX poll/update (was a tail call to 0xfd7e)
  mov r0, r4
  ldr r2, =0xfd7f
  blx r2
  mov r5, r0            @ keep its return value (r5 is restored by the pop below)
  mov r0, r4
  bl scope_tick_even
  mov r0, r5
  pop {r4, r5, r6, pc}
1:
  mov r0, r4
  bl scope_tick
  pop {r4, r5, r6, pc}
  .ltorg

@ entered from 0x3b862 (b.w): r0 = module ctx, r1 = key code, r2 = event
  .global key_glue
  .thumb_func
key_glue:
  push {r0, r1, r2, r3, ip, lr}
  mov r0, r1
  mov r1, r2
  bl key_hook
  pop {r0, r1, r2, r3, ip, lr}
  push {r2, r3, r4, r5, r6, lr}
  mov r6, r0
  ldr ip, =0x3b867
  bx ip
  .ltorg

@ ---- monitor: also bypass tone-mismatch mute and DTMF-decode (selective call) mute ----
@ entered from 0xfdb8 in the RX state update 0xfd7e, right after the RX poll returned (r0 = poll
@ result, r4 = radio).  [sp,#0x14] is the poll's "tone mismatch, keep audio muted" flag.
  .global mon_poll_glue
  .thumb_func
mon_poll_glue:
  mov r6, r0              @ poll result (stock: mov r6,r0)
  ldrb r1, [r4, #8]
  lsls r1, r1, #30        @ radio[8] bit1 = monitor on
  bpl 1f
  movs r1, #0
  strb r1, [sp, #0x14]    @ tone-mismatch mute flag
  movs r1, #1
  strb r1, [sp, #0x10]    @ REG_0C bit1 copy: with a tone set and this 0, 0xff48 closes the audio
  ldr r1, =0x1fff947c     @ RX state byte [2]: 2/6 = squelch open but waiting for the RX tone
  ldrb r2, [r1, #2]
  cmp r2, #2
  beq 3f
  cmp r2, #6
  bne 1f
3:
  adds r2, #1             @ -> 3/7 = open, audio allowed (stock then turns the speaker on)
  strb r2, [r1, #2]
1:
  mov r0, r4
  ldr ip, =0xfdbd
  bx ip

@ entered from 0x1001e: stock tests DTMF-decode enable (cfg[6] bit2) and, if set, keeps audio muted
@ until a DTMF code from the channel's list is received.  With monitor on, take the no-decode path.
  .global mon_dtmf_glue
  .thumb_func
mon_dtmf_glue:
  ldrb r0, [r4, #8]
  lsls r0, r0, #30
  bpl 2f
  ldr ip, =0x100d1        @ decode-off path: audio allowed
  bx ip
2:
  ldrb r0, [r5, #6]
  lsls r0, r0, #0x1d      @ flags for the stock bpl at 0x10022
  ldr ip, =0x10023
  bx ip
  .ltorg

@ entered from 0xfc88 in the RX state machine 0xfc5c (r5 = radio, r6 = rx cfg) when the squelch has
@ just opened: stock goes to "open, waiting for tone" (state 2/6, no audio) if cfg[4] (RX tone) is set.
@ With monitor on, take the no-tone path (state 3/7, audio).  On reverse the TX tone becomes the RX
@ tone and the stock monitor tone-off does not clear it.
  .global mon_tone_glue
  .thumb_func
mon_tone_glue:
  ldrb r0, [r5, #8]
  lsls r0, r0, #30
  bpl 1f
  ldr ip, =0xfcbd
  bx ip
1:
  ldrb r0, [r6, #4]
  cbz r0, 2f
  ldr ip, =0xfc8d
  bx ip
2:
  ldr ip, =0xfcbd
  bx ip
  .ltorg

@ ---- Radio Setting list with a 15th item (Band Scope) ----
@ 0x15920 (list fill loop set-up: ldr.w r8,=0x1fff96a0; add.w r8,#0xc; add.w sb,r8,#0x38)
  .global rs_fill_glue
  .thumb_func
rs_fill_glue:
  bl rs_tables
  ldr r8, =0x2001D600
  ldr sb, =0x2001D650
  ldr ip, =0x1592d
  bx ip
@ 0x159ea in the Radio Setting key handler (add.w r8,r5,#0x44 = entry table; then cmp r0,#0)
  .global rs_key_glue
  .thumb_func
rs_key_glue:
  ldr r8, =0x2001D650
  cmp r0, #0
  ldr ip, =0x159f1
  bx ip
  .ltorg

@ ---- Key Function Select with Band Scope ----
@ 0x1d31c (list fill set-up: ldr.w r8,=0x1fff9d28; add.w r8,#0x18; add.w sb,r8,#0x34)
  .global kf_fill_glue
  .thumb_func
kf_fill_glue:
  bl kf_tables
  ldr r8, =0x2001B900
  ldr sb, =0x2001B940
  ldr ip, =0x1d329
  bx ip
@ 0x1d3d0 (function id -> row + row count), r4 = state
  .global kf_open_glue
  .thumb_func
kf_open_glue:
  mov r0, r4
  bl kf_open
  ldr ip, =0x1d489
  bx ip
@ 0x1d55c (row -> function id on Select), r4 = state
  .global kf_sel_glue
  .thumb_func
kf_sel_glue:
  mov r0, r4
  bl kf_sel
  ldr ip, =0x1d619
  bx ip
  .ltorg

@ ---- D003: side keys as PTT by VFO view ----
@ 0x367a6 in the side-key translator 0x36770 (stock: ldrb.w r0,[sb,#1]); sb = raw key event, r4 = msg
  .global side_glue
  .thumb_func
side_glue:
  mov r0, sb
  mov r1, r4
  bl side_ptt
  cbz r0, 1f
  subs r5, r0, #1         @ 1 -> swallowed (return 0), 2 -> msg filled (return 1)
  ldr ip, =0x368d5        @ mov r0,r5; return
  bx ip
1:
  ldrb.w r0, [sb, #1]
  ldr ip, =0x367ab
  bx ip
@ 0x383de in the PTT handler 0x38322 (stock: cmp r5,#0xd; beq): r5 = key code, r6 = selected VFO id
  .global ptt_glue
  .thumb_func
ptt_glue:
  mov r0, r5
  mov r1, r6
  mov r2, r4              @ D025: radio
  bl ptt_target
  mov r6, r0
  ldr ip, =0x383ed        @ TX on VFO r6 (skips the stock debug printf)
  bx ip
  .ltorg

@ ---- D003: Key Function menu (Radio Setting 5) with a 4th item, Side Key PTT ----
@ 0x1c518 (list fill set-up: ldr.w r8,=0x1fff9c60; add.w r8,#0xc; add.w sb,r8,#0xc)
  .global kfm_fill_glue
  .thumb_func
kfm_fill_glue:
  bl kfm_tables
  ldr r8, =0x2001BA80
  ldr sb, =0x2001BAA0
  ldr ip, =0x1c525
  bx ip
@ 0x1c5e0 in the key handler (add.w r7,r4,#0x18 = entry table; then cmp r0,#0)
  .global kfm_key_glue
  .thumb_func
kfm_key_glue:
  ldr r7, =0x2001BAA0
  cmp r0, #0
  ldr ip, =0x1c5e7
  bx ip
  .ltorg

@ ---- D006: side-key PTT not dropped by the key lock ----
@ 0x367a4 in the translator (stock: cbz r0,0x367d8 = locked -> lock tip, no function); r0 = lock check
@ result, sb = raw key event, r4 = msg
  .global lock_glue
  .thumb_func
lock_glue:
  cbz r0, 1f
  b side_glue             @ not locked: as before
1:
  ldr r1, [r4, #4]        @ radio
  mov r0, sb
  bl side_pass
  cbz r0, 2f
  b side_glue             @ side-key PTT event: handled even while locked
2:
  ldr ip, =0x367d9        @ stock lock path
  bx ip
@ 0x36906 in the key dispatcher (stock: cmp r0,#2; beq skip; ldrb r0,[r6,#0xc]; cmp r0,#8; beq skip),
@ r0 = Key Lock Mode (settings 0x22 & 3), r5 = raw key event, r6 = radio
  .global kd_glue
  .thumb_func
kd_glue:
  cmp r0, #2
  beq 1f
  ldrb r0, [r6, #0xc]
  cmp r0, #8
  beq 1f
3:
  ldr ip, =0x36911        @ call the translator
  bx ip
1:
  mov r0, r5
  mov r1, r6
  bl side_pass
  cmp r0, #0
  bne 3b
  ldr ip, =0x3691d        @ stock skip
  bx ip
  .ltorg

@ ---- D024: PTT Delay ----
@ 0x364c8 in the Mmi task loop (stock: movs r2,#0xa; add r1,sp,#0x10; ldr r0,[r6,#0x10]; bl xQueueReceive;
@ cmp r0,#1; bne.w 0x3626e (idle); b 0x35fde (message)); r4 = radio, r6 = task state
  .global pd_glue
  .thumb_func
pd_glue:
  movs r2, #0xa
  add r1, sp, #0x10
  ldr r0, [r6, #0x10]
  ldr ip, =0x115bf
  blx ip
  mov r1, r0
  add r0, sp, #0x10
  mov r2, r4
  bl pd_filter
  cbz r0, 1f
  ldr ip, =0x35fdf        @ handle the message in sp+0x10
  bx ip
1:
  ldr ip, =0x3626f        @ idle path, as after a queue timeout
  bx ip
  .ltorg

@ ---- D025: PTT handler common exit ----
@ 0x384a8 (stock: mov r0,r7; b 0x38360 = pop): r8 = handler ctx, r7 = return value
  .global ptt_exit_glue
  .thumb_func
ptt_exit_glue:
  mov r0, r8
  bl ptt_exit
  mov r0, r7
  ldr ip, =0x38361
  bx ip
  .ltorg

@ ---- D034: '#' display cycle 0x16c28 (r0 = ctx, r1 = arg) is ignored while the waterfall is shown ----
@ entered from 0x16c28 (b.w), replacing push {r2-r6,lr}; mov r4,r0
  .global hash_glue
  .thumb_func
hash_glue:
  push {r0, r1, r2, r3, ip, lr}
  bl hash_block
  mov ip, r0
  cmp ip, #0
  pop {r0, r1, r2, r3, ip, lr}
  bne 1f
  push {r2, r3, r4, r5, r6, lr}
  mov r4, r0
  ldr ip, =0x16c2d
  bx ip
@ D036: swallowed the way stock finishes (0x16d00): store the done callback (r1) at [0x1fff97d4+4] as
@ stock does on entry, call it (ctx, 0, 3, 0), return 1.  D034 returned without either, which left the
@ caller's pending callback/state stale and reset the radio.
1:
  push {r4, r5, r6, lr}
  mov r4, r0
  ldr r5, =0x1fff97d4
  str r1, [r5, #4]
  cbz r1, 2f
  mov r5, r1
  movs r3, #0
  movs r2, #3
  mov r1, r3
  mov r0, r4
  blx r5
2:
  movs r0, #1
  pop {r4, r5, r6, pc}
  .ltorg

@ ---- D044: GUI_CreateDialogBox entry (0x40c80: push.w {r3-r9,lr}) -> sk_tpl(tpl,n) may swap the template ----
  .global dlgc_glue
  .thumb_func
dlgc_glue:
  push {r1, r2, r3, lr}
  bl sk_tpl
  pop {r1, r2, r3, lr}
  push.w {r3, r4, r5, r6, r7, r8, r9, lr}
  ldr ip, =0x40c85
  bx ip
  .ltorg


#ifdef TEMPEST_LCARS_KEYPRESS
@ Stock PWM callback after it determines that a sample update is due.
@ A zero stored waveform length selects PCM. Other notes use the stock table.
.global lcars_pwm_glue
.thumb_func
lcars_pwm_glue:
  ldrh r0, [r4, #8]
  cbz r0, 1f
  ldrh r0, [r4, #2]
  ldr r2, =0x1fffb650
  ldr r3, =0xc75f
  bx r3
1:
  mov r0, r4
  bl lcars_pwm_sample
  ldr r0, =0xc77d
  bx r0
.ltorg
#endif
