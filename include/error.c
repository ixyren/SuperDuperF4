/*
  SuperDuperF4 - Modernized Force Process Killer
  Copyright (C) 2019  Stefan Sundin (Original SuperF4)
  Copyright (C) 2026  ixyren (SuperDuperF4)

  This program is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version.
*/

#ifndef SUPERDUPERF4_ERROR_C
#define SUPERDUPERF4_ERROR_C

#include <stdio.h>
#include <wchar.h>

int showerror = 1;

#if defined(DEBUG) || defined(ERROR_WRITETOFILE)

#include <shlobj.h>
static wchar_t log_filename[MAX_PATH] = L"";

static FILE *OpenLog(const wchar_t *mode) {
  if (log_filename[0] == L'\0') {
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_DESKTOP, NULL, SHGFP_TYPE_CURRENT, log_filename))) {
      wcsncat(log_filename, L"\\" APP_NAME L"-log.txt", ARRAY_SIZE(log_filename) - wcslen(log_filename) - 1);
    } else {
      wcsncpy(log_filename, APP_NAME L"-log.txt", ARRAY_SIZE(log_filename) - 1);
    }
  }
  FILE *f = _wfopen(log_filename, mode);
  if (f == NULL) {
    return stdout;
  }
  return f;
}

static void CloseLog(FILE *f) {
  if (f != NULL && f != stdout) {
    fclose(f);
  }
}

#endif

static LRESULT CALLBACK ErrorMsgProc(INT nCode, WPARAM wParam, LPARAM lParam) {
  if (nCode == HCBT_ACTIVATE) {
    SetDlgItemTextW((HWND)wParam, IDYES, L"Copy error");
    SetDlgItemTextW((HWND)wParam, IDNO, L"OK");
  }
  return 0;
}

static void _Error(const wchar_t *func, const wchar_t *info, DWORD errorcode, const wchar_t *file, int line) {
  if (!showerror) {
    return;
  }

  wchar_t msg[1024];
  wchar_t *errormsg = NULL;
  DWORD length = FormatMessageW(
      FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
      NULL, errorcode, 0, (LPWSTR)&errormsg, 0, NULL);

  if (length >= 2 && errormsg != NULL) {
    while (length > 0 && (errormsg[length - 1] == L'\n' || errormsg[length - 1] == L'\r')) {
      errormsg[--length] = L'\0';
    }
  }

  _snwprintf(msg, ARRAY_SIZE(msg) - 1,
             L"%s failed in file %s, line %d.\nError: %s (%lu)\n\n%s",
             func, file, line,
             (errormsg != NULL ? errormsg : L"Unknown error"),
             (unsigned long)errorcode, info);
  msg[ARRAY_SIZE(msg) - 1] = L'\0';

  if (errormsg != NULL) {
    LocalFree(errormsg);
  }

#ifdef ERROR_WRITETOFILE
  FILE *f = OpenLog(L"ab");
  if (f != NULL) {
    fputws(msg, f);
    fputws(L"\n\n", f);
    CloseLog(f);
  }
#else
  HHOOK hhk = SetWindowsHookExW(WH_CBT, &ErrorMsgProc, 0, GetCurrentThreadId());
  int response = MessageBoxW(NULL, msg, APP_NAME L" Error", MB_ICONERROR | MB_YESNO | MB_DEFBUTTON2);
  if (hhk != NULL) {
    UnhookWindowsHookEx(hhk);
  }
  if (response == IDYES) {
    size_t size = (wcslen(msg) + 1) * sizeof(wchar_t);
    HGLOBAL data = GlobalAlloc(GMEM_MOVEABLE, size);
    if (data != NULL) {
      void *ptr = GlobalLock(data);
      if (ptr != NULL) {
        memcpy(ptr, msg, size);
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
#endif
}

#define Error(a, b, c) _Error((a), (b), (c), _CRT_WIDE(__FILE__), __LINE__)

#ifdef ERROR_WRITETOFILE
#define DBG(fmt, ...) do { \
  FILE *_f = OpenLog(L"ab"); \
  if (_f != NULL) { \
    fwprintf(_f, fmt, ##__VA_ARGS__); \
    fputws(L"\n\n", _f); \
    CloseLog(_f); \
  } \
} while (0)
#else
#define DBG(fmt, ...) do { \
  wchar_t _txt[1024]; \
  _snwprintf(_txt, ARRAY_SIZE(_txt) - 1, fmt, ##__VA_ARGS__); \
  _txt[ARRAY_SIZE(_txt) - 1] = L'\0'; \
  MessageBoxW(NULL, _txt, APP_NAME L" Debug", MB_ICONINFORMATION | MB_OK); \
} while (0)
#endif

#endif
