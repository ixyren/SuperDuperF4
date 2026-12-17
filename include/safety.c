/*
  SuperDuperF4 - Modernized Force Process Killer
  Copyright (C) 2019  Stefan Sundin (Original SuperF4)
  Copyright (C) 2026  ixyren (SuperDuperF4)

  This program is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version.
*/

#ifndef SUPERDUPERF4_SAFETY_C
#define SUPERDUPERF4_SAFETY_C

#include <tlhelp32.h>
#include <shlwapi.h>
#include <stdlib.h>
#include <wchar.h>
#include <wctype.h>

#ifndef ARRAY_SIZE
#define ARRAY_SIZE(x) (sizeof(x) / sizeof((x)[0]))
#endif

typedef BOOL (WINAPI *PFN_IsProcessCritical)(HANDLE, PBOOL);

static PFN_IsProcessCritical g_pfnIsProcessCritical = NULL;
static int g_safetyApiInitialized = 0;

struct Denylist {
  wchar_t *data;
  wchar_t **items;
  int length;
};

static struct Denylist g_processDenylist = { NULL, NULL, 0 };

static void InitSafetyAPIs(void) {
  if (g_safetyApiInitialized) {
    return;
  }
  HMODULE hKernel32 = GetModuleHandleW(L"kernel32.dll");
  if (hKernel32 != NULL) {
    g_pfnIsProcessCritical = (PFN_IsProcessCritical)(void *)GetProcAddress(hKernel32, "IsProcessCritical");
  }
  g_safetyApiInitialized = 1;
}

static void FreeDenylist(void) {
  free(g_processDenylist.data);
  free(g_processDenylist.items);
  g_processDenylist.data = NULL;
  g_processDenylist.items = NULL;
  g_processDenylist.length = 0;
}

static wchar_t *TrimWhitespaceInPlace(wchar_t *str) {
  if (str == NULL) {
    return NULL;
  }
  while (*str != L'\0' && iswspace(*str)) {
    str++;
  }
  size_t len = wcslen(str);
  while (len > 0 && iswspace(str[len - 1])) {
    str[--len] = L'\0';
  }
  return str;
}

static void LoadDenylist(const wchar_t *csv) {
  FreeDenylist();
  if (csv == NULL || csv[0] == L'\0') {
    return;
  }

  size_t len = wcslen(csv);
  g_processDenylist.data = (wchar_t *)malloc((len + 1) * sizeof(wchar_t));
  if (g_processDenylist.data == NULL) {
    return;
  }
  memcpy(g_processDenylist.data, csv, (len + 1) * sizeof(wchar_t));

  int allocCount = 0;
  wchar_t *pos = g_processDenylist.data;
  while (pos != NULL && *pos != L'\0') {
    wchar_t *item = pos;
    wchar_t *comma = wcschr(pos, L',');
    if (comma != NULL) {
      *comma = L'\0';
      pos = comma + 1;
    } else {
      pos = NULL;
    }

    item = TrimWhitespaceInPlace(item);
    if (item != NULL && item[0] != L'\0') {
      if (g_processDenylist.length == allocCount) {
        int newAlloc = allocCount + 16;
        wchar_t **newItems = (wchar_t **)realloc(g_processDenylist.items, (size_t)newAlloc * sizeof(wchar_t *));
        if (newItems == NULL) {
          break;
        }
        g_processDenylist.items = newItems;
        allocCount = newAlloc;
      }
      g_processDenylist.items[g_processDenylist.length++] = item;
    }
  }
}

static int IsInUserDenylist(const wchar_t *exeName) {
  if (exeName == NULL || exeName[0] == L'\0') {
    return 0;
  }
  for (int i = 0; i < g_processDenylist.length; i++) {
    if (_wcsicmp(exeName, g_processDenylist.items[i]) == 0) {
      return 1;
    }
  }
  return 0;
}

static int IsHardcodedSystemProcess(const wchar_t *exeName) {
  static const wchar_t *const kProtectedSystemProcesses[] = {
    L"System",
    L"Registry",
    L"Memory Compression",
    L"Idle",
    L"smss.exe",
    L"csrss.exe",
    L"wininit.exe",
    L"winlogon.exe",
    L"services.exe",
    L"lsass.exe",
    L"lsaiso.exe",
    L"svchost.exe",
    L"dwm.exe",
    L"explorer.exe",
    L"sihost.exe",
    L"fontdrvhost.exe",
    L"audiodg.exe",
    L"spoolsv.exe",
    L"taskhostw.exe",
    L"ShellExperienceHost.exe",
    L"StartMenuExperienceHost.exe",
    L"SearchHost.exe",
    L"SearchApp.exe",
    L"SearchIndexer.exe",
    L"TextInputHost.exe",
    L"ctfmon.exe",
    L"conhost.exe",
    L"dllhost.exe",
    L"RuntimeBroker.exe",
    L"SystemSettings.exe",
    L"SecurityHealthService.exe",
    L"SecurityHealthSystray.exe",
    L"MsMpEng.exe",
    L"NisSrv.exe",
    L"WmiPrvSE.exe",
    L"dasHost.exe",
    L"LogonUI.exe",
    L"LockApp.exe",
    L"Consent.exe",
    L"ApplicationFrameHost.exe",
    L"UserOOBEBroker.exe",
    L"AggregatorHost.exe"
  };

  if (exeName == NULL || exeName[0] == L'\0') {
    return 0;
  }
  for (size_t i = 0; i < ARRAY_SIZE(kProtectedSystemProcesses); i++) {
    if (_wcsicmp(exeName, kProtectedSystemProcesses[i]) == 0) {
      return 1;
    }
  }
  return 0;
}

