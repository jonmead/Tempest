/* SPDX-License-Identifier: GPL-3.0-or-later
   Copyright (C) 2026 Tempitor. Part of Tempest, see LICENSE and NOTICE at the repository root. */
PROVIDE(bk_write = 0x96bd);
PROVIDE(bk_read = 0x9717);
PROVIDE(GUI_SetColor = 0x42ba7);
PROVIDE(GUI_SetFont = 0x42be1);
PROVIDE(GUI_SetTextMode = 0x42cd5);
PROVIDE(GUI_FillRect = 0x41ae9);
PROVIDE(GUI_DispStrRect = 0x411c9);
PROVIDE(WM_Invalidate = 0x498c1);
PROVIDE(WM_InvalAll = 0x498c7);
PROVIDE(WM_GetDlgItem = 0x493cd);
PROVIDE(ALLOC_LockH = 0x406f1);
PROVIDE(ALLOC_UnlockH = 0x4079d);
PROVIDE(WM_CreateChild = 0x48f99);
PROVIDE(WM_DefaultProc = 0x49109);
PROVIDE(WM_DeleteWin = 0x4a15d);
PROVIDE(WM_GetClient = 0x4939f);
PROVIDE(WM_SendMsg = 0x49c4b);
PROVIDE(GUI_CreateDialogBox = 0x40c81);
PROVIDE(WM_GetDesktop = 0x493b5);
PROVIDE(HDR_AddItem = 0x44ad1);
PROVIDE(HDR_SetFont = 0x44f59);
PROVIDE(HDR_SetTextColor = 0x45111);
PROVIDE(LB_SetSel = 0x479f9);
PROVIDE(GUI_EndDialog = 0x41a01);
PROVIDE(EE_READ = 0xf2a5);
PROVIDE(EE_WRITE = 0xf219);
PROVIDE(bk_setfreq = 0x9fdb);
PROVIDE(GUI_CharWidth = 0x41d11);
PROVIDE(GUI_NextChar = 0x43011);
PROVIDE(STOCK_TEXT_DRAW = 0x4138d);
PROVIDE(WIN_SetBkColor = 0x44f0f);
PROVIDE(TEXT_SetColor = 0x48757);
PROVIDE(PANEL_FILL = 0x19149);
PROVIDE(PANEL_BG = 0x1925d);
PROVIDE(LB_SetSpacing = 0x4791b);
PROVIDE(LB_SetFont = 0x478e5);
PROVIDE(LB_Insert = 0x47949);
PROVIDE(GUI_Exec = 0x41a25);
PROVIDE(GO_HOME = 0x14fd9);
PROVIDE(TH_SETCOLOR = 0x55009);
PROVIDE(TH_SETBK = 0x54f51);
PROVIDE(TH_C2I = 0x45729);
PROVIDE(STOCK_LISTVIEW_PAINT = 0x52b39);
PROVIDE(STOCK_STATUS_CB = 0x1beab);
PROVIDE(STOCK_BUTTON_PAINT = 0x52a25);
PROVIDE(STOCK_TEXT_PAINT = 0x53e09);
PROVIDE(STOCK_BITMAP24 = 0x4e1c9);
PROVIDE(stock_shutdown_open = 0x1af37);
PROVIDE(stock_shutdown_close = 0x1afdb);
MEMORY { CAVE (rx) : ORIGIN = 0x73364, LENGTH = DEFINED(skin_cave_size) ? skin_cave_size : 0x8c00 }
SECTIONS {
  .text : { *(.text.start) *(.text*) *(.rodata*) } > CAVE
  .data : { *(.data*) *(.bss*) *(COMMON) } > CAVE
  /DISCARD/ : { *(.ARM.*) *(.comment) }
}
