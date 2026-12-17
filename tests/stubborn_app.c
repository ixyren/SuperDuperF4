/*
  Dummy stubborn target application for SuperDuperF4 automated tests.
  - Spawns a persistent child process (--child).
  - Creates a Win32 window that explicitly ignores WM_CLOSE / SC_CLOSE (Alt+F4).
*/

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <stdio.h>
#include <stdlib.h>
#include <windows.h>

static LRESULT CALLBACK StubbornWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  if (msg == WM_CLOSE || msg == WM_QUERYENDSESSION) {
    // Deliberately refuse normal close requests (simulates frozen/stubborn game or app)
    return 0;
  }
  if (msg == WM_SYSCOMMAND && (wParam & 0xFFF0) == SC_CLOSE) {
    return 0;
  }
  if (msg == WM_DESTROY) {
    PostQuitMessage(0);
    return 0;
  }
  return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR cmdLine, int showCmd) {
  int argc = 0;
  LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);

  if (argc >= 2 && wcscmp(argv[1], L"--child") == 0) {
    LocalFree(argv);
    while (1) {
      Sleep(1000);
    }
    return 0;
  }

  const wchar_t *infoPath = (argc >= 2) ? argv[1] : L"stubborn_info.txt";

  // Spawn child process
  wchar_t selfPath[MAX_PATH];
  GetModuleFileNameW(NULL, selfPath, MAX_PATH);
  wchar_t childCmd[MAX_PATH + 32];
  _snwprintf(childCmd, (sizeof(childCmd) / sizeof(childCmd[0])) - 1, L"\"%s\" --child", selfPath);
  childCmd[(sizeof(childCmd) / sizeof(childCmd[0])) - 1] = L'\0';

  STARTUPINFOW si;
  PROCESS_INFORMATION pi;
  ZeroMemory(&si, sizeof(si));
  ZeroMemory(&pi, sizeof(pi));
  si.cb = sizeof(si);
  DWORD childPid = 0;
  if (CreateProcessW(NULL, childCmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
    childPid = pi.dwProcessId;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
  }

  WNDCLASSEXW wc;
  ZeroMemory(&wc, sizeof(wc));
  wc.cbSize = sizeof(wc);
  wc.lpfnWndProc = StubbornWndProc;
  wc.hInstance = hInst;
  wc.lpszClassName = L"SuperDuperF4_StubbornTestWnd";
  RegisterClassExW(&wc);

  HWND hwnd = CreateWindowExW(
      WS_EX_TOOLWINDOW,
      wc.lpszClassName, L"Stubborn Test Target",
      WS_POPUP,
      -32000, -32000, 100, 100,
      NULL, NULL, hInst, NULL);
  ShowWindow(hwnd, SW_SHOWNOACTIVATE);

  FILE *f = _wfopen(infoPath, L"w");
  if (f != NULL) {
    fprintf(f, "%lu %lu %llu\n",
            (unsigned long)GetCurrentProcessId(),
            (unsigned long)childPid,
            (unsigned long long)(ULONG_PTR)hwnd);
    fclose(f);
  }

  HANDLE hReadyEvent = OpenEventW(EVENT_MODIFY_STATE, FALSE, L"Local\\SuperDuperF4_StubbornReady");
  if (hReadyEvent != NULL) {
    SetEvent(hReadyEvent);
    CloseHandle(hReadyEvent);
  }

  LocalFree(argv);

  MSG msg;
  while (GetMessageW(&msg, NULL, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  return 0;
}
