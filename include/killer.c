/*
  SuperDuperF4 - Modernized Force Process Killer
  Copyright (C) 2019  Stefan Sundin (Original SuperF4)
  Copyright (C) 2026  ixyren (SuperDuperF4)

  This program is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version.
*/

#ifndef SUPERDUPERF4_KILLER_C
#define SUPERDUPERF4_KILLER_C

#include <tlhelp32.h>
#include <wchar.h>

#ifndef PROCESS_SUSPEND_RESUME
#define PROCESS_SUSPEND_RESUME 0x0800
#endif

typedef LONG NTSTATUS_SDF4;
typedef NTSTATUS_SDF4 (NTAPI *PFN_NtTerminateProcess)(HANDLE ProcessHandle, NTSTATUS_SDF4 ExitStatus);
typedef NTSTATUS_SDF4 (NTAPI *PFN_NtSuspendProcess)(HANDLE ProcessHandle);
typedef HWND (WINAPI *PFN_HungWindowFromGhostWindow)(HWND hwndGhost);
typedef BOOL (WINAPI *PFN_EndTask)(HWND hWnd, BOOL fShutDown, BOOL fForce);

static PFN_NtTerminateProcess g_pfnNtTerminateProcess = NULL;
static PFN_NtSuspendProcess g_pfnNtSuspendProcess = NULL;
static PFN_HungWindowFromGhostWindow g_pfnHungWindowFromGhostWindow = NULL;
static PFN_EndTask g_pfnEndTask = NULL;
static int g_killerApiInitialized = 0;

// Configurable options (updated by LoadSettings)
static int g_killProcessTree = 1;
static int g_protectSystemProcesses = 1;
static int g_unclipCursor = 1;

static void InitKillerAPIs(void) {
  InitSafetyAPIs();
  if (g_killerApiInitialized) {
    return;
  }
  HMODULE hNtdll = GetModuleHandleW(L"ntdll.dll");
  if (hNtdll != NULL) {
    g_pfnNtTerminateProcess = (PFN_NtTerminateProcess)(void *)GetProcAddress(hNtdll, "NtTerminateProcess");
    g_pfnNtSuspendProcess = (PFN_NtSuspendProcess)(void *)GetProcAddress(hNtdll, "NtSuspendProcess");
  }
  HMODULE hUser32 = GetModuleHandleW(L"user32.dll");
  if (hUser32 != NULL) {
    g_pfnHungWindowFromGhostWindow = (PFN_HungWindowFromGhostWindow)(void *)GetProcAddress(hUser32, "HungWindowFromGhostWindow");
    g_pfnEndTask = (PFN_EndTask)(void *)GetProcAddress(hUser32, "EndTask");
  }
  g_killerApiInitialized = 1;
}

static int IsProcessAlive(DWORD pid) {
  if (pid == 0 || pid == 4) {
    return 1;
  }
  HANDLE hProc = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  if (hProc == NULL) {
    hProc = OpenProcess(SYNCHRONIZE, FALSE, pid);
  }
  if (hProc == NULL) {
    DWORD err = GetLastError();
    if (err == ERROR_INVALID_PARAMETER) {
      return 0; // Process no longer exists
    }
    return 1; // Still exists or protected
  }

  DWORD waitRes = WaitForSingleObject(hProc, 0);
  int alive = (waitRes == WAIT_TIMEOUT);
  if (alive) {
    DWORD exitCode = 0;
    if (GetExitCodeProcess(hProc, &exitCode) && exitCode != STILL_ACTIVE) {
      alive = 0;
    }
  }
  CloseHandle(hProc);
  return alive;
}

static int WaitForProcessExit(DWORD pid, DWORD timeoutMs) {
  HANDLE hProc = OpenProcess(SYNCHRONIZE, FALSE, pid);
  if (hProc == NULL) {
    return !IsProcessAlive(pid);
  }
  DWORD waitRes = WaitForSingleObject(hProc, timeoutMs);
  CloseHandle(hProc);
  return (waitRes == WAIT_OBJECT_0);
}

static int EnableDebugPrivilege(HANDLE *outToken) {
  *outToken = NULL;
  HANDLE hToken = NULL;
  if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &hToken)) {
    return 0;
  }

  TOKEN_PRIVILEGES tkp;
  if (!LookupPrivilegeValueW(NULL, SE_DEBUG_NAME, &tkp.Privileges[0].Luid)) {
    CloseHandle(hToken);
    return 0;
  }
  tkp.PrivilegeCount = 1;
  tkp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;

  if (!AdjustTokenPrivileges(hToken, FALSE, &tkp, 0, NULL, NULL) || GetLastError() != ERROR_SUCCESS) {
    CloseHandle(hToken);
    return 0;
  }

  *outToken = hToken;
  return 1;
}

