#!/bin/bash
# One step to a .cia: run this in the devkitPro MSYS2 window, from the cowhop3ds folder:
#   ./build_cia.sh
# It builds cowhop.cia and the 3DS Achievements files, then puts them in sd/ laid out like your
# SD card, so you copy the CONTENTS of sd/ onto the SD card's root and you're done.
cd "$(dirname "$0")"

missing=""
have() { [ -f "./$1.exe" ] || [ -f "./$1" ] || command -v "$1" >/dev/null 2>&1; }
have makerom    || missing="$missing makerom"
have bannertool || missing="$missing bannertool"
if [ -n "$missing" ]; then
    echo
    echo "Missing:$missing"
    echo "Put makerom.exe and bannertool.exe in this folder (next to the Makefile), then run this again."
    echo "  makerom:    github.com/3DSGuy/Project_CTR/releases  (the makerom ... win_x86_64 zip)"
    echo "  bannertool: a bannertool 1.2.0 release zip (use the windows-x86_64 bannertool.exe inside)"
    exit 1
fi

make cia || { echo; echo "The build failed: see the messages above."; exit 1; }

TID=000400000C0B2100
rm -rf sd
mkdir -p sd/cias sd/achievements/games
cp cowhop.cia sd/cias/
cp -r achievements/games/$TID sd/achievements/games/

echo
echo "Done. Copy everything inside the sd folder onto your SD card's root:"
echo "  sd/cias/cowhop.cia                     install it with FBI (SD > cias > cowhop.cia > Install and delete CIA)"
echo "  sd/achievements/games/$TID   the achievement list for this exact build"
