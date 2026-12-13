#!/bin/sh
# BUILD.SH - build JOTWIN.EXE (Jotinator for Windows) with Open Watcom v2 on Linux.
#   WATCOM=/path/to/watcom sh BUILD.SH
# Open Watcom: https://github.com/open-watcom/open-watcom-v2 (Current-build snapshot)
set -e
cd "$(dirname "$0")"
: "${WATCOM:=/workspace/tools/watcom}"
export WATCOM
export PATH="$WATCOM/binl64:$WATCOM/binl:$PATH"
export INCLUDE="$WATCOM/h:$WATCOM/h/win"
python3 MKART.PY 2>/dev/null || echo "(Pillow missing: using the prebuilt TOOLS.BMP/TOOLMASK.BMP/JOTWIN.ICO)"
CFLAGS="-q -bt=windows -ml -2 -zWs -os -s -w4 -zt=4096 -zq"
wcc $CFLAGS -fo=NOTEBOOK.OBJ NOTEBOOK.C
wcc $CFLAGS -fo=JOTWIN.OBJ JOTWIN.C
wrc -q -r -bt=windows -i="$WATCOM/h/win" -fo=JOTWIN.RES JOTWIN.RC
wlink @JOTWIN.LNK
# bind the resources and stamp the EXE as a Windows 3.1 application
wrc -q -31 -bt=windows JOTWIN.RES JOTWIN.EXE
# Setup program
python3 SETUPART.PY 2>/dev/null || echo "(Pillow missing: using the prebuilt SETUPART.BMP/SETUP.ICO)"
wcc $CFLAGS -fo=SETUP.OBJ SETUP.C
wrc -q -r -bt=windows -i="$WATCOM/h/win" -fo=SETUP.RES SETUP.RC
wlink @SETUP.LNK
wrc -q -31 -bt=windows SETUP.RES SETUP.EXE
ls -l JOTWIN.EXE SETUP.EXE