static void DisableDebugPrivilege(HANDLE hToken) {
  if (hToken == NULL) {
    return;
  }
  TOKEN_PRIVILEGES tkp;
  if (LookupPrivilegeValueW(NULL, SE_DEBUG_NAME, &tkp.Privileges[0].Luid)) {
    tkp.PrivilegeCount = 1;
    tkp.Privileges[0].Attributes = 0;
    AdjustTokenPrivileges(hToken, FALSE, &tkp, 0, NULL, NULL);
  }
  CloseHandle(hToken);
}

struct UwpSearchCtx {
  DWORD hostPid;
  DWORD coreWindowPid;
  HWND coreWindowHwnd;
  DWORD fallbackPid;
  HWND fallbackHwnd;
};

static BOOL CALLBACK FindHostedUwpChildProc(HWND child, LPARAM lParam) {
  struct UwpSearchCtx *ctx = (struct UwpSearchCtx *)lParam;
  DWORD childPid = 0;
  GetWindowThreadProcessId(child, &childPid);
  if (childPid != 0 && childPid != ctx->hostPid) {
    wchar_t cls[128] = L"";
    GetClassNameW(child, cls, ARRAY_SIZE(cls));
    if (_wcsicmp(cls, L"Windows.UI.Core.CoreWindow") == 0) {
      ctx->coreWindowPid = childPid;
      ctx->coreWindowHwnd = child;
      return FALSE;
    }
    if (ctx->fallbackPid == 0) {
      ctx->fallbackPid = childPid;
      ctx->fallbackHwnd = child;
    }
  }
  return TRUE;
}

static int ResolveRealTarget(HWND hwnd, DWORD *outPid, HWND *outRealHwnd) {
  InitKillerAPIs();
  *outPid = 0;
  *outRealHwnd = NULL;

  if (hwnd == NULL || !IsWindow(hwnd)) {
    return 0;
  }

  HWND root = GetAncestor(hwnd, GA_ROOT);
  if (root != NULL) {
    hwnd = root;
  }

  // Unwrap Windows DWM "Ghost" hung window to the actual frozen window
  if (g_pfnHungWindowFromGhostWindow != NULL) {
    HWND realHung = g_pfnHungWindowFromGhostWindow(hwnd);
    if (realHung != NULL && IsWindow(realHung)) {
      HWND realRoot = GetAncestor(realHung, GA_ROOT);
      hwnd = (realRoot != NULL) ? realRoot : realHung;
    }
  }

  if (IsProtectedWindowClass(hwnd)) {
    return 0;
  }

  DWORD pid = 0;
  GetWindowThreadProcessId(hwnd, &pid);
  if (pid == 0) {
    return 0;
  }

  // Unwrap UWP / Microsoft Store / Xbox Game Pass ApplicationFrameHost.exe
  wchar_t exeName[MAX_PATH] = L"";
  if (GetProcessImageNameSafe(pid, exeName, ARRAY_SIZE(exeName), NULL, 0) &&
      _wcsicmp(exeName, L"ApplicationFrameHost.exe") == 0) {
    struct UwpSearchCtx ctx = { pid, 0, NULL, 0, NULL };
    EnumChildWindows(hwnd, FindHostedUwpChildProc, (LPARAM)&ctx);
    if (ctx.coreWindowPid != 0) {
      pid = ctx.coreWindowPid;
      hwnd = ctx.coreWindowHwnd;
    } else if (ctx.fallbackPid != 0) {
      pid = ctx.fallbackPid;
      hwnd = ctx.fallbackHwnd;
    } else {
      return 0; // Never kill empty ApplicationFrameHost shell container
    }
  }

  *outPid = pid;
  *outRealHwnd = hwnd;
  return 1;
}

static int GetProcessCreationTimeSafe(DWORD pid, FILETIME *outCreateTime) {
  HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  if (hProc == NULL) {
    return 0;
  }
  FILETIME ftExit, ftKernel, ftUser;
  BOOL ok = GetProcessTimes(hProc, outCreateTime, &ftExit, &ftKernel, &ftUser);
  CloseHandle(hProc);
  return ok ? 1 : 0;
}

