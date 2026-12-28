#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Tempitor. Part of Tempest, see LICENSE and NOTICE at the repository root.
# Compile scope.c + glue.S into scope_cave.bin and scope_cave.sym with clang and ld.lld.
# Pass an output directory to keep separate firmware builds isolated.
set -e
cd "$(dirname "$0")"
OUT=${1:-.}
mkdir -p "$OUT"
T=$(mktemp -d "${TMPDIR:-/tmp}/tempest-cave.XXXXXX")
trap 'rm -rf -- "$T"' EXIT
trap 'exit 1' HUP INT TERM
F="--target=armv7em-none-eabi -mcpu=cortex-m4 -mthumb -mfloat-abi=soft -Os -ffreestanding -fno-builtin -nostdlib -Wall -Wno-unused-function -fno-common -fno-jump-tables"
CUSTOM=
LINK_FLAGS=
if [ "${TEMPEST_CUSTOM_THEME:-}" = 1 ] || [ -n "${TEMPEST_CUSTOM_FONT:-}" ] || [ "${TEMPEST_DMR_CAPTURE:-}" = 1 ]; then
  CUSTOM=-DTEMPEST_CUSTOM_THEME
  # Leave room for all font banks. LLVM 22's Thumb allocator needs sibling
  # calls disabled for the size-optimized GUI wrappers.
  F="$F -Oz -fno-optimize-sibling-calls -fjump-tables"
  LINK_FLAGS="--defsym=skin_cave_size=0xa4bc"
fi
if [ -n "${TEMPEST_CUSTOM_FONT:-}" ]; then CUSTOM="$CUSTOM -DTEMPEST_FONT_BANK"; fi
if [ -n "${TEMPEST_LCARS_KEYPRESS:-}" ]; then CUSTOM="$CUSTOM -DTEMPEST_LCARS_KEYPRESS"; fi
if [ "${TEMPEST_DMR_CAPTURE:-}" = 1 ]; then CUSTOM="$CUSTOM -DTEMPEST_DMR_CAPTURE"; fi
if [ "${TEMPEST_USB_CONTROL:-}" = 1 ]; then CUSTOM="$CUSTOM -DTEMPEST_USB_CONTROL"; fi
if [ "${TEMPEST_MDC_DOS:-}" = 1 ]; then CUSTOM="$CUSTOM -DTEMPEST_MDC_DOS"; fi
case "${TEMPEST_CUSTOM_FONT:-}" in
  native-digits) CUSTOM="$CUSTOM -DTEMPEST_NATIVE_DIGITS" ;;
  antonio:*) CUSTOM="$CUSTOM -DTEMPEST_NATIVE_DIGITS -DTEMPEST_TYPEFACE -DTEMPEST_ANTONIO" ;;
  tahoma:*)
    CUSTOM="$CUSTOM -DTEMPEST_NATIVE_DIGITS -DTEMPEST_TAHOMA"
    # This build packs its bitmap atlas after the code and boot logo.
    LINK_FLAGS="--defsym=skin_cave_size=0xab3c" ;;
  verdana:*) CUSTOM="$CUSTOM -DTEMPEST_NATIVE_DIGITS -DTEMPEST_TYPEFACE" ;;
  micro-grotesk:*) CUSTOM="$CUSTOM -DTEMPEST_NATIVE_DIGITS -DTEMPEST_TYPEFACE -DTEMPEST_MICRO_GROTESK" ;;
esac
clang $F $CUSTOM -c scope.c -o "$T/scope.o"
clang --target=armv7em-none-eabi -mcpu=cortex-m4 -mthumb $CUSTOM -c glue.S -o "$T/glue.o"
ld.lld $LINK_FLAGS -T link.ld "$T/glue.o" "$T/scope.o" -o "$T/scope_cave.elf"
llvm-objcopy -O binary "$T/scope_cave.elf" "$OUT/scope_cave.bin"
llvm-nm "$T/scope_cave.elf" | awk '$2=="T"||$2=="t"||$2=="R"||$2=="D"{print $3, $1}' | grep -v '^\$' > "$T/all.sym"
grep -E '^(CFG|st_init|CUSTOM_PALETTES|PALETTE_IDS|preview_palette_count|bg_hook|bs_module|fill_hook|kf_fill_glue|kf_open_glue|kf_sel_glue|rs_tables|rs_fill_glue|rs_key_glue|sk_map|dlg_hook|hf_hook|key_glue|key_hook|mon_dtmf_glue|mon_poll_glue|mon_tone_glue|popup_hook|scope_tick|usb_control|scope_tick_even|tick_glue|side_glue|ptt_glue|side_ptt|ptt_target|pp_module|kfm_fill_glue|kfm_key_glue|lock_glue|kd_glue|side_pass|bs_list_cb|bs_hdr_cb|tpl3_create|wf_key|wf_push|th_pal|th_map|th_setcolor|th_setbk|TH_API|th_module|pd_glue|pd_filter|pd_module|kfm_tables|ptt_exit_glue|hash_glue|hash_block|ptt_exit|fm_post|tone_tick|tone_label|tag_update|bw_tick|bw_label|vfo_name|dlgc_glue|sk_tpl|sk_module|custom_font_glue|custom_typeface_face|custom_typeface_glue|custom_systick_glue|custom_status_cb|custom_listview_paint|custom_status_button|custom_status_text|custom_vfo_name_draw|custom_status_bitmap24|panel_paint|custom_card_paint_glue|battery_percent_glue|custom_header_resize|custom_radio_indicator_glue|scan_flush_lcd|custom_scan_interval|custom_scan_interval_glue|custom_scan_tone|custom_scan_hold_glue|custom_scan_pa9|custom_scan_status|custom_scan_status_glue|scan_menu_key_glue|lcars_shutdown_open|lcars_shutdown_close|custom_systick|custom_font_bitmap|draw_meter|th_apply|bs_cb|tempest_boot_init|mdc_rx_start|mdc_rx_power|mdc_poll_glue|mdc_irq_glue|mdc_dtmf_status|mdc_bk_read_glue|mdc_bk_write_glue|lcars_boot_selected|lcars_main_menu|lcars_status_tick|lcars_tx_denied_open|lcars_toast_cb|lcars_keypress|lcars_pwm_start|lcars_pwm_glue) ' "$T/all.sym" > "$OUT/scope_cave.sym"
cat "$OUT/scope_cave.sym"
ls -l "$OUT/scope_cave.bin"
