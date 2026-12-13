"""setupprep.py IMG [keepnotes] - test image with the unzipped distribution in C:\\TEMP\\JOTSETUP and no Jotinator installed."""
import sys, os, shutil, subprocess; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from jwlib import *
img = sys.argv[1]; keep = len(sys.argv) > 2
here = os.path.dirname(os.path.abspath(__file__))
dist = os.environ.get('DIST') or next((d for d in [os.path.join(here, '..', '..'), '/tmp/dist'] if os.path.exists(os.path.join(d, 'SETUP.EXE'))), '/tmp/dist')
shutil.copy(os.environ.get('BASEIMG', '/workspace/grokdos/tensordos-250mb.img'), img)
P = f'{img}@@{OFF}'
for d in ['/APPS/JOTWIN'] + ([] if keep else ['/NOTES']):
    subprocess.run(['mdeltree', '-i', P, '::' + d], env=MT, capture_output=True)
mmd(img, '/TEMP'); mmd(img, '/TEMP/JOTSETUP')
subprocess.run(['mcopy', '-s', '-o', '-i', P] + [os.path.join(dist, f) for f in ('SETUP.EXE', 'JOTWIN', 'NOTES', 'README.TXT')] + ['::/TEMP/JOTSETUP/'], env=MT, check=True)
subprocess.run(['mdel', '-i', P, '::/WINDOWS/JOTINATR.INI'], env=MT, capture_output=True)
ini = mread(img, '/WINDOWS/WIN.INI')
if 'MouseSpeed' not in ini:
    ini = ini.replace('[windows]\r\n', '[windows]\r\nMouseSpeed=0\r\nMouseThreshold1=0\r\nMouseThreshold2=0\r\n', 1)
open('/tmp/_win.ini', 'w', newline='').write(ini); mput(img, '/tmp/_win.ini', '/WINDOWS/WIN.INI')
print('prepared', img, mdir(img, '/TEMP/JOTSETUP').split())
