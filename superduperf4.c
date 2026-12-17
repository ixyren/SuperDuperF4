/*
  SuperDuperF4 - Modernized Force Process Killer
  Copyright (C) 2019  Stefan Sundin (Original SuperF4)
  Copyright (C) 2026  ixyren (SuperDuperF4)

  This program is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version.
*/

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#ifndef _WIN32_IE
#define _WIN32_IE 0x0600
#endif

#include <stdio.h>
#include <stdlib.h>
#include <windows.h>
#include <shlwapi.h>
#include <psapi.h>

#ifndef MOD_NOREPEAT
#define MOD_NOREPEAT 0x4000
#endif

#ifndef WM_DPICHANGED
#define WM_DPICHANGED 0x02E0
#endif

#include "localization/strings.h"

// Messages & IDs
#define WM_TRAY                    (WM_USER + 1)
#define WM_KILL_FOREGROUND         (WM_APP + 20)
#define WM_KILL_HWND               (WM_APP + 21)

#define SWM_TOGGLE                 (WM_APP + 1)
#define SWM_ELEVATE                (WM_APP + 2)
#define SWM_AUTOSTART_ON           (WM_APP + 3)
#define SWM_AUTOSTART_OFF          (WM_APP + 4)
#define SWM_AUTOSTART_ELEVATE_ON   (WM_APP + 5)
#define SWM_AUTOSTART_ELEVATE_OFF  (WM_APP + 6)
#define SWM_TIMERCHECK_ON          (WM_APP + 7)
#define SWM_TIMERCHECK_OFF         (WM_APP + 8)
#define SWM_SETTINGS               (WM_APP + 9)
#define SWM_WEBSITE                (WM_APP + 10)
#define SWM_XKILL                  (WM_APP + 11)
#define SWM_EXIT                   (WM_APP + 12)
#define CHECKTIMER                 (WM_APP + 13)
#define UNHOOK_MOUSE_TIMER         (WM_APP + 14)
#define SWM_KILLTREE_ON            (WM_APP + 15)
#define SWM_KILLTREE_OFF           (WM_APP + 16)
#define SWM_ORIGINAL_AUTHOR        (WM_APP + 17)
#define SWM_DONATE_ORIGINAL        (WM_APP + 18)

#define HOTKEY_KILL_ID             1

#define ARRAY_SIZE(x) (sizeof(x) / sizeof((x)[0]))
#define ENABLED() (keyhook != NULL)
#define CHECKINTERVAL 50
#define KILL_COOLDOWN_MS 400

// Globals
HINSTANCE g_hinst = NULL;
HWND g_hwnd = NULL;
HANDLE g_singleInstanceMutex = NULL;
UINT WM_TASKBARCREATED = 0;
UINT WM_UPDATESETTINGS = 0;
wchar_t inipath[MAX_PATH] = L"";

HHOOK keyhook = NULL;
HHOOK mousehook = NULL;
int ctrl = 0;
int alt = 0;
int win = 0;
int superkill = 0;
ULONGLONG g_lastKillTick = 0;
int vista = 1;
int elevated = 0;
int g_hotkeyRegistered = 0;

LRESULT CALLBACK WindowProc(HWND, UINT, WPARAM, LPARAM);
static int HookKeyboard(void);
static int UnhookKeyboard(void);
static int HookMouse(void);
static int UnhookMouse(void);
static int DisableMouse(void);

#include "include/error.c"
#include "include/safety.c"
#include "include/killer.c"
#include "include/autostart.c"
#include "include/tray.c"

static void LoadSettings(void) {
  wchar_t txt[2048] = L"";

  // Reload ProcessDenylist
  GetPrivateProfileStringW(L"General", L"ProcessDenylist", L"explorer.exe", txt, ARRAY_SIZE(txt), inipath);
  LoadDenylist(txt);

  // KillProcessTree (default 1)
  GetPrivateProfileStringW(L"General", L"KillProcessTree", L"1", txt, ARRAY_SIZE(txt), inipath);
  g_killProcessTree = _wtoi(txt) ? 1 : 0;

  // ProtectSystemProcesses (default 1)
  GetPrivateProfileStringW(L"General", L"ProtectSystemProcesses", L"1", txt, ARRAY_SIZE(txt), inipath);
  g_protectSystemProcesses = _wtoi(txt) ? 1 : 0;

  // UnclipCursor (default 1)
  GetPrivateProfileStringW(L"General", L"UnclipCursor", L"1", txt, ARRAY_SIZE(txt), inipath);
  g_unclipCursor = _wtoi(txt) ? 1 : 0;

  // TimerCheck (default 1 in SuperDuperF4 for modern games/anti-hook compatibility)
  if (g_hwnd != NULL) {
    KillTimer(g_hwnd, CHECKTIMER);
    GetPrivateProfileStringW(L"General", L"TimerCheck", L"1", txt, ARRAY_SIZE(txt), inipath);
    if (_wtoi(txt) && ENABLED()) {
      SetTimer(g_hwnd, CHECKTIMER, CHECKINTERVAL, NULL);
    }
  }
}

