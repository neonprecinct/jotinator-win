#!/usr/bin/env python3
"""MKART.PY - draws the Jotinator for Windows bitmaps and icon (original art).
Writes TOOLS.BMP (16-colour strip of 9 16x16 images), TOOLMASK.BMP (1-bit mask,
white = transparent) and JOTWIN.ICO (32x32, 16 colours).  Needs Pillow."""
import struct
from PIL import Image, ImageDraw

PAL = [(0,0,0),(128,0,0),(0,128,0),(128,128,0),(0,0,128),(128,0,128),(0,128,128),(192,192,192),
       (128,128,128),(255,0,0),(0,255,0),(255,255,0),(0,0,255),(255,0,255),(0,255,255),(255,255,255)]
K,MAR,GRN,OLV,NAV,PUR,TEA,SIL,GRY,RED,LIM,YEL,BLU,FUC,AQU,WHT = range(16)
T = 16   # transparent marker (not a palette entry)

def canvas(w=16, h=16):
    return [[T]*w for _ in range(h)]

def img_from(c):
    h, w = len(c), len(c[0])
    im = Image.new('L', (w, h)); im.putdata([v for row in c for v in row]); return im

def draw(c, fn):
    """run fn(ImageDraw) on a palette-index image, keep T where untouched"""
    h, w = len(c), len(c[0])
    im = Image.new('L', (w, h), T)
    im.putdata([v for row in c for v in row])
    fn(ImageDraw.Draw(im))
    d = list(im.getdata())
    for y in range(h):
        for x in range(w):
            c[y][x] = d[y*w+x]

def back():
    c = canvas()
    draw(c, lambda d: d.polygon([(1,7),(7,1),(7,4),(14,4),(14,10),(7,10),(7,13)], fill=GRY, outline=K))
    return c

def fwd():
    c = back()
    return [row[::-1] for row in c]

def page(small=False):
    c = canvas()
    def f(d):
        d.polygon([(2,0),(10,0),(14,4),(14,15),(2,15)], fill=WHT, outline=K)
        d.line([(10,0),(10,4),(14,4)], fill=K)
        for y in (6,8,10,12):
            d.line([(4,y),(12,y)], fill=GRY)
    draw(c, f)
    return c

def save():
    c = canvas()
    def f(d):
        d.rectangle([1,1,14,14], fill=NAV, outline=K)
        d.rectangle([4,1,11,6], fill=WHT, outline=K)
        d.rectangle([8,2,10,5], fill=NAV)
        d.rectangle([3,9,12,14], fill=SIL, outline=K)
        d.point([(2,13),(13,13)], fill=K)
    draw(c, f)
    return c

def search():
    c = canvas()
    def f(d):
        d.ellipse([1,1,10,10], fill=AQU, outline=K)
        d.ellipse([2,2,9,9], outline=K)
        d.point([(4,4),(5,4),(4,5)], fill=WHT)
        d.line([(9,9),(14,14)], fill=K, width=3)
    draw(c, f)
    return c

def today():
    c = canvas()
    def f(d):
        d.rectangle([1,2,14,15], fill=WHT, outline=K)
        d.rectangle([2,3,13,5], fill=RED)
        d.line([(4,0),(4,3)], fill=K); d.line([(11,0),(11,3)], fill=K)
        for y in (7,10,13):
            for x in (3,6,9,12):
                d.rectangle([x,y,x+1,y+1], fill=NAV if (x,y)!=(9,10) else RED)
    draw(c, f)
    return c

def folder(open_=False):
    c = canvas()
    def f(d):
        d.polygon([(1,3),(5,3),(6,4),(14,4),(14,14),(1,14)], fill=OLV, outline=K)
        if open_:
            d.polygon([(3,7),(15,7),(13,14),(1,14)], fill=YEL, outline=K)
        else:
            d.rectangle([1,6,14,14], fill=YEL, outline=K)
            d.line([(2,7),(13,7)], fill=WHT)
    draw(c, f)
    return c

