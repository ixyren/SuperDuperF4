/*
  SuperDuperF4 - Modernized Force Process Killer
  Copyright (C) 2019  Stefan Sundin (Original SuperF4)
  Copyright (C) 2026  ixyren (SuperDuperF4)

  This program is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version.
*/

#ifndef SUPERDUPERF4_AUTOSTART_C
#define SUPERDUPERF4_AUTOSTART_C

#define AUTOSTART_TASK_NAME L"SuperDuperF4_Autostart"

static int RunSchtasks(const wchar_t *args, DWORD *outExitCode) {
  wchar_t sysDir[MAX_PATH] = L"";
  if (GetSystemDirectoryW(sysDir, ARRAY_SIZE(sysDir)) == 0) {
    return 0;
  }

  wchar_t cmdLine[MAX_PATH * 3];
  _snwprintf(cmdLine, ARRAY_SIZE(cmdLine) - 1, L"\"%s\\schtasks.exe\" %s", sysDir, args);
  cmdLine[ARRAY_SIZE(cmdLine) - 1] = L'\0';

  STARTUPINFOW si;
  PROCESS_INFORMATION pi;
  ZeroMemory(&si, sizeof(si));
  ZeroMemory(&pi, sizeof(pi));
  si.cb = sizeof(si);
  si.dwFlags = STARTF_USESHOWWINDOW;
  si.wShowWindow = SW_HIDE;

  if (!CreateProcessW(NULL, cmdLine, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
    return 0;
  }

  WaitForSingleObject(pi.hProcess, 5000);
  DWORD exitCode = 1;
  GetExitCodeProcess(pi.hProcess, &exitCode);
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);

  if (outExitCode != NULL) {
    *outExitCode = exitCode;
  }
  return 1;
}

static int HasElevatedAutostartTask(void) {
  DWORD exitCode = 1;
  if (RunSchtasks(L"/Query /TN \"" AUTOSTART_TASK_NAME L"\"", &exitCode)) {
    return (exitCode == 0);
  }
  return 0;
}

static int CheckAutostart(void) {
  if (HasElevatedAutostartTask()) {
    return 2;
  }

  HKEY key = NULL;
  if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) {
    return 0;
  }

  wchar_t value[MAX_PATH + 32] = L"";
  DWORD len = sizeof(value);
  LONG res = RegQueryValueExW(key, APP_NAME, NULL, NULL, (LPBYTE)value, &len);
  RegCloseKey(key);
  if (res != ERROR_SUCCESS) {
    return 0;
  }

  wchar_t path[MAX_PATH], compare[MAX_PATH + 32];
  GetModuleFileNameW(NULL, path, ARRAY_SIZE(path));
  _snwprintf(compare, ARRAY_SIZE(compare) - 1, L"\"%s\"", path);
  compare[ARRAY_SIZE(compare) - 1] = L'\0';

  if (wcsstr(value, compare) != value) {
    return 0;
  }
  if (wcsstr(value, L" -elevate") != NULL) {
    return 2;
  }
  return 1;
}

static void DeleteRegistryAutostart(void) {
  HKEY key = NULL;
  if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_SET_VALUE, &key) == ERROR_SUCCESS) {
    LONG err = RegDeleteValueW(key, APP_NAME);
    if (err != ERROR_SUCCESS && err != ERROR_FILE_NOT_FOUND) {
      Error(L"RegDeleteValueW('" APP_NAME L"')", L"SetAutostart()", (DWORD)err);
    }
    RegCloseKey(key);
  }
}

static void DeleteScheduledTaskAutostart(void) {
  DWORD exitCode = 0;
  RunSchtasks(L"/Delete /TN \"" AUTOSTART_TASK_NAME L"\" /F", &exitCode);
}

static void SetAutostart(int on, int elevate, int currentlyElevated) {
  if (!on) {
    DeleteScheduledTaskAutostart();
    DeleteRegistryAutostart();
    return;
  }

  wchar_t path[MAX_PATH];
  GetModuleFileNameW(NULL, path, ARRAY_SIZE(path));

  if (elevate && currentlyElevated) {
    wchar_t args[MAX_PATH * 2 + 128];
    _snwprintf(args, ARRAY_SIZE(args) - 1,
               L"/Create /SC ONLOGON /RL HIGHEST /TN \"" AUTOSTART_TASK_NAME L"\" /TR \"\\\"%s\\\"\" /F",
               path);
    args[ARRAY_SIZE(args) - 1] = L'\0';
    DWORD exitCode = 1;
    if (RunSchtasks(args, &exitCode) && exitCode == 0) {
      DeleteRegistryAutostart();
      return;
    }
  } else {
    DeleteScheduledTaskAutostart();
  }

  HKEY key = NULL;
  LONG error = RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, NULL, 0, KEY_SET_VALUE, NULL, &key, NULL);
  if (error != ERROR_SUCCESS) {
    Error(L"RegCreateKeyExW(HKEY_CURRENT_USER,'Software\\Microsoft\\Windows\\CurrentVersion\\Run')", L"Error opening the registry.", (DWORD)error);
    return;
  }

  wchar_t value[MAX_PATH + 32];
  _snwprintf(value, ARRAY_SIZE(value) - 1, L"\"%s\"%s", path, (elevate ? L" -elevate" : L""));
  value[ARRAY_SIZE(value) - 1] = L'\0';

  error = RegSetValueExW(key, APP_NAME, 0, REG_SZ, (const BYTE *)value, (DWORD)((wcslen(value) + 1) * sizeof(wchar_t)));
  RegCloseKey(key);
  if (error != ERROR_SUCCESS) {
    Error(L"RegSetValueExW('" APP_NAME L"')", L"SetAutostart()", (DWORD)error);
  }
}

#endif