static void TriggerForegroundKill(void) {
  ULONGLONG now = GetTickCount64();
  if (now - g_lastKillTick < KILL_COOLDOWN_MS) {
    return;
  }
  HWND fg = GetForegroundWindow();
  if (fg == NULL || fg == g_hwnd) {
    return;
  }
  g_lastKillTick = now;
  KillWindowTarget(fg);
}

static void TriggerHwndKill(HWND hwnd) {
  ULONGLONG now = GetTickCount64();
  if (now - g_lastKillTick < KILL_COOLDOWN_MS) {
    return;
  }
  if (hwnd == NULL || hwnd == g_hwnd) {
    return;
  }
  g_lastKillTick = now;
  KillWindowTarget(hwnd);
}

static int IsCurrentProcessElevated(void) {
  HANDLE token = NULL;
  TOKEN_ELEVATION elevation;
  DWORD len = 0;
  int result = 0;
  if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
    if (GetTokenInformation(token, TokenElevation, &elevation, sizeof(elevation), &len)) {
      result = elevation.TokenIsElevated ? 1 : 0;
    }
    CloseHandle(token);
  }
  return result;
}

static int RequestElevation(const wchar_t *extraArgs) {
  wchar_t path[MAX_PATH];
  GetModuleFileNameW(NULL, path, ARRAY_SIZE(path));
  int ret = (int)(INT_PTR)ShellExecuteW(NULL, L"runas", path, extraArgs, NULL, SW_SHOWNORMAL);
  return (ret > 32);
}

static void ClosePreviousInstanceIfRequested(int waitMs) {
  HWND prev = FindWindowW(APP_CLASS_NAME, NULL);
  if (prev != NULL && prev != g_hwnd) {
    PostMessageW(prev, WM_COMMAND, MAKEWPARAM(SWM_EXIT, 0), 0);
    for (int elapsed = 0; elapsed < waitMs; elapsed += 50) {
      if (FindWindowW(APP_CLASS_NAME, NULL) == NULL) {
        break;
      }
      Sleep(50);
    }
  }
}

