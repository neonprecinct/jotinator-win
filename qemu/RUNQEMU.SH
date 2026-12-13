#!/bin/sh
# RUNQEMU.SH - try Jotinator for Windows in QEMU with the TENSOR-DOS Windows 3.11 image.
#   sh RUNQEMU.SH /path/to/tensordos-250mb.img [WIDTHxHEIGHTxDEPTH | vga]
# Works on a COPY (jotwin-qemu.img next to this script); the original image is never changed.
# Needs: qemu-system-i386, mtools.  At the C:\> prompt type:  WIN C:\APPS\JOTWIN\JOTWIN.EXE
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="${1:?usage: sh RUNQEMU.SH tensordos-250mb.img [1024x768x24|vga]}"
MODE="${2:-}"
IMG="$HERE/jotwin-qemu.img"
cp -f "$SRC" "$IMG"
sh "$HERE/INSTALL.SH" "$IMG"
export MTOOLS_SKIP_CHECK=1
if [ -n "$MODE" ]; then
    mtype -i "$IMG@@32256" ::/WINDOWS/SYSTEM.INI > /tmp/jw-system.ini
    if [ "$MODE" = vga ]; then
        sed -i 's/^display.drv=vbesvga.drv/display.drv=vga.drv/; s/^386grabber=vbevmdib.3gr/386grabber=vga.3gr/' /tmp/jw-system.ini
    else
        W=${MODE%%x*}; R=${MODE#*x}; H=${R%%x*}; D=${R#*x}
        sed -i "s/^Width=[0-9]*/Width=$W/; s/^Height=[0-9]*/Height=$H/; s/^Depth=[0-9]*/Depth=$D/" /tmp/jw-system.ini
    fi
    mcopy -o -i "$IMG@@32256" /tmp/jw-system.ini ::/WINDOWS/SYSTEM.INI
fi
echo "Booting. At C:\\> type:  WIN C:\\APPS\\JOTWIN\\JOTWIN.EXE"
exec qemu-system-i386 -m 16 -drive "file=$IMG,format=raw,index=0,media=disk" -boot c \
     -rtc base=localtime -vga std
