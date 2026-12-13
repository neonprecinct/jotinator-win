"""setup1: fresh Complete install through every Setup screen (screenshots of each)."""
import sys, time, os, subprocess; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from jwlib import *

RES = []
def CHK(name, ok):
    RES.append(ok); print(('PASS ' if ok else 'FAIL ') + name, flush=True)
img = os.environ.get('IMG', '/tmp/js1.img'); out = sys.argv[1] if len(sys.argv) > 1 else '/tmp/js1'
os.makedirs(out, exist_ok=True)
n = [0]
def S(name, wait=1.2):
    time.sleep(wait); n[0] += 1; p = f'{out}/{n[0]:02d}-{name}.png'; shot(p); print('shot', p, flush=True)
boot(img); time.sleep(6)
typ('WIN C:\\TEMP\\JOTSETUP\\SETUP.EXE /L /PACE:900\n'); time.sleep(12); mouse_reset(); mouse_to(1000, 740); S('welcome', 3)
key('alt-x'); S('exit-confirm'); key('ret'); S('resumed', 1)
key('ret'); S('name')
typ('Nathan R'); key('tab'); typ('Tensor Labs'); S('name-typed', 0.5)
key('ret'); S('confirm')
key('alt-h'); S('name-again', 1); key('ret'); S('confirm2', 1); key('ret'); S('location')
key('alt-h'); S('change-folder'); key('esc'); S('location2', 1)
key('ret'); S('setup-type')
key('alt-o'); key('spc'); S('group')
key('ret')
for i in range(6): S(f'copy{i}', 2.2)
S('done', 3)
key('alt-r'); S('run-jotinator', 6)
key('alt-h'); key('a'); S('about-licensed', 2)
key('ret'); time.sleep(1); key('alt-f4'); S('progman-group', 3)
key('alt-f4'); time.sleep(1); key('ret'); time.sleep(5)
quit()
log = mread(img, '/WINDOWS/JOTSETUP.LOG') or ''; ini = mread(img, '/WINDOWS/JOTINATR.INI') or ''
pm = mread(img, '/WINDOWS/PROGMAN.INI') or ''
print(log)
CHK('S1 exit confirmation -> Resume', 'EXITASK resume' in log)
CHK('S1 confirm -> Change goes back to the name dialog', log.count('NAME Nathan R') == 2)
CHK('S1 Complete install copies program, readme and sample notebook', 'JOTWIN.EXE' in mdir(img, '/APPS/JOTWIN') and 'README.TXT' in mdir(img, '/APPS/JOTWIN') and 'HOME.TXT' in mdir(img, '/NOTES'))
subprocess.run(['mcopy', '-o', '-i', f'{img}@@{OFF}', '::/APPS/JOTWIN/JOTWIN.EXE', '/tmp/_s1.exe'], env=MT)
subprocess.run(['mcopy', '-o', '-i', f'{img}@@{OFF}', '::/TEMP/JOTSETUP/JOTWIN/JOTWIN.EXE', '/tmp/_s1src.exe'], env=MT)
CHK('S1 installed JOTWIN.EXE is byte-identical', open('/tmp/_s1.exe', 'rb').read() == open('/tmp/_s1src.exe', 'rb').read())
CHK('S1 all 5 billboards shown', log.count('BILLBOARD') == 5)
CHK('S1 JOTINATR.INI [Setup] name/org/folder + recent', 'Name=Nathan R' in ini and 'Organization=Tensor Labs' in ini and 'Folder=C:\\APPS\\JOTWIN' in ini and '1=C:\\NOTES' in ini)
CHK('S1 Program Manager group + 2 items', 'JOTINATO.GRP' in pm and 'GROUP created Jotinator' in log and log.count('DDE ok [AddItem') == 2)
CHK('S1 Run Jotinator starts the installed program', 'RUN C:\\APPS\\JOTWIN\\JOTWIN.EXE' in log)
print('SETUP1', 'PASS' if all(RES) else 'FAIL')