struct ProcNode {
  DWORD pid;
  DWORD ppid;
  FILETIME createTime;
  int hasTime;
};

#define MAX_TREE_PROCS 256

static int CollectDescendantPids(DWORD rootPid, DWORD *outPids, int maxPids) {
  if (outPids == NULL || maxPids <= 0) {
    return 0;
  }

  FILETIME rootCreateTime;
  int hasRootTime = GetProcessCreationTimeSafe(rootPid, &rootCreateTime);

  HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snap == INVALID_HANDLE_VALUE) {
    return 0;
  }

  struct ProcNode *nodes = (struct ProcNode *)malloc(sizeof(struct ProcNode) * 1024);
  if (nodes == NULL) {
    CloseHandle(snap);
    return 0;
  }
  int nodeCount = 0;

  PROCESSENTRY32W pe;
  pe.dwSize = sizeof(pe);
  if (Process32FirstW(snap, &pe)) {
    do {
      if (nodeCount >= 1024) {
        break;
      }
      nodes[nodeCount].pid = pe.th32ProcessID;
      nodes[nodeCount].ppid = pe.th32ParentProcessID;
      nodes[nodeCount].hasTime = GetProcessCreationTimeSafe(pe.th32ProcessID, &nodes[nodeCount].createTime);
      nodeCount++;
    } while (Process32NextW(snap, &pe));
  }
  CloseHandle(snap);

  // BFS from rootPid, verifying child creation time >= parent creation time to defeat PID reuse
  DWORD bfsPids[MAX_TREE_PROCS];
  FILETIME bfsTimes[MAX_TREE_PROCS];
  int bfsHasTime[MAX_TREE_PROCS];
  int bfsCount = 0;

  bfsPids[0] = rootPid;
  bfsTimes[0] = rootCreateTime;
  bfsHasTime[0] = hasRootTime;
  bfsCount = 1;

  for (int q = 0; q < bfsCount; q++) {
    DWORD parentPid = bfsPids[q];
    for (int i = 0; i < nodeCount; i++) {
      if (nodes[i].ppid != parentPid || nodes[i].pid == rootPid || nodes[i].pid == 0 || nodes[i].pid == 4) {
        continue;
      }
      if (bfsHasTime[q] && nodes[i].hasTime && CompareFileTime(&nodes[i].createTime, &bfsTimes[q]) < 0) {
        continue; // Parent PID was recycled; not an actual descendant
      }
      int seen = 0;
      for (int k = 0; k < bfsCount; k++) {
        if (bfsPids[k] == nodes[i].pid) {
          seen = 1;
          break;
        }
      }
      if (!seen && bfsCount < MAX_TREE_PROCS) {
        bfsPids[bfsCount] = nodes[i].pid;
        bfsTimes[bfsCount] = nodes[i].createTime;
        bfsHasTime[bfsCount] = nodes[i].hasTime;
        bfsCount++;
      }
    }
  }

  free(nodes);

  // Emit descendants in reverse BFS order (deepest children first, excluding rootPid at index 0)
  int outCount = 0;
  for (int idx = bfsCount - 1; idx >= 1 && outCount < maxPids; idx--) {
    outPids[outCount++] = bfsPids[idx];
  }
  return outCount;
}

static void TerminateAllThreadsOfPid(DWORD pid) {
  HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
  if (snap == INVALID_HANDLE_VALUE) {
    return;
  }
  THREADENTRY32 te;
  te.dwSize = sizeof(te);
  if (Thread32First(snap, &te)) {
    do {
      if (te.th32OwnerProcessID == pid) {
        HANDLE hThread = OpenThread(THREAD_TERMINATE, FALSE, te.th32ThreadID);
        if (hThread != NULL) {
          TerminateThread(hThread, 1);
          CloseHandle(hThread);
        }
      }
    } while (Thread32Next(snap, &te));
  }
  CloseHandle(snap);
}

static int ForceKillWithTaskkill(DWORD pid) {
  wchar_t sysDir[MAX_PATH] = L"";
  if (GetSystemDirectoryW(sysDir, ARRAY_SIZE(sysDir)) == 0) {
    return 0;
  }
  wchar_t cmdLine[MAX_PATH + 64];
  _snwprintf(cmdLine, ARRAY_SIZE(cmdLine) - 1, L"\"%s\\taskkill.exe\" /F /T /PID %lu", sysDir, (unsigned long)pid);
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
  WaitForSingleObject(pi.hProcess, 2500);
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return WaitForProcessExit(pid, 250);
}

