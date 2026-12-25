"""storeicon.py - the Apex Store's icon for ApexOS Touch (a flat green shopping bag, Windows 8's spirit) and ApexOS 15
(a flat bag in the accent blue with a white handle cut-out, Windows 10's spirit) - ApexOS's own drawings, with ApexOS's
own emblem on the bag (a white star), not Microsoft's."""
from PIL import Image, ImageDraw
import math

N = 256


def _star(d, cx, cy, ro, ri, col):
    pts = []
    for k in range(10):
        a = k * math.pi / 5
        r = ro if k % 2 == 0 else ri
        pts.append((cx + r * math.sin(a), cy - r * math.cos(a)))
    d.polygon(pts, fill=col)


def store(style):
    im = Image.new('RGBA', (N, N), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    if style == 'touch':
        body, handle = (0, 138, 0, 255), (0, 104, 0, 255)
        d.arc((80, 22, 176, 118), 180, 360, fill=handle, width=16)
        d.line((88, 70, 88, 96), fill=handle, width=16); d.line((168, 70, 168, 96), fill=handle, width=16)
        d.polygon([(34, 84), (222, 84), (210, 234), (46, 234)], fill=body)
        d.polygon([(34, 84), (222, 84), (220, 104), (36, 104)], fill=(30, 160, 30, 255))
    else:
        body, handle = (0, 120, 215, 255), (0, 90, 170, 255)
        d.rectangle((28, 76, 228, 232), fill=body)
        d.arc((84, 20, 172, 108), 180, 360, fill=handle, width=14)
        d.rectangle((84, 62, 98, 84), fill=handle); d.rectangle((158, 62, 172, 84), fill=handle)
    _star(d, 128, 162, 46, 20, (255, 255, 255, 255))
    return im