static int IsProtectedWindowClass(HWND hwnd) {
  static const wchar_t *const kProtectedClasses[] = {
    L"Progman",
    L"WorkerW",
    L"Shell_TrayWnd",
    L"Shell_SecondaryTrayWnd",
    L"DV2ControlHost",
    L"Shell_InputSwitchTopLevelWindow"
  };

  if (hwnd == NULL || !IsWindow(hwnd)) {
    return 0;
  }
  wchar_t cls[128] = L"";
  if (GetClassNameW(hwnd, cls, ARRAY_SIZE(cls)) <= 0) {
    return 0;
  }
  for (size_t i = 0; i < ARRAY_SIZE(kProtectedClasses); i++) {
    if (_wcsicmp(cls, kProtectedClasses[i]) == 0) {
      return 1;
    }
  }
  return 0;
}

static int GetProcessExeNameFromSnapshot(DWORD pid, wchar_t *outName, size_t outNameLen) {
  if (outName == NULL || outNameLen == 0) {
    return 0;
  }
  outName[0] = L'\0';

  HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snap == INVALID_HANDLE_VALUE) {
    return 0;
  }

  PROCESSENTRY32W pe;
  pe.dwSize = sizeof(pe);
  int found = 0;
  if (Process32FirstW(snap, &pe)) {
    do {
      if (pe.th32ProcessID == pid) {
        wcsncpy(outName, pe.szExeFile, outNameLen - 1);
        outName[outNameLen - 1] = L'\0';
        found = 1;
        break;
      }
    } while (Process32NextW(snap, &pe));
  }
  CloseHandle(snap);
  return found;
}

static int GetProcessImageNameSafe(DWORD pid, wchar_t *outName, size_t outNameLen, wchar_t *outFullPath, size_t outFullPathLen) {
  if (outName != NULL && outNameLen > 0) {
    outName[0] = L'\0';
  }
  if (outFullPath != NULL && outFullPathLen > 0) {
    outFullPath[0] = L'\0';
  }

  wchar_t fullPath[MAX_PATH * 2] = L"";
  HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  if (hProc == NULL) {
    hProc = OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, pid);
  }

  if (hProc != NULL) {
    DWORD size = ARRAY_SIZE(fullPath);
    if (QueryFullProcessImageNameW(hProc, 0, fullPath, &size)) {
      if (outFullPath != NULL && outFullPathLen > 0) {
        wcsncpy(outFullPath, fullPath, outFullPathLen - 1);
        outFullPath[outFullPathLen - 1] = L'\0';
      }
      if (outName != NULL && outNameLen > 0) {
        const wchar_t *file = PathFindFileNameW(fullPath);
        wcsncpy(outName, file, outNameLen - 1);
        outName[outNameLen - 1] = L'\0';
      }
      CloseHandle(hProc);
      return 1;
    }
    CloseHandle(hProc);
  }

  if (outName != NULL && outNameLen > 0) {
    return GetProcessExeNameFromSnapshot(pid, outName, outNameLen);
  }
  return 0;
}

static int IsProcessNameProtected(const wchar_t *exeName, int protectSystemProcesses) {
  if (protectSystemProcesses && IsHardcodedSystemProcess(exeName)) {
    return 1;
  }
  if (IsInUserDenylist(exeName)) {
    return 1;
  }
  return 0;
}

static int IsProcessProtected(DWORD pid, int protectSystemProcesses) {
  InitSafetyAPIs();

  // Never kill Idle, System, or SuperDuperF4 itself
  if (pid == 0 || pid == 4 || pid == GetCurrentProcessId()) {
    return 1;
  }

  // Always protect Session 0 services and core OS processes
  DWORD sessionId = 0;
  if (ProcessIdToSessionId(pid, &sessionId) && sessionId == 0) {
    return 1;
  }

  // Always protect processes marked critical by Windows (killing causes BSOD)
  if (g_pfnIsProcessCritical != NULL) {
    HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (hProc != NULL) {
      BOOL isCritical = FALSE;
      BOOL ok = g_pfnIsProcessCritical(hProc, &isCritical);
      CloseHandle(hProc);
      if (ok && isCritical) {
        return 1;
      }
    }
  }

  wchar_t exeName[MAX_PATH] = L"";
  if (GetProcessImageNameSafe(pid, exeName, ARRAY_SIZE(exeName), NULL, 0)) {
    if (IsProcessNameProtected(exeName, protectSystemProcesses)) {
      return 1;
    }
  }

  return 0;
}

#endif
