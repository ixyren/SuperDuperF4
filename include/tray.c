/*
  SuperDuperF4 - Modernized Force Process Killer
  Copyright (C) 2019  Stefan Sundin (Original SuperF4)
  Copyright (C) 2026  ixyren (SuperDuperF4)

  This program is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version.
*/

#ifndef SUPERDUPERF4_TRAY_C
#define SUPERDUPERF4_TRAY_C

#include <shellapi.h>

static NOTIFYICONDATAW tray;
static HICON icon[2] = { NULL, NULL };
static int tray_added = 0;

static void FreeTrayIcons(void) {
  for (int i = 0; i < 2; i++) {
    if (icon[i] != NULL) {
      DestroyIcon(icon[i]);
      icon[i] = NULL;
    }
  }
}

static int LoadTrayIcons(void) {
  FreeTrayIcons();
  int cx = GetSystemMetrics(SM_CXSMICON);
  int cy = GetSystemMetrics(SM_CYSMICON);
  if (cx <= 0) cx = 16;
  if (cy <= 0) cy = 16;

  icon[0] = (HICON)LoadImageW(g_hinst, L"tray_disabled", IMAGE_ICON, cx, cy, LR_DEFAULTCOLOR);
  icon[1] = (HICON)LoadImageW(g_hinst, L"tray_enabled", IMAGE_ICON, cx, cy, LR_DEFAULTCOLOR);
  if (icon[0] == NULL || icon[1] == NULL) {
    Error(L"LoadImageW('tray_*')", L"Could not load tray icons.", GetLastError());
    return 1;
  }
  return 0;
}

static int InitTray(void) {
  if (LoadTrayIcons() != 0) {
    return 1;
  }

  ZeroMemory(&tray, sizeof(tray));
  tray.cbSize = sizeof(NOTIFYICONDATAW);
  tray.uID = 0;
  tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
  tray.hWnd = g_hwnd;
  tray.uCallbackMessage = WM_TRAY;

  WM_TASKBARCREATED = RegisterWindowMessageW(L"TaskbarCreated");
  return 0;
}

static int UpdateTray(void) {
  const wchar_t *tip = (ENABLED() && elevated) ? l10n.tray_elevated : (ENABLED() ? l10n.tray_enabled : l10n.tray_disabled);
  wcsncpy(tray.szTip, tip, ARRAY_SIZE(tray.szTip) - 1);
  tray.szTip[ARRAY_SIZE(tray.szTip) - 1] = L'\0';
  tray.hIcon = icon[ENABLED() ? 1 : 0];

  if (Shell_NotifyIconW((tray_added ? NIM_MODIFY : NIM_ADD), &tray)) {
    tray_added = 1;
  }
  return 0;
}

static int RemoveTray(void) {
  if (tray_added) {
    if (Shell_NotifyIconW(NIM_DELETE, &tray) == FALSE) {
      Error(L"Shell_NotifyIconW(NIM_DELETE)", L"Failed to remove tray icon.", GetLastError());
    }
    tray_added = 0;
  }
  FreeTrayIcons();
  return 0;
}

