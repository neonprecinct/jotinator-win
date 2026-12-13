"""setup3 [vga|WxHxD] OUT: fresh image; screens at this display; Typical, Cancel -> Exit Setup -> not completed;
then nothing is left installed."""
import sys, time, os, re; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from jwlib import *

RES = []
def CHK(name, ok):
    RES.append(ok); print(('PASS ' if ok else 'FAIL ') + name, flush=True)
cfg, out = sys.argv[1], sys.argv[2]
img = f'/tmp/js3-{cfg}.img'; here = os.path.dirname(os.path.abspath(__file__))
os.system(f'python3 {here}/setupprep.py {img} >/dev/null')
ini = mread(img, '/WINDOWS/SYSTEM.INI')
if cfg == 'vga':
    ini = ini.replace('display.drv=vbesvga.drv', 'display.drv=vga.drv').replace('386grabber=vbevmdib.3gr', '386grabber=vga.3gr')
else:
    w, h, d = cfg.split('x')
    ini = re.sub(r'Width=\d+', 'Width=' + w, ini); ini = re.sub(r'Height=\d+', 'Height=' + h, ini); ini = re.sub(r'Depth=\d+', 'Depth=' + d, ini)
open('/tmp/_sys3.ini', 'w', newline='').write(ini); mput(img, '/tmp/_sys3.ini', '/WINDOWS/SYSTEM.INI')
os.makedirs(out, exist_ok=True); n = [0]
def S(name, wait=1.2):
    time.sleep(wait); n[0] += 1; p = f'{out}/{n[0]:02d}-{name}.png'; shot(p); print('shot', p, flush=True)
boot(img); time.sleep(6)
typ('WIN C:\\TEMP\\JOTSETUP\\SETUP.EXE /L /PACE:5000\n'); time.sleep(14); mouse_to(2000, 2000); S('welcome', 2)
key('ret'); time.sleep(1); typ('Nathan R'); key('ret'); time.sleep(1); key('ret'); S('location')
key('ret'); S('setup-type')
key('alt-u'); key('spc'); S('custom'); key('alt-x'); S('exit-from-custom'); key('ret'); S('custom-again', 1)
key('esc'); time.sleep(1); key('ret'); time.sleep(1)       # Esc = Exit Setup -> Resume
key('alt-c'); S('group')
key('ret'); S('copying', 2.5)
key('esc'); S('cancel-confirm', 1.5); key('alt-x'); S('not-completed', 2)
key('ret'); S('after-exit', 3)
key('alt-f4'); time.sleep(1); key('ret'); time.sleep(5)
quit()
log = mread(img, '/WINDOWS/JOTSETUP.LOG') or ''; pm = mread(img, '/WINDOWS/PROGMAN.INI') or ''
print(log)
CHK('S3 Exit Setup from Custom and Esc both ask, Resume continues', log.count('EXITASK resume') == 2)
CHK('S3 Cancel while copying -> Exit Setup -> not completed', 'EXITASK exit' in log and 'NOTDONE' in log)
CHK('S3 files and folder created by this run removed', 'REMOVED C:\\APPS\\JOTWIN\\JOTWIN.EXE' in log and not (mdir(img, '/APPS/JOTWIN') or '').strip())
CHK('S3 nothing else left: no INI, no group', mread(img, '/WINDOWS/JOTINATR.INI') is None and 'JOTINATO' not in pm)
print('SETUP3', 'PASS' if all(RES) else 'FAIL')
