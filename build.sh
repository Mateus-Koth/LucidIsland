#!/bin/sh
set -e
C=x86_64-w64-mingw32
$C-g++-posix -c -O3 -ffunction-sections -fdata-sections -ffast-math -msse4.1 -std=c++17 -Wall -Wno-misleading-indentation glass.cpp -o glass.o
$C-g++-posix -c -O2 -ffunction-sections -fdata-sections -std=c++17 -Wall -Wno-misleading-indentation -Wno-unknown-pragmas -Wno-missing-field-initializers -Wno-cast-function-type main.cpp -o main.o
$C-windres app.rc app.o
$C-g++-posix -static -s -Wl,--gc-sections,--no-insert-timestamp -municode -mwindows main.o glass.o app.o -o LucidIsland.exe -lgdiplus -ldwmapi -lshlwapi -lole32 -loleaut32 -luuid -lpropsys -lversion -liphlpapi -lws2_32 -ldwrite -lsetupapi
