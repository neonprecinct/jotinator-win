#!/usr/bin/env python3
"""SETUPART.PY - original art for the Jotinator for Windows Setup program.
Writes SETUPART.BMP (16 colours, three 32x32 setup-type pictures on button grey:
Typical, Complete, Custom) and SETUP.ICO (32x32, 16 colours).  Needs Pillow; uses MKART.PY."""
import os, importlib.machinery, importlib.util
_l = importlib.machinery.SourceFileLoader('mkart', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'MKART.PY'))
_m = importlib.util.module_from_spec(importlib.util.spec_from_loader('mkart', _l)); _l.exec_module(_m)
globals().update({k: v for k, v in vars(_m).items() if not k.startswith('__')})

def on_grey(c):
    return [[SIL if v == T else v for v in row] for row in c]

def monitor(d, x=2, y=3):
    d.rectangle([x, y, x+21, y+16], fill=SIL, outline=K)          # case
    d.rectangle([x+2, y+2, x+19, y+13], fill=NAV, outline=K)      # screen
    d.rectangle([x+8, y+17, x+13, y+19], fill=GRY, outline=K)     # neck
    d.rectangle([x+3, y+20, x+18, y+22], fill=SIL, outline=K)     # foot
    d.line([(x+1, y+1), (x+20, y+1)], fill=WHT)

def page_on_screen(d, x, y):
    d.rectangle([x, y, x+8, y+9], fill=WHT)
    for k in (2, 4, 6):
        d.line([(x+1, y+k), (x+7, y+k)], fill=GRY)
    d.line([(x+1, y+8), (x+5, y+8)], fill=BLU)

def notebook(d, x, y, cover=NAV):
    d.rectangle([x, y, x+11, y+14], fill=cover, outline=K)
    d.rectangle([x+3, y+1, x+10, y+13], fill=WHT, outline=K)
    for k in range(3, 13, 3):
        d.line([(x+5, y+k), (x+9, y+k)], fill=GRY)
    for k in range(2, 14, 3):
        d.point((x+1, y+k), fill=WHT)

def typical():
    c = canvas(32, 32)
    def f(d):
        monitor(d, 2, 3)
        page_on_screen(d, 6, 6)
        d.ellipse([16, 7, 20, 11], outline=RED)
        d.point((18, 9), fill=RED)
        notebook(d, 19, 15)
    draw(c, f)
    return on_grey(c)

def complete():
    c = canvas(32, 32)
    def f(d):
        monitor(d, 1, 2)
        page_on_screen(d, 5, 5)
        notebook(d, 12, 15, MAR)
        notebook(d, 16, 13, TEA)
        notebook(d, 20, 11, NAV)
        d.rectangle([24, 1, 30, 7], fill=YEL, outline=K)           # "all" star badge
        d.line([(25, 4), (29, 4)], fill=RED); d.line([(27, 2), (27, 6)], fill=RED)
    draw(c, f)
    return on_grey(c)

def custom():
    c = canvas(32, 32)
    def f(d):
        d.rectangle([5, 3, 24, 29], fill=OLV, outline=K)          # clipboard
        d.rectangle([7, 6, 22, 27], fill=WHT, outline=K)
        d.rectangle([11, 1, 18, 5], fill=GRY, outline=K)
        for i, y in enumerate((9, 15, 21)):
            d.rectangle([9, y, 13, y+4], fill=WHT, outline=K)
            if i != 1:
                d.line([(10, y+2), (11, y+3), (13, y)], fill=GRN, width=1)
            d.line([(15, y+2), (20, y+2)], fill=GRY)
        d.line([(21, 28), (29, 14)], fill=YEL, width=3)            # pencil
        d.line([(20, 30), (21, 28)], fill=K, width=2)
        d.line([(28, 13), (30, 15)], fill=RED, width=2)
    draw(c, f)
    return on_grey(c)

def setup_icon():
    c = canvas(32, 32)
    def f(d):
        d.polygon([(2, 2), (27, 2), (29, 4), (29, 29), (2, 29)], fill=NAV, outline=K)   # floppy
        d.rectangle([8, 2, 23, 11], fill=SIL, outline=K)
        d.rectangle([18, 4, 21, 9], fill=NAV)
        d.rectangle([6, 15, 25, 29], fill=WHT, outline=K)
        d.line([(8, 18), (23, 18)], fill=BLU)
        d.ellipse([10, 16, 26, 31], outline=RED, width=2)
        d.ellipse([15, 21, 21, 27], outline=RED)
        d.line([(18, 14), (18, 20)], fill=RED); d.line([(9, 24), (14, 24)], fill=RED)
        d.rectangle([17, 23, 19, 25], fill=RED)
    draw(c, f)
    return c

if __name__ == '__main__':
    imgs = [typical(), complete(), custom()]
    strip = [sum((im[y] for im in imgs), []) for y in range(32)]
    write_bmp4('SETUPART.BMP', strip)
    write_ico('SETUP.ICO', setup_icon())
    import sys
    if len(sys.argv) > 1:
        def preview(c, path, scale):
            im = Image.new('RGB', (len(c[0]), len(c)))
            im.putdata([(255, 0, 255) if v == T else PAL[v] for row in c for v in row])
            im.resize((len(c[0]) * scale, len(c) * scale), Image.NEAREST).save(path)
        preview(strip, sys.argv[1] + '/setupart-preview.png', 6)
        preview(setup_icon(), sys.argv[1] + '/setupicon-preview.png', 8)
