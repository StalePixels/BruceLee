#!/bin/sh
# original.sh LOG: one run of the original in MAME's 48K Spectrum. run.py sets
# the variables of original.lua. PINESY is the emulator, BRUCELEE_ROMS the folder
# with MAME's ROM set "spectrum".
: "${PINESY:=/Applications/Pinesy.app/Contents/MacOS/Pinesy}"
: "${BRUCELEE_ROMS:?the folder that has the spectrum ROM set of MAME}"
here=$(cd "$(dirname "$0")" && pwd)
w=$1.dir; mkdir -p "$w"
BL_LOG=$1 SDL_VIDEODRIVER=dummy timeout -k 5 "${BL_TIME:-100}" "$PINESY" -- spectrum -rompath "$BRUCELEE_ROMS" \
 -video none -sound none -nothrottle -skip_gameinfo -noplugins -autoboot_script "$here/original.lua" -autoboot_delay 0 \
 -cfg_directory "$w" -nvram_directory "$w" -snapshot_directory "$w" > "$1.out" 2>&1
rm -r "$w"
