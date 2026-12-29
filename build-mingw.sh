#!/bin/bash
set -eu
# Debian 13: Mingw-w64 POSIX toolchain. Set JSON_ROOT to a directory containing nlohmann/.
CXX=${CXX:-x86_64-w64-mingw32-g++-posix}
x86_64-w64-mingw32-windres --preprocessor=x86_64-w64-mingw32-cpp-posix PetArt.rc -O coff -o PetArt.o
"$CXX" -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -std=c++17 -O2 -static -s -mwindows -municode -I"${JSON_ROOT:?set JSON_ROOT}" Probe.cpp Overlay.cpp Bridge.cpp Settings.cpp PetArt.o -o DragonPet.exe -lgdiplus -ldwmapi -lshcore -lole32 -loleaut32 -lshell32 -ladvapi32 -luuid -lgdi32 -luser32