static void ShowContextMenu(HWND hwnd) {
  POINT pt;
  GetCursorPos(&pt);
  HMENU menu = CreatePopupMenu();
  if (menu == NULL) {
    return;
  }

  int autostart = CheckAutostart();
  wchar_t txt[16];
  GetPrivateProfileStringW(L"General", L"TimerCheck", L"1", txt, ARRAY_SIZE(txt), inipath);
  int timercheck = _wtoi(txt);
  GetPrivateProfileStringW(L"General", L"KillProcessTree", L"1", txt, ARRAY_SIZE(txt), inipath);
  int killtree = _wtoi(txt);

  InsertMenuW(menu, (UINT)-1, MF_BYPOSITION, SWM_TOGGLE, (ENABLED() ? l10n.menu.disable : l10n.menu.enable));
  InsertMenuW(menu, (UINT)-1, MF_BYPOSITION | ((elevated || !vista) ? (MF_DISABLED | MF_GRAYED) : 0), SWM_ELEVATE, (elevated ? l10n.menu.elevated : l10n.menu.elevate));

  HMENU menu_options = CreatePopupMenu();
  InsertMenuW(menu_options, (UINT)-1, MF_BYPOSITION | (autostart ? MF_CHECKED : 0), (autostart ? SWM_AUTOSTART_OFF : SWM_AUTOSTART_ON), l10n.menu.autostart);
  InsertMenuW(menu_options, (UINT)-1, MF_BYPOSITION | (autostart == 2 ? MF_CHECKED : 0) | (!vista ? (MF_DISABLED | MF_GRAYED) : 0), (autostart == 2 ? SWM_AUTOSTART_ELEVATE_OFF : SWM_AUTOSTART_ELEVATE_ON), l10n.menu.autostart_elevate);
  InsertMenuW(menu_options, (UINT)-1, MF_BYPOSITION | MF_SEPARATOR, 0, NULL);
  InsertMenuW(menu_options, (UINT)-1, MF_BYPOSITION | (timercheck ? MF_CHECKED : 0), (timercheck ? SWM_TIMERCHECK_OFF : SWM_TIMERCHECK_ON), l10n.menu.timercheck);
  InsertMenuW(menu_options, (UINT)-1, MF_BYPOSITION | (killtree ? MF_CHECKED : 0), (killtree ? SWM_KILLTREE_OFF : SWM_KILLTREE_ON), l10n.menu.kill_tree);
  InsertMenuW(menu_options, (UINT)-1, MF_BYPOSITION, SWM_SETTINGS, l10n.menu.open_ini);
  InsertMenuW(menu_options, (UINT)-1, MF_BYPOSITION | MF_SEPARATOR, 0, NULL);
  InsertMenuW(menu_options, (UINT)-1, MF_BYPOSITION, SWM_WEBSITE, l10n.menu.website);
  InsertMenuW(menu_options, (UINT)-1, MF_BYPOSITION, SWM_ORIGINAL_AUTHOR, l10n.menu.original_author);
  InsertMenuW(menu_options, (UINT)-1, MF_BYPOSITION, SWM_DONATE_ORIGINAL, l10n.menu.donate_original);
  InsertMenuW(menu_options, (UINT)-1, MF_BYPOSITION | MF_DISABLED | MF_GRAYED, 0, l10n.menu.version);
  InsertMenuW(menu, (UINT)-1, MF_BYPOSITION | MF_POPUP, (UINT_PTR)menu_options, l10n.menu.options);

  InsertMenuW(menu, (UINT)-1, MF_BYPOSITION | MF_SEPARATOR, 0, NULL);
  InsertMenuW(menu, (UINT)-1, MF_BYPOSITION, SWM_XKILL, l10n.menu.xkill);

  InsertMenuW(menu, (UINT)-1, MF_BYPOSITION | MF_SEPARATOR, 0, NULL);
  InsertMenuW(menu, (UINT)-1, MF_BYPOSITION, SWM_EXIT, l10n.menu.exit);

  SetForegroundWindow(hwnd);
  TrackPopupMenu(menu, TPM_BOTTOMALIGN | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL);
  PostMessageW(hwnd, WM_NULL, 0, 0);
  DestroyMenu(menu);
}

static int OpenUrl(const wchar_t *url) {
  int ret = (int)(INT_PTR)ShellExecuteW(NULL, L"open", url, NULL, NULL, SW_SHOWDEFAULT);
  if (ret <= 32 && MessageBoxW(NULL, L"Failed to open browser. Copy URL to clipboard?", APP_NAME, MB_ICONWARNING | MB_YESNO) == IDYES) {
    size_t size = (wcslen(url) + 1) * sizeof(wchar_t);
    HGLOBAL data = GlobalAlloc(GMEM_MOVEABLE, size);
    if (data != NULL) {
      void *ptr = GlobalLock(data);
      if (ptr != NULL) {
        memcpy(ptr, url, size);
        GlobalUnlock(data);
        if (OpenClipboard(NULL)) {
          EmptyClipboard();
          if (SetClipboardData(CF_UNICODETEXT, data) == NULL) {
            GlobalFree(data);
          }
          CloseClipboard();
        } else {
          GlobalFree(data);
        }
      } else {
        GlobalFree(data);
      }
    }
  }
  return ret;
}

#endif
