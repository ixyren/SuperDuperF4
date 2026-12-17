#!/bin/bash -ex

if [[ "$1" == "release" ]]; then
  mkdir -p bin/32 bin/64
  cp SuperDuperF4.ini LICENSE bin/32/
  cp SuperDuperF4.ini LICENSE bin/64/

  i686-w64-mingw32-windres -O coff -i include/app.rc -o superduperf4_32.o
  i686-w64-mingw32-gcc -o bin/32/SuperDuperF4.exe superduperf4.c superduperf4_32.o -mwindows -lshlwapi -lpsapi -lshell32 -ladvapi32 -luser32 -O2 -s -static -Wl,--dynamicbase,--nxcompat

  x86_64-w64-mingw32-windres -O coff -i include/app.rc -o superduperf4_64.o
  x86_64-w64-mingw32-gcc -o bin/64/SuperDuperF4.exe superduperf4.c superduperf4_64.o -mwindows -lshlwapi -lpsapi -lshell32 -ladvapi32 -luser32 -O2 -s -static -Wl,--dynamicbase,--nxcompat,--high-entropy-va

  rm -f superduperf4_32.o superduperf4_64.o
  if command -v makensis >/dev/null 2>&1; then
    makensis -V2 -Dx64 installer.nsi
  fi
else
  x86_64-w64-mingw32-windres -O coff -i include/app.rc -o superduperf4_dbg.o
  x86_64-w64-mingw32-gcc -o SuperDuperF4.exe superduperf4.c superduperf4_dbg.o -mwindows -lshlwapi -lpsapi -lshell32 -ladvapi32 -luser32 -O2 -g -DDEBUG
  rm -f superduperf4_dbg.o
fi
