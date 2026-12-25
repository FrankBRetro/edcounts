#!/usr/bin/env python3
"""Draws EdCounts' icons for the desktop: C_NAME.IMG in 16 colours, M_NAME.IMG in black and white. Needs Pillow.   tools/icons.py [sheet.png], in EdCounts' folder
Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE)"""
import struct, sys
from PIL import Image, ImageDraw
V = [0, 15, 1, 2, 4, 6, 3, 5, 7, 8, 9, 10, 12, 14, 11, 13]      # the VDI's colours in GEM's standard format
WHITE, BLACK, RED, GREEN, BLUE, CYAN, YELLOW, MAGENTA, GREY, DGREY, DRED, DGREEN, DBLUE, DCYAN, DYELLOW, DMAGENTA = range(16)


def new():
    im = Image.new('P', (32, 32), WHITE)
    return im, ImageDraw.Draw(im)


def pack(im, planes):
    b, wide = b'', (im.width + 7) // 8
    for y in range(im.height):
        for k in range(planes):
            r = [0] * wide
            for x in range(im.width):
                p = im.getpixel((x, y))
                if (V[p] if planes == 4 else p) >> k & 1:
                    r[x >> 3] |= 128 >> (x & 7)
            i = 0
            while i < wide:
                j = i
                if r[i] in (0, 255):
                    while j < wide and r[j] == r[i]:
                        j += 1
                    b += bytes([(128 if r[i] else 0) | (j - i)])
                else:
                    while j < wide and r[j] not in (0, 255):
                        j += 1
                    b += bytes([128, j - i] + r[i:j])
                i = j
    return struct.pack('>8H', 1, 8, planes, 2, 372, 372, im.width, im.height) + b


def mono(im, solid=False):
    o = Image.new('P', im.size, WHITE)
    for y in range(im.height):
        for x in range(im.width):
            p = im.getpixel((x, y))
            o.putpixel((x, y), 1 if (solid and p in (RED, GREEN)) or p in (BLACK, BLUE, DRED, DBLUE, DMAGENTA, DGREEN) or (p in (DGREY, RED, GREEN, DCYAN) and (x + y) & 1) else 0)
    return o


def paper(d):
    d.polygon([(5, 2), (20, 2), (26, 8), (26, 29), (5, 29)], fill=WHITE, outline=BLACK)
    d.line((6, 28, 25, 28), fill=GREY)
    d.line((25, 9, 25, 28), fill=GREY)
    d.polygon([(20, 2), (20, 8), (26, 8)], fill=GREY, outline=BLACK)


pics = {}
im, d = new(); paper(d)                         # a new entry
for y in (12, 16, 20):
    d.line((9, y, 17, y), fill=DGREY)
d.ellipse((15, 15, 30, 30), fill=GREEN, outline=BLACK)
d.rectangle((21, 18, 24, 27), fill=WHITE); d.rectangle((18, 21, 27, 24), fill=WHITE)
pics['ENTRY'] = im
im, d = new()                                   # the accounts: an open book
d.rectangle((1, 6, 30, 27), fill=DGREEN, outline=BLACK)
d.rectangle((3, 4, 15, 25), fill=WHITE, outline=BLACK); d.rectangle((16, 4, 28, 25), fill=WHITE, outline=BLACK)
for y in range(8, 24, 3):
    d.line((5, y, 11, y), fill=DGREY); d.line((18, y, 21, y), fill=DGREY); d.line((23, y, 26, y), fill=RED if y % 2 else BLUE)
pics['LEDGE'] = im
im, d = new()                                   # categories: cards with tabs
for x, y, c in ((8, 3, YELLOW), (5, 8, CYAN), (2, 13, GREEN)):
    d.rectangle((x + 2, y, x + 9, y + 4), fill=c, outline=BLACK); d.rectangle((x, y + 4, x + 21, y + 15), fill=c, outline=BLACK)
