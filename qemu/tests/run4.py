"""run4 CFG OUT [MODE]: display configs. CFG = vga | WxHxD (VBESVGA).  MODE = /S to try Standard mode."""
import sys, time, os, re; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from jwlib import *
cfg, out = sys.argv[1], sys.argv[2]; mode = sys.argv[3] if len(sys.argv) > 3 else ''
img = f'/tmp/jw-{cfg}.img'
os.system(f'python3 {os.path.dirname(os.path.abspath(__file__))}/prep.py {img} >/dev/null')
ini = mread(img, '/WINDOWS/SYSTEM.INI')
if cfg == 'vga':
    ini = ini.replace('display.drv=vbesvga.drv', 'display.drv=vga.drv').replace('386grabber=vbevmdib.3gr', '386grabber=vga.3gr')
else:
    w, h, d = cfg.split('x')
    ini = re.sub(r'Width=\d+', 'Width=' + w, ini); ini = re.sub(r'Height=\d+', 'Height=' + h, ini); ini = re.sub(r'Depth=\d+', 'Depth=' + d, ini)
open('/tmp/_sys.ini', 'w', newline='').write(ini); mput(img, '/tmp/_sys.ini', '/WINDOWS/SYSTEM.INI')
os.makedirs(out, exist_ok=True)
WS = float(os.environ.get('WAITX', '1'))
def S(name, wait=1.5):
    wait *= WS
    time.sleep(wait); p = f'{out}/{cfg}{mode.replace("/", "-")}-{name}.png'; shot(p); print('shot', p, flush=True)
boot(img)
time.sleep(6)
typ(f'WIN {mode} C:\\APPS\\JOTWIN\\JOTWIN.EXE /L\n'.replace('  ', ' ')); S('splash', 7)
S('main', 8)
key('right', 'right', 'right'); key('ret'); time.sleep(1.5)       # Tasks link on Home
key('down', 'down', 'down', 'down', 'down'); key('spc'); S('tasks-check')
key('f2'); S('edit', 1); key('f2')
key('alt-h'); key('a'); S('about', 1); key('ret')
key('alt-x'); time.sleep(3); key('alt-f4'); time.sleep(1); key('ret'); time.sleep(5)
quit()
print(mread(img, '/APPS/JOTWIN/JOTWIN.LOG'))
print(repr(mread(img, '/NOTES/TASKS.TXT')[:200]))
