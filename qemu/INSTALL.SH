#!/bin/sh
# INSTALL.SH IMG - copy JOTWIN\ to C:\APPS\JOTWIN and (if missing) the sample NOTES\ to C:\NOTES
# on a FAT16 hard-disk image whose partition starts at sector 63 (TENSOR-DOS images).
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"; TOP="$(dirname "$HERE")"
IMG="${1:?usage: sh INSTALL.SH disk.img}"
export MTOOLS_SKIP_CHECK=1
P="$IMG@@32256"
mmd -i "$P" ::/APPS 2>/dev/null || true
mmd -i "$P" ::/APPS/JOTWIN 2>/dev/null || true
EXE="$TOP/JOTWIN/JOTWIN.EXE"; [ -f "$EXE" ] || EXE="$TOP/JOTWIN.EXE"          # zip layout / repo layout
NOTES="$TOP/NOTES"; [ -d "$NOTES" ] || NOTES="/workspace/grokdos/jotnotes"
mcopy -o -i "$P" "$EXE" ::/APPS/JOTWIN/
if ! mdir -i "$P" ::/NOTES/HOME.TXT >/dev/null 2>&1 && [ -d "$NOTES" ]; then
    mmd -i "$P" ::/NOTES 2>/dev/null || true
    mcopy -s -i "$P" "$NOTES"/* ::/NOTES/
fi
echo "installed C:\\APPS\\JOTWIN\\JOTWIN.EXE into $IMG"