def write_bmp4(path, c):
    h, w = len(c), len(c[0])
    rowb = ((w * 4 + 31) // 32) * 4
    data = b''
    for y in range(h - 1, -1, -1):
        row = [0 if v == T else v for v in c[y]]
        b = bytearray()
        for x in range(0, w, 2):
            b.append((row[x] << 4) | (row[x + 1] if x + 1 < w else 0))
        data += bytes(b) + b'\0' * (rowb - len(b))
    pal = b''.join(struct.pack('<BBBB', b_, g, r, 0) for (r, g, b_) in PAL)
    hdr = struct.pack('<IiiHHIIiiII', 40, w, h, 1, 4, 0, len(data), 0, 0, 16, 16)
    off = 14 + 40 + len(pal)
    open(path, 'wb').write(b'BM' + struct.pack('<IHHI', off + len(data), 0, 0, off) + hdr + pal + data)

def mask_rows(c):
    h, w = len(c), len(c[0])
    rowb = ((w + 31) // 32) * 4
    data = b''
    for y in range(h - 1, -1, -1):
        b = bytearray(rowb)
        for x in range(w):
            if c[y][x] == T: b[x // 8] |= 0x80 >> (x % 8)
        data += bytes(b)
    return data

def write_bmp1(path, c):
    h, w = len(c), len(c[0])
    data = mask_rows(c)
    pal = struct.pack('<BBBBBBBB', 0, 0, 0, 0, 255, 255, 255, 0)
    hdr = struct.pack('<IiiHHIIiiII', 40, w, h, 1, 1, 0, len(data), 0, 0, 2, 2)
    off = 14 + 40 + len(pal)
    open(path, 'wb').write(b'BM' + struct.pack('<IHHI', off + len(data), 0, 0, off) + hdr + pal + data)

def icon():
    c = canvas(32, 32)
    def f(d):
        # notebook: navy cover, white pages, spiral
        d.rectangle([5,3,26,29], fill=NAV, outline=K)
        d.rectangle([8,4,25,28], fill=WHT, outline=K)
        for y in range(6, 28, 4):
            d.line([(3,y),(7,y)], fill=SIL); d.point((3,y+1), fill=K)
        for y in range(9, 27, 3):
            d.line([(11,y),(22,y)], fill=SIL)
        # red target scope
        d.ellipse([12,12,30,30], outline=RED, width=2)
        d.ellipse([17,17,25,25], outline=RED)
        d.line([(21,10),(21,17)], fill=RED); d.line([(21,25),(21,31)], fill=RED)
        d.line([(10,21),(17,21)], fill=RED); d.line([(25,21),(31,21)], fill=RED)
        d.rectangle([20,20,22,22], fill=RED)
    draw(c, f)
    return c

def write_ico(path, c):
    h, w = len(c), len(c[0])
    rowb = ((w * 4 + 31) // 32) * 4
    xor = b''
    for y in range(h - 1, -1, -1):
        row = [0 if v == T else v for v in c[y]]
        b = bytearray(((row[x] << 4) | row[x + 1]) for x in range(0, w, 2))
        xor += bytes(b) + b'\0' * (rowb - len(b))
    andm = mask_rows(c)
    pal = b''.join(struct.pack('<BBBB', b_, g, r, 0) for (r, g, b_) in PAL)
    hdr = struct.pack('<IiiHHIIiiII', 40, w, h * 2, 1, 4, 0, len(xor) + len(andm), 0, 0, 0, 0)
    img = hdr + pal + xor + andm
    d = struct.pack('<HHH', 0, 1, 1) + struct.pack('<BBBBHHII', w, h, 16, 0, 0, 0, len(img), 22)
    open(path, 'wb').write(d + img)

if __name__ == '__main__':
    imgs = [back(), fwd(), page(), save(), search(), today(), folder(False), folder(True), page(True)]
    strip = [sum((im[y] for im in imgs), []) for y in range(16)]
    write_bmp4('TOOLS.BMP', strip)
    write_bmp1('TOOLMASK.BMP', strip)
    write_ico('JOTWIN.ICO', icon())
    # previews for the README / review
    def preview(c, path, scale):
        im = Image.new('RGB', (len(c[0]), len(c)))
        im.putdata([(255, 0, 255) if v == T else PAL[v] for row in c for v in row])
        im.resize((len(c[0]) * scale, len(c) * scale), Image.NEAREST).save(path)
    import sys
    if len(sys.argv) > 1:
        preview(strip, sys.argv[1] + '/tools-preview.png', 6)
        preview(icon(), sys.argv[1] + '/icon-preview.png', 8)
