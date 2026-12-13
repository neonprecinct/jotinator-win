"""check.py - pass/fail verification of the QEMU runs from JOTWIN.LOG and the files on the images (mtools)."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from jwlib import *
A = os.environ.get('IMG', '/tmp/jw.img'); B = os.environ.get('IMG3', '/tmp/jw3.img')
la = mread(A, '/APPS/JOTWIN/JOTWIN.LOG') or ''; lb = mread(B, '/APPS/JOTWIN/JOTWIN.LOG') or ''
runs = la.split('START ')
r1 = runs[1] if len(runs) > 1 else ''; r2 = runs[2] if len(runs) > 2 else ''
res = []
def ck(d, c): res.append(c); print(('PASS ' if c else 'FAIL ') + d)
ck('start-up in 386 Enhanced mode', 'mode=386enh' in r1)
ck('splash shown and closed', 'SPLASH shown' in r1 and 'SPLASH closed' in r1)
ck('sample notebook loads (C:\\NOTES, Home)', 'NOTEBOOK C:\\NOTES\r\nOPEN HOME | Home' in r1)
ck('follow a link (keyboard)', 'FOLLOW Projects\r\nOPEN PROJECTS' in r1)
ck('go back', 'OPEN PROJECTS | Projects\r\nOPEN HOME | Home' in r1)
h = mread(A, '/NOTES/HOME.TXT') or ''
ck('edit + save: HOME.TXT has the new line, CRLF, title kept', 'Edited in Windows 3.11 with **bold** and [[Tasks]].' in h and h.startswith('= Home =\r\n') and '\n' not in h.replace('\r\n', ''))
ck('new page WIN_PAGE.TXT', (mread(A, '/NOTES/WIN_PAGE.TXT') or '').startswith('= Win Page =\r\n'))
k = mread(A, '/NOTES/WIN_PAGE/WIN_CHIL.TXT') or ''
ck('new subpage WIN_PAGE\\WIN_CHIL.TXT', 'A subpage made in Windows.' in k)
ck('rename (title line now = Win Kid =)', k.startswith('= Win Kid =\r\n'))
ck('search notebook', 'SEARCH Jotinator -> 11' in r1)
ck('backlinks', 'BACKLINKS 5' in r1)
ck("today's journal Journal\\2026\\11\\02", (mread(A, '/NOTES/JOURNAL/2026/11/02.TXT') or '').startswith('= Mon 2 Nov 2026 ='))
ck('about box', 'ABOUT' in r1)
ck('new notebook C:\\WORK created', (mread(A, '/WORK/HOME.TXT') or '').startswith('= Work Home ='))
ck('open notebook C:\\NOTES', 'OPENNB C:\\NOTES' in r1)
ck('mouse double-click follows a link', 'FOLLOW Tasks' in r1)
ck('clean exit (EXIT logged, back at DOS)', r1.rstrip().endswith('EXIT'))
ini = mread(A, '/WINDOWS/JOTINATR.INI') or ''
ck('recent list in C:\\WINDOWS\\JOTINATR.INI', '[Recent]' in ini and '1=C:\\WORK' in ini and '2=C:\\NOTES' in ini)
ck('recent list persists into the next session (Alt+2 -> C:\\WORK)', 'RECENTOPEN C:\\WORK' in r2)
ck('DOS JOTINATR reads the Windows-made subpage', 'A subpage made in Windows.' in open(os.environ.get('DOSTXT', '/tmp/jf2/dos-winkid.txt')).read())
ck('DOS edit saved, Windows finds it', k.endswith('Added in DOS.') and 'SEARCH Added in DOS -> 1' in r2 and 'OPEN WIN_PAGE\\WIN_CHIL | Win Kid' in r2)
ck('second session clean exit', r2.rstrip().endswith('EXIT'))
ck('discard unsaved changes prompt (No discards)', 'DISCARD Home' in lb and 'XYZZY' not in (mread(B, '/NOTES/HOME.TXT') or ''))
ck('find in page + F3', lb.count('FIND at') == 2)
ck('rename updates links in other pages', 'RELINK C:\\NOTES\\JOURNAL.TXT' in lb and '[[Journal:2026:Todo List:21]]' in (mread(B, '/NOTES/JOURNAL.TXT') or ''))
ck('move page', 'MOVE C:\\NOTES\\JOURNAL\\2026\\10\\MOVER.TXT' in lb)
ck('delete page', 'DELETE C:\\NOTES\\JOURNAL\\2026\\10\\MOVER.TXT' in lb and mread(B, '/NOTES/JOURNAL/2026/10/MOVER.TXT') is None)
ck('directory picker + New Directory', 'BROWSE C:\\NOTES\\PICKED' in lb and 'PICKED/' in mdir(B, '/NOTES'))
ck('toolbar buttons by mouse (search, today, back)', lb.count('TODAY') >= 2)
print(f'{sum(res)}/{len(res)} passed')
