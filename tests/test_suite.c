/*
  Automated verification suite for SuperDuperF4 safety shield and multi-stage kill engine.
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

#include <stdio.h>
#include <stdlib.h>
#include <windows.h>

#include "../include/safety.c"
#include "../include/killer.c"

static int g_failures = 0;

#define ASSERT_TRUE(cond, msg) do { \
  if (!(cond)) { \
    fprintf(stderr, "FAIL: %s (line %d)\n", (msg), __LINE__); \
    g_failures++; \
  } else { \
    printf("PASS: %s\n", (msg)); \
  } \
} while (0)

static DWORD FindPidByName(const wchar_t *targetExe) {
  HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snap == INVALID_HANDLE_VALUE) {
    return 0;
  }
  PROCESSENTRY32W pe;
  pe.dwSize = sizeof(pe);
  DWORD found = 0;
  if (Process32FirstW(snap, &pe)) {
    do {
      if (_wcsicmp(pe.szExeFile, targetExe) == 0) {
        found = pe.th32ProcessID;
        break;
      }
    } while (Process32NextW(snap, &pe));
  }
  CloseHandle(snap);
  return found;
}

static void TestSystemProtection(void) {
  ASSERT_TRUE(IsProcessNameProtected(L"explorer.exe", 1) == 1, "Protects explorer.exe");
  ASSERT_TRUE(IsProcessNameProtected(L"EXPLORER.EXE", 1) == 1, "Protects EXPLORER.EXE (case-insensitive)");
  ASSERT_TRUE(IsProcessNameProtected(L"csrss.exe", 1) == 1, "Protects csrss.exe");
  ASSERT_TRUE(IsProcessNameProtected(L"svchost.exe", 1) == 1, "Protects svchost.exe");
  ASSERT_TRUE(IsProcessNameProtected(L"dwm.exe", 1) == 1, "Protects dwm.exe");
  ASSERT_TRUE(IsProcessNameProtected(L"lsass.exe", 1) == 1, "Protects lsass.exe");
  ASSERT_TRUE(IsProcessNameProtected(L"winlogon.exe", 1) == 1, "Protects winlogon.exe");
  ASSERT_TRUE(IsProcessNameProtected(L"MsMpEng.exe", 1) == 1, "Protects MsMpEng.exe");
  ASSERT_TRUE(IsProcessNameProtected(L"ApplicationFrameHost.exe", 1) == 1, "Protects ApplicationFrameHost.exe");
  ASSERT_TRUE(IsProcessNameProtected(L"mygame.exe", 1) == 0, "Allows non-system mygame.exe");

  ASSERT_TRUE(IsProcessProtected(0, 1) == 1, "Protects PID 0 (Idle)");
  ASSERT_TRUE(IsProcessProtected(4, 1) == 1, "Protects PID 4 (System)");
  ASSERT_TRUE(IsProcessProtected(GetCurrentProcessId(), 1) == 1, "Protects self PID");

  DWORD explorerPid = FindPidByName(L"explorer.exe");
  if (explorerPid != 0) {
    ASSERT_TRUE(IsProcessProtected(explorerPid, 1) == 1, "Protects running explorer.exe PID");
  }

  HWND trayHwnd = FindWindowW(L"Shell_TrayWnd", NULL);
  if (trayHwnd != NULL) {
    ASSERT_TRUE(IsProtectedWindowClass(trayHwnd) == 1, "Protects Shell_TrayWnd window class");
    ASSERT_TRUE(KillWindowTarget(trayHwnd) == 0, "Refuses to kill Shell_TrayWnd");
  }
}

static void TestUserDenylist(void) {
  LoadDenylist(L" , obs64.exe ,  Discord.exe , , ");
  ASSERT_TRUE(IsInUserDenylist(L"OBS64.EXE") == 1, "Denylist matches trimmed obs64.exe");
  ASSERT_TRUE(IsInUserDenylist(L"discord.exe") == 1, "Denylist matches trimmed Discord.exe");
  ASSERT_TRUE(IsInUserDenylist(L"game.exe") == 0, "Denylist allows unlisted game.exe");

  LoadDenylist(L"notepad.exe");
  ASSERT_TRUE(IsInUserDenylist(L"obs64.exe") == 0, "Denylist reload clears old items");
  ASSERT_TRUE(IsInUserDenylist(L"notepad.exe") == 1, "Denylist reload loads new items");

  FreeDenylist();
  ASSERT_TRUE(IsInUserDenylist(L"notepad.exe") == 0, "FreeDenylist clears all items");
}

static void TestStubbornProcessTreeKill(void) {
  wchar_t infoPath[MAX_PATH];
  GetTempPathW(MAX_PATH, infoPath);
  wcsncat(infoPath, L"superduperf4_stubborn_info.txt", ARRAY_SIZE(infoPath) - wcslen(infoPath) - 1);
  DeleteFileW(infoPath);

  HANDLE hEvent = CreateEventW(NULL, TRUE, FALSE, L"Local\\SuperDuperF4_StubbornReady");
  ASSERT_TRUE(hEvent != NULL, "Created ready event");

  wchar_t exeDir[MAX_PATH];
  GetModuleFileNameW(NULL, exeDir, ARRAY_SIZE(exeDir));
  PathRemoveFileSpecW(exeDir);

  wchar_t cmdLine[MAX_PATH * 2 + 64];
  _snwprintf(cmdLine, ARRAY_SIZE(cmdLine) - 1, L"\"%s\\stubborn_app.exe\" \"%s\"", exeDir, infoPath);
  cmdLine[ARRAY_SIZE(cmdLine) - 1] = L'\0';

  STARTUPINFOW si;
  PROCESS_INFORMATION pi;
  ZeroMemory(&si, sizeof(si));
  ZeroMemory(&pi, sizeof(pi));
  si.cb = sizeof(si);

  BOOL started = CreateProcessW(NULL, cmdLine, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
  ASSERT_TRUE(started == TRUE, "Launched stubborn_app.exe");
  if (!started) {
    if (hEvent) CloseHandle(hEvent);
    return;
  }

  DWORD waitRes = WaitForSingleObject(hEvent, 5000);
  CloseHandle(hEvent);
  ASSERT_TRUE(waitRes == WAIT_OBJECT_0, "stubborn_app.exe signaled ready");

  DWORD parentPid = 0, childPid = 0;
  unsigned long long hwndVal = 0;
  FILE *f = _wfopen(infoPath, L"r");
  if (f != NULL) {
    fscanf(f, "%lu %lu %llu", &parentPid, &childPid, &hwndVal);
    fclose(f);
  }
  DeleteFileW(infoPath);

  HWND stubbornHwnd = (HWND)(ULONG_PTR)hwndVal;
  ASSERT_TRUE(parentPid == pi.dwProcessId && childPid != 0 && IsWindow(stubbornHwnd),
              "Captured stubborn parent PID, child PID, and HWND");

  // Verify normal WM_CLOSE (Alt+F4) fails to close stubborn_app.exe
  DWORD_PTR msgRes = 0;
  SendMessageTimeoutW(stubbornHwnd, WM_CLOSE, 0, 0, SMTO_ABORTIFHUNG, 300, &msgRes);
  Sleep(100);
  ASSERT_TRUE(IsProcessAlive(parentPid) && IsProcessAlive(childPid),
              "WM_CLOSE did NOT terminate stubborn_app.exe or its child");

  // Now unleash SuperDuperF4 KillWindowTarget (with KillProcessTree=1)
  g_killProcessTree = 1;
  g_protectSystemProcesses = 1;
  g_unclipCursor = 0;
  int killed = KillWindowTarget(stubbornHwnd);
  ASSERT_TRUE(killed == 1, "KillWindowTarget returned success");

  Sleep(150);
  ASSERT_TRUE(!IsProcessAlive(parentPid), "Stubborn parent process is dead");
  ASSERT_TRUE(!IsProcessAlive(childPid), "Stubborn child process is dead");

  // Cleanup just in case a test failed
  if (IsProcessAlive(parentPid)) {
    TerminateProcess(pi.hProcess, 1);
  }
  if (childPid != 0 && IsProcessAlive(childPid)) {
    HANDLE hc = OpenProcess(PROCESS_TERMINATE, FALSE, childPid);
    if (hc != NULL) {
      TerminateProcess(hc, 1);
      CloseHandle(hc);
    }
  }
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
}

int main(void) {
  printf("=== SuperDuperF4 Automated Test Suite ===\n");
  TestSystemProtection();
  TestUserDenylist();
  TestStubbornProcessTreeKill();

  if (g_failures == 0) {
    printf("\nALL TESTS PASSED.\n");
    return 0;
  }
  fprintf(stderr, "\n%d TEST(S) FAILED.\n", g_failures);
  return 1;
}
