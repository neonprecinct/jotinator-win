"""jwlib.py - QEMU helpers for the Jotinator for Windows tests (monitor sendkey, screendump, mtools)."""
import socket, subprocess, time, os, shutil
MT = dict(os.environ, MTOOLS_SKIP_CHECK='1')
OFF = 32256
q = s = None
SOCK = f'/tmp/jwtest-{os.getpid()}.sock'
def boot(img, mem=16, extra=()):
    global q, s
    if os.path.exists(SOCK): os.remove(SOCK)
    q = subprocess.Popen(['qemu-system-i386', '-m', str(mem), '-drive', f'file={img},format=raw,index=0,media=disk',
                          '-boot', 'c', '-display', 'none', '-rtc', 'base=localtime', '-vga', 'std',
                          '-monitor', f'unix:{SOCK},server,nowait', *extra])
    for _ in range(50):
        time.sleep(0.2)
        if os.path.exists(SOCK): break
    s = socket.socket(socket.AF_UNIX); s.connect(SOCK); s.settimeout(0.03)
def drain():
    data = b''
    try:
        while True:
            d = s.recv(1 << 20)
            if not d: break
            data += d
    except Exception: pass
    return data
def cmd(c, d=0.1):
    s.sendall((c + '\n').encode()); time.sleep(d); return drain()
SH = {'!':'1','@':'2','#':'3','$':'4','%':'5','^':'6','&':'7','*':'8','(':'9',')':'0','_':'minus','+':'equal',
      ':':'semicolon','"':'apostrophe','<':'comma','>':'dot','?':'slash','{':'bracket_left','}':'bracket_right','|':'backslash','~':'grave_accent'}
PL = {' ':'spc','.':'dot','\n':'ret',',':'comma','-':'minus','=':'equal',';':'semicolon',"'":'apostrophe',
      '/':'slash','\\':'backslash','[':'bracket_left',']':'bracket_right','`':'grave_accent'}
def typ(t, d=0.09):
    for ch in t:
        k = PL.get(ch) or ('shift-' + SH[ch] if ch in SH else ('shift-' + ch.lower() if ch.isupper() else ch))
        cmd('sendkey ' + k, d)
def key(*ks, d=0.35):
    for k in ks: cmd('sendkey ' + k, d)
def shot(path):
    if os.path.exists(f'/tmp/_jw-{os.getpid()}.ppm'): os.remove(f'/tmp/_jw-{os.getpid()}.ppm')
    cmd(f'screendump /tmp/_jw-{os.getpid()}.ppm', 1.0)
    from PIL import Image
    for _ in range(20):
        try:
            Image.open(f'/tmp/_jw-{os.getpid()}.ppm').save(path); break
        except Exception: time.sleep(0.3)
    return path
def mouse_reset():
    for _ in range(12): cmd('mouse_move -200 -200', 0.05)
def mouse_to(x, y):
    """relative moves from the top-left corner (needs MouseSpeed=0 in WIN.INI)"""
    mouse_reset()
    while x > 0 or y > 0:
        dx, dy = min(x, 50), min(y, 50)
        cmd(f'mouse_move {dx} {dy}', 0.05); x -= dx; y -= dy
def click(double=False):
    cmd('mouse_button 1', 0.08); cmd('mouse_button 0', 0.08)
    if double: cmd('mouse_button 1', 0.08); cmd('mouse_button 0', 0.3)
def quit():
    try: cmd('quit', 0.5)
    except Exception: pass
    if q:
        try: q.wait(10)
        except Exception: q.kill()
def mread(img, path):
    r = subprocess.run(['mtype', '-i', f'{img}@@{OFF}', '::' + path], capture_output=True, env=MT)
    return r.stdout.decode('latin1') if r.returncode == 0 else None
def mput(img, src, dst):
    subprocess.run(['mcopy', '-o', '-i', f'{img}@@{OFF}', src, '::' + dst], check=True, env=MT)
def mmd(img, d):
    subprocess.run(['mmd', '-i', f'{img}@@{OFF}', '::' + d], env=MT, capture_output=True)
def mdir(img, d):
    r = subprocess.run(['mdir', '-b', '-i', f'{img}@@{OFF}', '::' + d], capture_output=True, env=MT)
    return r.stdout.decode('latin1')
def screen():
    """80x25 text screen from B800 (DOS programs)"""
    s.settimeout(1.0); s.sendall(b'xp /2000xh 0xb8000\n'); time.sleep(1.0)
    data = drain(); s.settimeout(0.03)
    w = []
    for line in data.decode('latin1').splitlines():
        if ':' in line and line.strip()[:2] in ('00', 'b8'):
            w += [int(x, 16) for x in line.split(':', 1)[1].split() if x.startswith('0x')]
    t = bytes(x & 0xff for x in w).decode('cp437')
    return [t[r * 80:(r + 1) * 80] for r in range(25)]