LRESULT CALLBACK LowLevelKeyboardProc(int nCode, WPARAM wParam, LPARAM lParam) {
  if (nCode == HC_ACTION) {
    DWORD vkey = ((PKBDLLHOOKSTRUCT)lParam)->vkCode;

    if (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN) {
      if (vkey == VK_LCONTROL || vkey == VK_RCONTROL) {
        ctrl = 1;
      } else if (vkey == VK_LMENU || vkey == VK_RMENU) {
        alt = 1;
      } else if (vkey == VK_LWIN || vkey == VK_RWIN) {
        win = 1;
      } else if (vkey == VK_F4) {
        int ctrlDown = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
        int altDown = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
        int winDown = ((GetAsyncKeyState(VK_LWIN) & 0x8000) != 0) || ((GetAsyncKeyState(VK_RWIN) & 0x8000) != 0);

        if (ctrlDown && altDown) {
          ctrl = 1;
          alt = 1;
          // Dispatch asynchronously so low-level hook returns in <1ms and Windows never drops it
          PostMessageW(g_hwnd, WM_KILL_FOREGROUND, 0, 0);
          return 1;
        }
        // Preserve Ctrl+Win+F4 (Windows Virtual Desktop close shortcut)
        if (!ctrlDown && winDown) {
          win = 1;
          PostMessageW(g_hwnd, WM_COMMAND, MAKEWPARAM(SWM_XKILL, 0), 0);
          return 1;
        }
      } else if (vkey == VK_ESCAPE && mousehook != NULL) {
        PostMessageW(g_hwnd, WM_TIMER, UNHOOK_MOUSE_TIMER, 0);
        UnhookMouse();
        return 1;
      }
    } else if (wParam == WM_KEYUP || wParam == WM_SYSKEYUP) {
      if (vkey == VK_LCONTROL || vkey == VK_RCONTROL) {
        ctrl = ((GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0);
      } else if (vkey == VK_LMENU || vkey == VK_RMENU) {
        alt = ((GetAsyncKeyState(VK_MENU) & 0x8000) != 0);
      } else if (vkey == VK_LWIN || vkey == VK_RWIN) {
        win = ((GetAsyncKeyState(VK_LWIN) & 0x8000) != 0) || ((GetAsyncKeyState(VK_RWIN) & 0x8000) != 0);
      }
    }
  }

  return CallNextHookEx(NULL, nCode, wParam, lParam);
}

LRESULT CALLBACK LowLevelMouseProc(int nCode, WPARAM wParam, LPARAM lParam) {
  if (nCode == HC_ACTION) {
    if (wParam == WM_LBUTTONDOWN && superkill) {
      POINT pt = ((PMSLLHOOKSTRUCT)lParam)->pt;
      ShowWindow(g_hwnd, SW_HIDE);

      HWND hwnd = WindowFromPoint(pt);
      if (hwnd != NULL) {
        HWND root = GetAncestor(hwnd, GA_ROOT);
        if (root != NULL) {
          hwnd = root;
        }
        PostMessageW(g_hwnd, WM_KILL_HWND, (WPARAM)hwnd, 0);
      }
      UnhookMouse();
      return 1;
    } else if (wParam == WM_RBUTTONDOWN) {
      DisableMouse();
      return 1;
    } else if (wParam == WM_RBUTTONUP) {
      UnhookMouse();
      return 1;
    }
  }

  return CallNextHookEx(NULL, nCode, wParam, lParam);
}

static int HookMouse(void) {
  if (mousehook != NULL) {
    return 1;
  }

  mousehook = SetWindowsHookExW(WH_MOUSE_LL, LowLevelMouseProc, g_hinst, 0);
  if (mousehook == NULL) {
#ifdef DEBUG
    Error(L"SetWindowsHookExW(WH_MOUSE_LL)", L"HookMouse()", GetLastError());
#endif
    return 1;
  }

  int left = GetSystemMetrics(SM_XVIRTUALSCREEN);
  int top = GetSystemMetrics(SM_YVIRTUALSCREEN);
  int width = GetSystemMetrics(SM_CXVIRTUALSCREEN);
  int height = GetSystemMetrics(SM_CYVIRTUALSCREEN);
  MoveWindow(g_hwnd, left, top, width, height, FALSE);
  ShowWindowAsync(g_hwnd, SW_SHOWNA);

  superkill = 1;
  return 0;
}

static int DisableMouse(void) {
  superkill = 0;
  if (g_hwnd != NULL) {
    ShowWindow(g_hwnd, SW_HIDE);
  }
  return 0;
}

static int UnhookMouse(void) {
  if (mousehook == NULL) {
    return 1;
  }
  DisableMouse();
  if (g_hwnd != NULL) {
    SetTimer(g_hwnd, UNHOOK_MOUSE_TIMER, 100, NULL);
  }
  return 0;
}

static int HookKeyboard(void) {
  if (keyhook != NULL) {
    return 1;
  }

  keyhook = SetWindowsHookExW(WH_KEYBOARD_LL, LowLevelKeyboardProc, g_hinst, 0);
  if (keyhook == NULL) {
    Error(L"SetWindowsHookExW(WH_KEYBOARD_LL)", L"Could not hook keyboard. Another program might be interfering.", GetLastError());
    return 1;
  }

  if (g_hwnd != NULL && !g_hotkeyRegistered) {
    if (RegisterHotKey(g_hwnd, HOTKEY_KILL_ID, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, VK_F4)) {
      g_hotkeyRegistered = 1;
    }
  }

  UpdateTray();
  return 0;
}

static int UnhookKeyboard(void) {
  if (g_hotkeyRegistered && g_hwnd != NULL) {
    UnregisterHotKey(g_hwnd, HOTKEY_KILL_ID);
    g_hotkeyRegistered = 0;
  }

  if (keyhook == NULL) {
    return 1;
  }

  if (UnhookWindowsHookEx(keyhook) == 0) {
#ifdef DEBUG
    Error(L"UnhookWindowsHookEx(keyhook)", L"Could not unhook keyboard. Try restarting " APP_NAME L".", GetLastError());
#else
    if (showerror) {
      MessageBoxW(NULL, l10n.unhook_error, APP_NAME, MB_ICONINFORMATION | MB_OK | MB_TOPMOST | MB_SETFOREGROUND);
    }
#endif
  }

  UnhookMouse();
  keyhook = NULL;
  UpdateTray();
  return 0;
}

static void ToggleState(void) {
  if (ENABLED()) {
    UnhookKeyboard();
    KillTimer(g_hwnd, CHECKTIMER);
  } else {
    HookKeyboard();
    SendMessageW(g_hwnd, WM_UPDATESETTINGS, 0, 0);
  }
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  if (msg == WM_TRAY) {
    if (lParam == WM_LBUTTONDOWN || lParam == WM_LBUTTONDBLCLK) {
      ToggleState();
    } else if (lParam == WM_MBUTTONDOWN) {
      if (GetAsyncKeyState(VK_SHIFT) & 0x8000) {
        ShellExecuteW(NULL, L"open", inipath, NULL, NULL, SW_SHOWNORMAL);
      } else {
        HookMouse();
      }
    } else if (lParam == WM_RBUTTONUP) {
      ShowContextMenu(hwnd);
    }
  } else if (msg == WM_KILL_FOREGROUND) {
    TriggerForegroundKill();
  } else if (msg == WM_KILL_HWND) {
    TriggerHwndKill((HWND)wParam);
  } else if (msg == WM_HOTKEY) {
    if (wParam == HOTKEY_KILL_ID && ENABLED()) {
      TriggerForegroundKill();
    }
  } else if (msg == WM_UPDATESETTINGS) {
    LoadSettings();
  } else if (msg == WM_DPICHANGED) {
    LoadTrayIcons();
    UpdateTray();
  } else if (WM_TASKBARCREATED != 0 && msg == WM_TASKBARCREATED) {
    tray_added = 0;
    UpdateTray();
  } else if (msg == WM_COMMAND) {
    int wmId = LOWORD(wParam);
    if (wmId == SWM_TOGGLE) {
      ToggleState();
    } else if (wmId == SWM_ELEVATE) {
      if (RequestElevation(L"-replace")) {
        DestroyWindow(hwnd);
      }
    } else if (wmId == SWM_AUTOSTART_ON) {
      SetAutostart(1, 0, elevated);
    } else if (wmId == SWM_AUTOSTART_OFF) {
      SetAutostart(0, 0, elevated);
    } else if (wmId == SWM_AUTOSTART_ELEVATE_ON) {
      SetAutostart(1, 1, elevated);
    } else if (wmId == SWM_AUTOSTART_ELEVATE_OFF) {
      SetAutostart(1, 0, elevated);
    } else if (wmId == SWM_TIMERCHECK_ON) {
      WritePrivateProfileStringW(L"General", L"TimerCheck", L"1", inipath);
      SendMessageW(g_hwnd, WM_UPDATESETTINGS, 0, 0);
    } else if (wmId == SWM_TIMERCHECK_OFF) {
      WritePrivateProfileStringW(L"General", L"TimerCheck", L"0", inipath);
      SendMessageW(g_hwnd, WM_UPDATESETTINGS, 0, 0);
    } else if (wmId == SWM_KILLTREE_ON) {
      WritePrivateProfileStringW(L"General", L"KillProcessTree", L"1", inipath);
      SendMessageW(g_hwnd, WM_UPDATESETTINGS, 0, 0);
    } else if (wmId == SWM_KILLTREE_OFF) {
      WritePrivateProfileStringW(L"General", L"KillProcessTree", L"0", inipath);
      SendMessageW(g_hwnd, WM_UPDATESETTINGS, 0, 0);
    } else if (wmId == SWM_SETTINGS) {
      ShellExecuteW(NULL, L"open", inipath, NULL, NULL, SW_SHOWNORMAL);
    } else if (wmId == SWM_WEBSITE) {
      OpenUrl(APP_URL);
    } else if (wmId == SWM_ORIGINAL_AUTHOR) {
      OpenUrl(ORIGINAL_AUTHOR_URL);
    } else if (wmId == SWM_DONATE_ORIGINAL) {
      OpenUrl(ORIGINAL_DONATE_URL);
    } else if (wmId == SWM_XKILL) {
      HookMouse();
    } else if (wmId == SWM_EXIT) {
      DestroyWindow(hwnd);
    }
  } else if (msg == WM_TIMER) {
    if (wParam == CHECKTIMER && ENABLED()) {
      if ((GetAsyncKeyState(VK_CONTROL) & 0x8000) &&
          (GetAsyncKeyState(VK_MENU) & 0x8000) &&
          (GetAsyncKeyState(VK_F4) & 0x8000)) {
        TriggerForegroundKill();
      }
    } else if (wParam == UNHOOK_MOUSE_TIMER) {
      KillTimer(g_hwnd, UNHOOK_MOUSE_TIMER);
      if (mousehook != NULL) {
        UnhookWindowsHookEx(mousehook);
        mousehook = NULL;
      }
    }
  } else if (msg == WM_LBUTTONDOWN || msg == WM_MBUTTONDOWN || msg == WM_RBUTTONDOWN) {
    ShowWindow(hwnd, SW_HIDE);
    UnhookMouse();
  } else if (msg == WM_DESTROY) {
    showerror = 0;
    KillTimer(g_hwnd, CHECKTIMER);
    KillTimer(g_hwnd, UNHOOK_MOUSE_TIMER);
    if (mousehook != NULL) {
      UnhookWindowsHookEx(mousehook);
      mousehook = NULL;
    }
    UnhookKeyboard();
    RemoveTray();
    FreeDenylist();
    PostQuitMessage(0);
  }

  return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrevInstance, LPSTR szCmdLine, int iCmdShow) {
  g_hinst = hInst;

  // Build INI path next to executable
  GetModuleFileNameW(NULL, inipath, ARRAY_SIZE(inipath));
  PathRemoveFileSpecW(inipath);
  wcsncat(inipath, L"\\" APP_NAME L".ini", ARRAY_SIZE(inipath) - wcslen(inipath) - 1);

  // Parse wide command line arguments safely
  int argc = 0;
  LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
  int elevate = 0;
  int replace = 0;
  if (argv != NULL) {
    for (int i = 1; i < argc; i++) {
      if (_wcsicmp(argv[i], L"-elevate") == 0 || _wcsicmp(argv[i], L"-e") == 0) {
        elevate = 1;
      } else if (_wcsicmp(argv[i], L"-replace") == 0) {
        replace = 1;
      }
    }
    LocalFree(argv);
  }

  elevated = IsCurrentProcessElevated();
  WM_UPDATESETTINGS = RegisterWindowMessageW(L"UpdateSettings");

  if (!elevated) {
    wchar_t txt[16] = L"0";
    GetPrivateProfileStringW(L"Advanced", L"AlwaysElevate", L"0", txt, ARRAY_SIZE(txt), inipath);
    if (_wtoi(txt)) {
      elevate = 1;
    }
    if (elevate) {
      if (RequestElevation(L"-replace")) {
        return 0;
      }
    }
  }

  if (replace) {
    ClosePreviousInstanceIfRequested(2000);
  }

  // Enforce single running instance
  g_singleInstanceMutex = CreateMutexW(NULL, TRUE, L"Local\\SuperDuperF4_SingleInstance_Mutex");
  if (g_singleInstanceMutex != NULL && GetLastError() == ERROR_ALREADY_EXISTS) {
    CloseHandle(g_singleInstanceMutex);
    return 0;
  }

  InitKillerAPIs();
  LoadSettings();

  WNDCLASSEXW wnd;
  ZeroMemory(&wnd, sizeof(wnd));
  wnd.cbSize = sizeof(WNDCLASSEXW);
  wnd.lpfnWndProc = WindowProc;
  wnd.hInstance = hInst;
  wnd.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
  wnd.lpszClassName = APP_CLASS_NAME;
  wnd.hIcon = (HICON)LoadImageW(hInst, L"app_icon", IMAGE_ICON, 0, 0, LR_DEFAULTCOLOR | LR_DEFAULTSIZE);
  wnd.hCursor = (HCURSOR)LoadImageW(hInst, L"kill", IMAGE_CURSOR, 0, 0, LR_DEFAULTCOLOR);
  RegisterClassExW(&wnd);

  g_hwnd = CreateWindowExW(
      WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED,
      APP_CLASS_NAME, APP_NAME, WS_POPUP,
      0, 0, 0, 0, NULL, NULL, hInst, NULL);
  if (g_hwnd == NULL) {
    Error(L"CreateWindowExW()", L"Failed to create hidden message window.", GetLastError());
    if (g_singleInstanceMutex != NULL) {
      CloseHandle(g_singleInstanceMutex);
    }
    return 1;
  }
  SetLayeredWindowAttributes(g_hwnd, 0, 1, LWA_ALPHA);

  if (InitTray() != 0) {
    DestroyWindow(g_hwnd);
    if (g_singleInstanceMutex != NULL) {
      CloseHandle(g_singleInstanceMutex);
    }
    return 1;
  }

  HookKeyboard();
  LoadSettings();

  MSG msg;
  while (GetMessageW(&msg, NULL, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }

  if (g_singleInstanceMutex != NULL) {
    CloseHandle(g_singleInstanceMutex);
  }
  return (int)msg.wParam;
}
