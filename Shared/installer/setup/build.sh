#!/bin/bash
# Builds Setup.exe, Maker.exe and the kit for Danex on Linux (mingw-w64, posix threads).
# Usage: build.sh <folder "C" of the 7-Zip source code 24.09> <output folder>
set -e
S=$(cd "$(dirname "$0")" && pwd); C=$(cd "$1" && pwd); mkdir -p "$2"; O=$(cd "$2" && pwd)
for a in i686 x86_64; do for f in LzmaDec LzmaEnc LzFind LzFindOpt Alloc CpuArch; do
    $a-w64-mingw32-gcc-posix -O2 -DZ7_ST -c "$C/$f.c" -o "$O/$a-$f.o"
done; done
(cd "$S" && i686-w64-mingw32-windres Setup.rc -O coff -o "$O/setup.res")
K=$S/../../../Client/core
FLAGS="-std=c++20 -O2 -Wall -Wextra -municode -static -s"
i686-w64-mingw32-g++-posix $FLAGS -mwindows -DUNICODE -D_UNICODE -DWINVER=0x0A00 -D_WIN32_WINNT=0x0A00 -I"$C" -I"$S" \
    "$S"/{Setup,Install,GameFolder,Payload}.cpp "$K"/CMajorRpCanvas.cpp "$K"/CMajorRpDialogPainter.cpp "$O"/i686-*.o "$O/setup.res" -o "$O/Setup.exe" \
    -lgdiplus -lgdi32 -lwinmm -lole32 -luuid -lshell32 -ladvapi32
x86_64-w64-mingw32-g++-posix $FLAGS -I"$C" -I"$S" "$S"/{Maker,Payload}.cpp "$O"/x86_64-*.o -o "$O/Maker.exe"
KIT="$O/kit/PortlandRP_installer_maker"; mkdir -p "$KIT/files"
cp "$S/maker/MAKE_INSTALLER.bat" "$KIT"; cp "$S/maker/make.ps1" "$O/Maker.exe" "$O/Setup.exe" "$KIT/files"
(cd "$O/kit" && python3 -m zipfile -c "$O/PortlandRP_installer_maker.zip" PortlandRP_installer_maker)
