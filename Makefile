VERSION = 2.0.0
CFLAGS = -mwindows -lshlwapi -lpsapi -lshell32 -ladvapi32 -luser32 -Wall -Wextra -Wno-unused-parameter -O2 -s -static -Wl,--dynamicbase,--nxcompat

.PHONY: all x64 x86 debug clean

all: x64 x86

x64:
	mkdir -p bin/64
	x86_64-w64-mingw32-windres -O coff -i include/app.rc -o superduperf4_64.o
	x86_64-w64-mingw32-gcc -o bin/64/SuperDuperF4.exe superduperf4.c superduperf4_64.o $(CFLAGS) -Wl,--high-entropy-va
	cp SuperDuperF4.ini LICENSE bin/64/
	rm -f superduperf4_64.o

x86:
	mkdir -p bin/32
	i686-w64-mingw32-windres -O coff -i include/app.rc -o superduperf4_32.o
	i686-w64-mingw32-gcc -o bin/32/SuperDuperF4.exe superduperf4.c superduperf4_32.o $(CFLAGS)
	cp SuperDuperF4.ini LICENSE bin/32/
	rm -f superduperf4_32.o

debug:
	x86_64-w64-mingw32-windres -O coff -i include/app.rc -o superduperf4_dbg.o
	x86_64-w64-mingw32-gcc -o SuperDuperF4.exe superduperf4.c superduperf4_dbg.o -mwindows -lshlwapi -lpsapi -lshell32 -ladvapi32 -luser32 -O2 -g -DDEBUG
	rm -f superduperf4_dbg.o

clean:
	rm -rf bin *.o *.exe
