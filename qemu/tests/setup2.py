"""setup2 [vga|WxHxD] OUT: (a) Custom install over an existing notebook, typed folder, new group,
Cancel -> Resume while copying.  """
import sys, time, os, re; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from jwlib import *

RES = []
def CHK(name, ok):
    RES.append(ok); print(('PASS ' if ok else 'FAIL ') + name, flush=True)
cfg, out = sys.argv[1], sys.argv[2]
img = f'/tmp/js2-{cfg}.img'; here = os.path.dirname(os.path.abspath(__file__))
os.system(f'python3 {here}/setupprep.py {img} keep >/dev/null')
ini = mread(img, '/WINDOWS/SYSTEM.INI')
if cfg == 'vga':
    ini = ini.replace('display.drv=vbesvga.drv', 'display.drv=vga.drv').replace('386grabber=vbevmdib.3gr', '386grabber=vga.3gr')
else:
    w, h, d = cfg.split('x')
    ini = re.sub(r'Width=\d+', 'Width=' + w, ini); ini = re.sub(r'Height=\d+', 'Height=' + h, ini); ini = re.sub(r'Depth=\d+', 'Depth=' + d, ini)
open('/tmp/_sys2.ini', 'w', newline='').write(ini); mput(img, '/tmp/_sys2.ini', '/WINDOWS/SYSTEM.INI')
os.makedirs(out, exist_ok=True); n = [0]
def S(name, wait=1.2):
    time.sleep(wait); n[0] += 1; p = f'{out}/{n[0]:02d}-{name}.png'; shot(p); print('shot', p, flush=True)
# (a)
boot(img); time.sleep(6)
typ('WIN C:\\TEMP\\JOTSETUP\\SETUP.EXE /L /PACE:2500\n'); time.sleep(14); mouse_to(2000, 2000); S('welcome', 2)
key('ret'); time.sleep(1); typ('Nathan R'); key('ret'); S('confirm-noorg'); key('ret')
key('alt-h'); time.sleep(1.2); typ('C:\\JOTW2'); S('folder-typed', 0.5); key('ret'); S('location-new')
key('ret'); time.sleep(1.2); key('alt-u'); key('spc'); S('custom')
key('alt-r'); S('custom-noreadme', 0.6)
key('alt-p'); S('custom-nothing', 0.6)
key('alt-c'); S('custom-nothing-continue', 1)
key('ret'); time.sleep(0.8); key('alt-p'); S('custom-program', 0.6)
key('alt-c'); time.sleep(1.2); typ('Notes Tools'); S('group-typed', 0.5)
key('ret'); S('copying', 1.2)
key('esc'); S('cancel-confirm', 2.5)
key('ret'); S('resumed-copy', 0.8)
S('done', 6)
key('ret'); time.sleep(3); S('progman', 1)
key('alt-f4'); time.sleep(1); key('ret'); time.sleep(5)
quit()
log = mread(img, '/WINDOWS/JOTSETUP.LOG') or ''; pm = mread(img, '/WINDOWS/PROGMAN.INI') or ''
print(log)
CHK('S2 Change Folder typed path used', 'LOCATION C:\\JOTW2' in log)
CHK('S2 Custom with nothing ticked is refused', 'MSG Please check at least one part' in log)
CHK('S2 Custom program only: only JOTWIN.EXE copied', mdir(img, '/JOTW2').split() == ['::/JOTW2/JOTWIN.EXE'])
CHK('S2 existing notebook kept (sample greyed, not copied)', 'Sample notebook off' in log and 'COPY C:\\NOTES' not in log)
CHK('S2 Cancel while copying -> Resume finishes', 'EXITASK resume' in log and 'DONE ' in log)
CHK('S2 new group "Notes Tools" with 1 item', 'NOTESTOO.GRP' in pm and log.count('DDE ok [AddItem') == 1)
print('SETUP2', 'PASS' if all(RES) else 'FAIL')