pics['CATS'] = im
im, d = new()                                   # a pie
d.ellipse((2, 4, 27, 29), fill=BLUE, outline=BLACK)
d.pieslice((2, 4, 27, 29), 0, 110, fill=GREEN, outline=BLACK); d.pieslice((2, 4, 27, 29), 110, 190, fill=YELLOW, outline=BLACK)
d.pieslice((2, 4, 27, 29), 270, 360, fill=WHITE, outline=WHITE); d.pieslice((5, 1, 30, 26), 270, 360, fill=RED, outline=BLACK)
pics['PIE'] = im
im, d = new()                                   # bars, with a budget
d.line((3, 2, 3, 29), fill=BLACK); d.line((3, 29, 30, 29), fill=BLACK)
for y, w, c in ((4, 16, BLUE), (12, 24, RED), (20, 11, GREEN)):
    d.rectangle((4, y, 4 + w, y + 5), fill=c, outline=BLACK)
d.line((22, 2, 22, 28), fill=BLACK)
pics['BARS'] = im
im, d = new()                                   # month by month
d.line((3, 2, 3, 29), fill=BLACK); d.line((3, 29, 30, 29), fill=BLACK)
for x, h, k in ((5, 12, 5), (12, 16, 8), (19, 10, 4), (26, 20, 9)):
    d.rectangle((x, 29 - h, x + 4, 29), fill=BLUE, outline=BLACK); d.rectangle((x, 29 - k, x + 4, 29), fill=GREEN, outline=BLACK)
d.line((6, 10, 14, 7, 21, 9, 29, 3), fill=RED, width=2)
pics['MONTH'] = im
im, d = new()                                   # the summary
d.rectangle((3, 4, 28, 27), fill=WHITE, outline=BLACK); d.rectangle((3, 4, 28, 9), fill=BLUE, outline=BLACK)
for y in (14, 18, 22):
    d.line((4, y, 27, y), fill=GREY); d.line((6, y - 2, 13, y - 2), fill=DGREY); d.line((20, y - 2, 25, y - 2), fill=RED)
d.line((16, 10, 16, 26), fill=GREY); d.line((18, 25, 26, 25), fill=BLACK)
pics['TABLE'] = im
im, d = new()                                   # open
d.rectangle((3, 6, 13, 10), fill=YELLOW, outline=BLACK); d.rectangle((3, 9, 26, 26), fill=YELLOW, outline=BLACK)
d.polygon([(3, 26), (8, 14), (30, 14), (26, 26)], fill=YELLOW, outline=BLACK); d.line((9, 15, 28, 15), fill=WHITE)
pics['OPEN'] = im

small = {}
for n, im in small.items():
    open('CA_%s.IMG' % n[:5], 'wb').write(pack(im, 4))
    open('MA_%s.IMG' % n[:5], 'wb').write(pack(mono(im, True), 1))
for n, im in pics.items():
    open('C_%s.IMG' % n, 'wb').write(pack(im, 4))
    open('M_%s.IMG' % n, 'wb').write(pack(mono(im), 1))
if len(sys.argv) > 1:
    pics.update(small)
    P = [(255, 255, 255), (0, 0, 0), (255, 0, 0), (0, 255, 0), (0, 0, 255), (0, 255, 255), (255, 255, 0), (255, 0, 255), (200, 200, 200), (128, 128, 128), (150, 0, 0), (0, 140, 0), (0, 0, 150), (0, 140, 140), (170, 150, 0), (150, 0, 150)]
    s = Image.new('RGB', (36 * len(pics), 72), (120, 170, 170))
    for i, im in enumerate(pics.values()):
        for k, q in enumerate((im, mono(im))):
            c = q.copy(); c.putpalette(sum(map(list, P), [])); s.paste(c.convert('RGB'), (36 * i + 2, 36 * k + 2))
    s.resize((s.width * 4, s.height * 4), 0).save(sys.argv[1])
