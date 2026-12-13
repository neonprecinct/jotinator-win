"""prep.py IMG - fresh test copy of tensordos-250mb.img with JOTWIN.EXE in C:\\APPS\\JOTWIN and MouseSpeed=0."""
import sys, os, shutil; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from jwlib import *
img = sys.argv[1] if len(sys.argv) > 1 else '/tmp/jw.img'
BASE = os.environ.get('BASEIMG', '/workspace/grokdos/tensordos-250mb.img')
shutil.copy(BASE, img)
mmd(img, '/APPS'); mmd(img, '/APPS/JOTWIN')
here = os.path.dirname(os.path.abspath(__file__))
exe = os.environ.get('JOTWIN_EXE') or next(p for p in (os.path.join(here, '..', '..', 'JOTWIN', 'JOTWIN.EXE'),
                                                     os.path.join(here, '..', 'src', 'JOTWIN.EXE'),
                                                     os.path.join(here, '..', 'JOTWIN.EXE')) if os.path.exists(p))
mput(img, exe, '/APPS/JOTWIN/JOTWIN.EXE')
ini = mread(img, '/WINDOWS/WIN.INI')
if 'MouseSpeed' not in ini:
    ini = ini.replace('[windows]\r\n', '[windows]\r\nMouseSpeed=0\r\nMouseThreshold1=0\r\nMouseThreshold2=0\r\n', 1)
open('/tmp/_win.ini', 'w', newline='').write(ini)
mput(img, '/tmp/_win.ini', '/WINDOWS/WIN.INI')
print('prepared', img)
