#!/bin/sh
# RUNTESTS.SH - the automated QEMU test suite (headless; monitor sendkey/mouse + screendump + mtools).
#   BASEIMG=/path/to/tensordos-250mb.img sh RUNTESTS.SH [outdir]
# Needs qemu-system-i386, mtools, python3 + Pillow.  Takes about 10 minutes.
set -e
cd "$(dirname "$0")"
OUT="${1:-/tmp/jotwin-tests}"
python3 prep.py /tmp/jw.img
python3 run1.py "$OUT/1"            # start, splash, navigation, edit/save, pages, rename, search, ...
python3 run2.py "$OUT/2"            # DOS JOTINATR <-> Windows cross-check, recent list persistence
python3 prep.py /tmp/jw3.img
IMG=/tmp/jw3.img python3 run3.py "$OUT/3"   # discard prompt, find, relink, move, delete, dir picker, toolbar
for c in vga 800x600x16 1920x1080x24; do WAITX=3 python3 run4.py $c "$OUT/4"; done
# SETUP.EXE (installs from the unzipped package, two folders up)
python3 setupprep.py /tmp/js1.img
IMG=/tmp/js1.img python3 setup1.py "$OUT/setup1"     # every screen, Complete install, group, Run, About
python3 setup2.py 800x600x16 "$OUT/setup2"           # Custom, existing notebook, typed folder, Cancel -> Resume
python3 setup3.py vga "$OUT/setup3"                  # 640x480x16, Cancel -> Exit Setup, rollback
DOSTXT="$OUT/2/dos-winkid.txt" IMG=/tmp/jw.img IMG3=/tmp/jw3.img python3 check.py
