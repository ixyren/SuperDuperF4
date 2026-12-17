/*
  SuperDuperF4 - Modernized Force Process Killer
  Copyright (C) 2019  Stefan Sundin (Original SuperF4)
  Copyright (C) 2026  ixyren (SuperDuperF4)

  This program is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version.
*/

#ifndef SUPERDUPERF4_STRINGS_H
#define SUPERDUPERF4_STRINGS_H

#define APP_NAME            L"SuperDuperF4"
#define APP_CLASS_NAME      L"SuperDuperF4_WndClass"
#define APP_VERSION         "2.0.0"
#define APP_VERSION_W       L"2.0.0"
#define APP_URL             L"https://github.com/ixyren/SuperDuperF4"
#define ORIGINAL_AUTHOR_URL L"https://stefansundin.github.io/superf4/"
#define ORIGINAL_DONATE_URL L"https://github.com/sponsors/stefansundin"

struct strings {
  wchar_t *tray_enabled;
  wchar_t *tray_elevated;
  wchar_t *tray_disabled;
  struct {
    wchar_t *enable;
    wchar_t *disable;
    wchar_t *options;
    wchar_t *autostart;
    wchar_t *autostart_elevate;
    wchar_t *timercheck;
    wchar_t *kill_tree;
    wchar_t *open_ini;
    wchar_t *website;
    wchar_t *original_author;
    wchar_t *donate_original;
    wchar_t *version;
    wchar_t *elevate;
    wchar_t *elevated;
    wchar_t *xkill;
    wchar_t *exit;
  } menu;

  wchar_t *unhook_error;
} l10n = {
  APP_NAME,
  APP_NAME L" (elevated)",
  APP_NAME L" (disabled)",
  {
    L"Enable",
    L"Disable",
    L"Options",
    L"Autostart",
    L"Elevate on autostart",
    L"TimerCheck",
    L"Kill process tree",
    L"Open ini file",
    L"Open SuperDuperF4 GitHub",
    L"Original SuperF4 (Stefan Sundin)",
    L"Donate to original author",
    L"Version " APP_VERSION_W,
    L"Elevate",
    L"Elevated",
    L"xkill",
    L"Exit",
  },
  L"There was an error disabling " APP_NAME L". This was most likely caused by Windows having already disabled " APP_NAME L"'s hooks.",
};

#endif