static int ForceKillSinglePid(DWORD pid, HWND targetHwnd) {
  InitKillerAPIs();

  if (IsProcessProtected(pid, g_protectSystemProcesses)) {
    return 0;
  }

  if (!IsProcessAlive(pid)) {
    return 1;
  }

  // Stage 1: Standard Win32 TerminateProcess
  HANDLE hProc = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pid);
  if (hProc != NULL) {
    TerminateProcess(hProc, 1);
    DWORD w = WaitForSingleObject(hProc, 250);
    CloseHandle(hProc);
    if (w == WAIT_OBJECT_0 || !IsProcessAlive(pid)) {
      return 1;
    }
  }

  // Stage 2: Native NtTerminateProcess
  if (g_pfnNtTerminateProcess != NULL) {
    hProc = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pid);
    if (hProc != NULL) {
      g_pfnNtTerminateProcess(hProc, 1);
      DWORD w = WaitForSingleObject(hProc, 250);
      CloseHandle(hProc);
      if (w == WAIT_OBJECT_0 || !IsProcessAlive(pid)) {
        return 1;
      }
    }
  }

  // Stage 3: Job Object Containment & TerminateJobObject
  HANDLE hJob = CreateJobObjectW(NULL, NULL);
  if (hJob != NULL) {
    hProc = OpenProcess(PROCESS_SET_QUOTA | PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pid);
    if (hProc != NULL) {
      if (AssignProcessToJobObject(hJob, hProc)) {
        TerminateJobObject(hJob, 1);
        WaitForSingleObject(hProc, 250);
      }
      CloseHandle(hProc);
    }
    CloseHandle(hJob);
    if (!IsProcessAlive(pid)) {
      return 1;
    }
  }

  // Stage 4: Forceful Window Teardown via user32 EndTask (notifies DWM/CSRSS)
  if (targetHwnd != NULL && IsWindow(targetHwnd) && g_pfnEndTask != NULL) {
    g_pfnEndTask(targetHwnd, FALSE, TRUE);
    if (WaitForProcessExit(pid, 250)) {
      return 1;
    }
  }

  // Stage 5: Freeze process + Terminate every thread + NtTerminateProcess retry
  hProc = OpenProcess(PROCESS_SUSPEND_RESUME | PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pid);
  if (hProc != NULL) {
    if (g_pfnNtSuspendProcess != NULL) {
      g_pfnNtSuspendProcess(hProc);
    }
    TerminateAllThreadsOfPid(pid);
    if (g_pfnNtTerminateProcess != NULL) {
      g_pfnNtTerminateProcess(hProc, 1);
    } else {
      TerminateProcess(hProc, 1);
    }
    DWORD w = WaitForSingleObject(hProc, 250);
    CloseHandle(hProc);
    if (w == WAIT_OBJECT_0 || !IsProcessAlive(pid)) {
      return 1;
    }
  } else {
    TerminateAllThreadsOfPid(pid);
    if (WaitForProcessExit(pid, 250)) {
      return 1;
    }
  }

  // Stage 6: Hidden taskkill /F /T /PID fallback
  if (ForceKillWithTaskkill(pid)) {
    return 1;
  }

  return !IsProcessAlive(pid);
}

static int KillPidWithTree(DWORD rootPid, HWND targetHwnd) {
  InitKillerAPIs();

  if (IsProcessProtected(rootPid, g_protectSystemProcesses)) {
    return 0;
  }

  HANDLE hDebugToken = NULL;
  EnableDebugPrivilege(&hDebugToken);

  if (g_killProcessTree) {
    DWORD childPids[MAX_TREE_PROCS];
    int childCount = CollectDescendantPids(rootPid, childPids, MAX_TREE_PROCS);
    for (int i = 0; i < childCount; i++) {
      if (!IsProcessProtected(childPids[i], g_protectSystemProcesses)) {
        ForceKillSinglePid(childPids[i], NULL);
      }
    }
  }

  int result = ForceKillSinglePid(rootPid, targetHwnd);

  DisableDebugPrivilege(hDebugToken);

  if (g_unclipCursor) {
    ClipCursor(NULL);
  }

  return result;
}

static int KillWindowTarget(HWND hwnd) {
  DWORD targetPid = 0;
  HWND realHwnd = NULL;
  if (!ResolveRealTarget(hwnd, &targetPid, &realHwnd)) {
    return 0;
  }
  return KillPidWithTree(targetPid, realHwnd);
}

#endif
