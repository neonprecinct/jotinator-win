"""run3: features - discard prompt, find, checkbox, rename+relink, move, delete, dir picker, toolbar clicks."""
import sys, time, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from jwlib import *
img = os.environ.get('IMG', '/tmp/jw.img'); out = sys.argv[1] if len(sys.argv) > 1 else '/tmp/jt3'
os.makedirs(out, exist_ok=True)
n = [0]
def S(name, wait=1.5):
    time.sleep(wait); n[0] += 1; p = f'{out}/{n[0]:02d}-{name}.png'; shot(p); print('shot', p, flush=True)
boot(img)
time.sleep(6)
typ('WIN C:\\APPS\\JOTWIN\\JOTWIN.EXE /L /N\n'); S('start', 16)
key('f2'); key('ctrl-home'); typ('XYZZY junk '); key('alt-d'); S('discard-ask', 1); key('n'); S('discarded')
key('alt-left'); S('home-again')
key('ctrl-g'); time.sleep(0.8); typ('Markup\n'); S('find'); key('f3'); S('find-next', 1)
key('f6'); key('down', 'down', 'down'); key('ret'); S('tasks')
key('down', 'down'); key('spc'); S('checkbox')
key('ctrl-r'); time.sleep(0.8)
typ('Todo List\n'); S('relink-ask', 1); key('y'); S('relinked', 2)
key('ctrl-n'); time.sleep(0.8); typ('Mover\n'); time.sleep(1); typ('Move me.'); key('ctrl-s'); key('esc')
key('alt-p'); key('m'); S('move-dlg', 1); key('down'); key('ret'); S('moved', 2)
key('alt-p'); key('d'); S('delete-ask', 1); key('y'); S('deleted', 2)
key('ctrl-o'); time.sleep(1); key('alt-b'); S('dirpick', 1.5)
key('alt-n'); time.sleep(1); typ('PICKED\n'); S('dirpick-new', 1.5); key('ret'); S('opennb-picked', 1); key('ret'); S('picked-open', 2.5)
key('alt-1'); S('back-to-notes', 2)
mouse_to(262, 99); click(); S('tb-search', 1); key('esc')
mouse_to(300, 99); click(); S('tb-today', 1.5)
mouse_to(126, 99); click(); S('tb-back', 1)
key('alt-x'); time.sleep(3); key('alt-f4'); time.sleep(1); key('ret'); time.sleep(5)
quit()
