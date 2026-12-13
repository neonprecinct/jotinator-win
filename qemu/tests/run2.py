"""run2: second boot - DOS Jotinator reads/edits a Windows page, then Windows reads the DOS edit, recent list."""
import sys, time, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from jwlib import *
img = os.environ.get('IMG', '/tmp/jw.img'); out = sys.argv[1] if len(sys.argv) > 1 else '/tmp/jt2'
os.makedirs(out, exist_ok=True)
n = [0]
def S(name, wait=1.5):
    time.sleep(wait); n[0] += 1; p = f'{out}/{n[0]:02d}-{name}.png'; shot(p); print('shot', p, flush=True)
def T(name):
    sc = screen(); open(f'{out}/{name}.txt', 'w').write('\n'.join(sc)); return sc
boot(img)
time.sleep(6)
typ('C:\\JOT\\JOTINATR.EXE C:\\NOTES\n'); time.sleep(4); key('spc'); time.sleep(1.5)
T('dos-home'); S('dos-home', 0)
key('ctrl-f'); time.sleep(0.8); typ('subpage made\n'); time.sleep(1.5); T('dos-search'); key('ret'); time.sleep(1.5)
T('dos-winkid'); S('dos-winkid', 0)
key('f2'); time.sleep(0.5); key('ctrl-end'); typ('\nAdded in DOS.'); key('ctrl-s'); time.sleep(1); key('f2'); time.sleep(0.5)
T('dos-saved'); S('dos-saved', 0)
key('alt-x'); time.sleep(2)
typ('WIN C:\\APPS\\JOTWIN\\JOTWIN.EXE /L /N\n'); S('win-start', 16)
key('alt-f'); S('recent', 1); key('esc'); key('esc')
key('ctrl-f'); time.sleep(1); typ('Added in DOS\n'); S('win-search', 1.5); key('ret'); S('win-dospage', 1.5)
key('alt-2'); S('win-recent2', 3)
key('alt-x'); time.sleep(3); key('alt-f4'); time.sleep(1); key('ret'); time.sleep(5)
quit()
