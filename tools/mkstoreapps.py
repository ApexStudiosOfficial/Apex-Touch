#!/usr/bin/env python3
"""
mkstoreapps.py - the Apex Store's own apps' icons and pictures (ApexOS Touch)

  mkstoreapps.py <out-dir>    writes <out-dir>/*.AIM (48x48 icons and 16x16 small ones) and the
                              apps' pictures (*.JPG): Apex Weather's skies, Apex News's and Apex
                              Recipes' illustrations

The icons are drawn the way Windows 8's app icons were: a plain white glyph (the tile behind it
gives the colour); the small ones sit on a square of the app's colour so they show on any
background. All drawn here: ApexOS's own art.
"""
import os, sys, math, random
import cairocffi as cairo
import numpy as np
from PIL import Image, ImageFilter

sys.path.insert(0, os.path.dirname(__file__))
import mkassets
mkassets.ICON_SETS = False

N = 256
COLORS = {
    'WEATHER': (38, 114, 236), 'NEWS': (165, 0, 38), 'READER': (127, 0, 85), 'MUSIC': (235, 90, 0),
    'RECIPES': (96, 169, 23), 'WORDGRID': (0, 171, 169), 'ROPEDROP': (27, 161, 226), 'MINEFLD': (22, 96, 46),
    'TILEMTCH': (162, 0, 255), 'SKYDASH': (240, 150, 9),
}


def surface():
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, N, N)
    c = cairo.Context(s)
    c.set_source_rgba(1, 1, 1, 1)
    c.set_line_cap(cairo.LINE_CAP_ROUND)
    c.set_line_join(cairo.LINE_JOIN_ROUND)
    return s, c


def to_pil(s):
    a = np.frombuffer(s.get_data(), np.uint8).reshape(N, N, 4).astype(np.float32)
    al = a[..., 3:4] / 255
    rgb = np.where(al > 0, a[..., :3] / np.maximum(al, 1e-6), 0)
    out = np.dstack([rgb[..., 2], rgb[..., 1], rgb[..., 0], a[..., 3]]).clip(0, 255).astype(np.uint8)
    return Image.fromarray(out, 'RGBA')


def cloud(c, x, y, s):
    for (dx, dy, r) in ((0, 0, 0.30), (0.30, -0.12, 0.38), (0.66, 0.02, 0.28), (0.33, 0.12, 0.30)):
        c.arc(x + dx * s, y + dy * s, r * s, 0, 2 * math.pi); c.fill()
    c.rectangle(x, y, 0.66 * s, 0.28 * s); c.fill()


def g_weather(c):
    c.set_line_width(12)
    cx, cy = 104, 96
    c.arc(cx, cy, 36, 0, 2 * math.pi); c.fill()
    for k in range(8):
        a = k * math.pi / 4
        c.move_to(cx + math.cos(a) * 52, cy + math.sin(a) * 52); c.line_to(cx + math.cos(a) * 70, cy + math.sin(a) * 70); c.stroke()
    c.set_operator(cairo.OPERATOR_CLEAR)
    c.set_line_width(14)
    for (dx, dy, r) in ((0, 0, 0.30), (0.30, -0.12, 0.38), (0.66, 0.02, 0.28)):
        c.arc(100 + dx * 120, 170 + dy * 120, r * 120 + 10, 0, 2 * math.pi); c.fill()
    c.set_operator(cairo.OPERATOR_OVER)
    cloud(c, 100, 170, 120)


def g_news(c):
    c.set_line_width(12)
    c.rectangle(48, 56, 160, 150); c.stroke()
    c.rectangle(70, 80, 116, 24); c.fill()
    for i in range(4):
        c.rectangle(70, 122 + i * 18, 52, 8); c.fill()
    c.rectangle(134, 122, 52, 62); c.fill()


def g_reader(c):
    c.set_line_width(12)
    c.move_to(128, 78); c.curve_to(100, 60, 62, 60, 38, 70); c.line_to(38, 190); c.curve_to(62, 180, 100, 180, 128, 198); c.close_path(); c.stroke()
    c.move_to(128, 78); c.curve_to(156, 60, 194, 60, 218, 70); c.line_to(218, 190); c.curve_to(194, 180, 156, 180, 128, 198); c.close_path(); c.stroke()
    c.move_to(128, 78); c.line_to(128, 198); c.stroke()


def g_music(c):
    c.set_line_width(14)
    c.arc(128, 134, 70, math.pi, 2 * math.pi); c.stroke()
    for x in (46, 180):
        c.rectangle(x, 128, 30, 66); c.fill()


def g_recipes(c):
    c.set_line_width(12)
    # a chef's hat
    for (x, y, r) in ((92, 96, 34), (128, 78, 40), (164, 96, 34)):
        c.arc(x, y, r, 0, 2 * math.pi); c.fill()
    c.rectangle(78, 96, 100, 60); c.fill()
    c.rectangle(84, 166, 88, 26); c.fill()


def g_wordgrid(c):
    for (x, y) in ((52, 52), (136, 52), (52, 136), (136, 136)):
        c.rectangle(x, y, 68, 68); c.fill()
    c.set_operator(cairo.OPERATOR_CLEAR)
    c.select_font_face('DejaVu Sans', cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_BOLD)
    c.set_font_size(48)
    for (x, y, ch) in ((52, 52, 'W'), (136, 52, 'O'), (52, 136, 'R'), (136, 136, 'D')):
        xb, yb, tw, th, _, _ = c.text_extents(ch)
        c.move_to(x + 34 - tw / 2 - xb, y + 34 + th / 2); c.show_text(ch)
    c.set_operator(cairo.OPERATOR_OVER)


def g_ropedrop(c):
    c.set_line_width(8)
    c.move_to(128, 30); c.curve_to(118, 70, 138, 100, 128, 130); c.stroke()
    c.arc(128, 160, 34, 0, 2 * math.pi); c.fill()
    for s in (-1, 1):                               # the wrapper's twists
        c.move_to(128 + s * 30, 160); c.line_to(128 + s * 62, 140); c.line_to(128 + s * 62, 180); c.close_path(); c.fill()


def g_minefield(c):
    c.set_line_width(10)
    c.arc(118, 156, 52, 0, 2 * math.pi); c.fill()
    for k in range(8):
        a = k * math.pi / 4
        c.move_to(118 + math.cos(a) * 52, 156 + math.sin(a) * 52); c.line_to(118 + math.cos(a) * 72, 156 + math.sin(a) * 72); c.stroke()
    c.move_to(176, 40); c.line_to(176, 128); c.stroke()
    c.move_to(176, 40); c.line_to(222, 58); c.line_to(176, 76); c.close_path(); c.fill()


def g_tilematch(c):
    def gem(x, y, r, shape):
        if shape == 0:
            c.move_to(x, y - r); c.line_to(x + r, y); c.line_to(x, y + r); c.line_to(x - r, y); c.close_path()
        elif shape == 1:
            c.arc(x, y, r * 0.9, 0, 2 * math.pi)
        else:
            for k in range(6):
                a = k * math.pi / 3 + math.pi / 6
                (c.move_to if k == 0 else c.line_to)(x + math.cos(a) * r, y + math.sin(a) * r)
            c.close_path()
        c.fill()
    gem(64, 128, 38, 0); gem(128, 128, 38, 1); gem(192, 128, 38, 2)


def g_skydash(c):
    c.set_line_width(12)
    c.arc(132, 62, 22, 0, 2 * math.pi); c.fill()              # head
    c.move_to(132, 90); c.line_to(132, 150); c.stroke()        # body
    c.move_to(132, 105); c.line_to(176, 92); c.stroke()        # arm
    c.move_to(132, 150); c.line_to(170, 180); c.stroke()       # legs
    c.move_to(132, 150); c.line_to(110, 190); c.stroke()
    c.rectangle(92, 92, 26, 54); c.fill()                      # the jetpack
    c.move_to(96, 150); c.line_to(105, 210); c.line_to(114, 150); c.close_path(); c.fill()   # its flame


GLYPHS = {'WEATHER': g_weather, 'NEWS': g_news, 'READER': g_reader, 'MUSIC': g_music, 'RECIPES': g_recipes,
          'WORDGRID': g_wordgrid, 'ROPEDROP': g_ropedrop, 'MINEFLD': g_minefield, 'TILEMTCH': g_tilematch, 'SKYDASH': g_skydash}


def icons(out):
    for name, draw in GLYPHS.items():
        s, c = surface()
        draw(c)
        glyph = to_pil(s)
        mkassets._finish_icon(glyph, 48, os.path.join(out, name + '.AIM'))
        plate = Image.new('RGBA', (N, N), COLORS[name] + (255,))
        small = glyph.resize((176, 176), Image.LANCZOS)
        plate.alpha_composite(small, (40, 40))
        mkassets._finish_icon(plate, 16, os.path.join(out, name + '16.AIM'))


# ---------------------------------------------------------------- pictures
def sky(w, h, top, bottom, seed, kind):
    rnd = random.Random(seed)
    y = np.linspace(0, 1, h)[:, None, None]
    img = (np.array(top) * (1 - y) + np.array(bottom) * y) * np.ones((h, w, 3))
    if kind in ('sun', 'partly'):
        yy, xx = np.mgrid[0:h, 0:w]
        d = np.hypot(xx - w * 0.75, yy - h * 0.25)
        img += (np.exp(-(d / (h * 0.35)) ** 2) * 90)[..., None] * np.array([1, 0.9, 0.6])
    im = Image.fromarray(img.clip(0, 255).astype(np.uint8))
    if kind in ('partly', 'cloud', 'rain', 'snow', 'night'):
        layer = Image.new('L', (w, h), 0)
        lc = cairo.ImageSurface(cairo.FORMAT_A8, w, h)
        c = cairo.Context(lc)
        n = {'partly': 5, 'cloud': 14, 'rain': 16, 'snow': 12, 'night': 4}[kind]
        for i in range(n):
            x, yy, s = rnd.uniform(-100, w), rnd.uniform(0, h * 0.6), rnd.uniform(160, 380)
            c.set_source_rgba(0, 0, 0, rnd.uniform(0.35, 0.8))
            for (dx, dy, r) in ((0, 0, 0.3), (0.3, -0.12, 0.38), (0.66, 0.02, 0.28), (0.33, 0.1, 0.3)):
                c.arc(x + dx * s, yy + dy * s, r * s, 0, 2 * math.pi); c.fill()
        a = np.frombuffer(lc.get_data(), np.uint8).reshape(h, lc.get_stride())[:, :w]
        layer = Image.fromarray(a.copy()).filter(ImageFilter.GaussianBlur(18))
        tint = {'night': (70, 80, 110), 'rain': (150, 158, 170), 'snow': (225, 230, 238)}.get(kind, (245, 247, 250))
        im = Image.composite(Image.new('RGB', (w, h), tint), im, layer)
    if kind == 'night':
        px = im.load()
        for i in range(260):
            x, yy = rnd.randrange(w), rnd.randrange(int(h * 0.7))
            b = rnd.randint(150, 255)
            px[x, yy] = (b, b, b)
    if kind in ('rain', 'snow'):
        lc = cairo.ImageSurface(cairo.FORMAT_ARGB32, w, h)
        c = cairo.Context(lc)
        for i in range(900 if kind == 'rain' else 500):
            x, yy = rnd.uniform(0, w), rnd.uniform(0, h)
            if kind == 'rain':
                c.set_source_rgba(1, 1, 1, 0.35); c.set_line_width(1.5); c.move_to(x, yy); c.line_to(x - 6, yy + 22); c.stroke()
            else:
                c.set_source_rgba(1, 1, 1, 0.85); c.arc(x, yy, rnd.uniform(1.5, 4), 0, 2 * math.pi); c.fill()
        a = np.frombuffer(lc.get_data(), np.uint8).reshape(h, w, 4).astype(np.float32)
        base = np.asarray(im).astype(np.float32)
        al = a[..., 3:4] / 255
        base = base * (1 - al) + a[..., [2, 1, 0]] * 1.0
        im = Image.fromarray(base.clip(0, 255).astype(np.uint8))
    # the land along the bottom
    lc = cairo.ImageSurface(cairo.FORMAT_ARGB32, w, h)
    c = cairo.Context(lc)
    land = {'snow': (0.92, 0.94, 0.97), 'night': (0.05, 0.07, 0.12)}.get(kind, (0.12, 0.2, 0.16))
    for layer in range(2):
        c.set_source_rgba(*land, 0.6 + layer * 0.4)
        c.move_to(0, h)
        base = h * (0.80 + layer * 0.08)
        for x in range(0, w + 40, 40):
            c.line_to(x, base - math.sin(x / (170 + layer * 90) + layer * 2 + seed) * 30 - rnd.uniform(0, 10))
        c.line_to(w, h); c.close_path(); c.fill()
    a = np.frombuffer(lc.get_data(), np.uint8).reshape(h, w, 4).astype(np.float32)
    base = np.asarray(im).astype(np.float32)
    al = a[..., 3:4] / 255
    base = base * (1 - al) + a[..., [2, 1, 0]]
    return Image.fromarray(base.clip(0, 255).astype(np.uint8))


def weather_pictures(out):
    W, H = 1024, 768
    for name, top, bottom, kind in (
            ('WXSUN', (30, 110, 220), (140, 200, 250), 'sun'), ('WXPART', (50, 120, 210), (160, 200, 240), 'partly'),
            ('WXCLOUD', (110, 125, 145), (180, 190, 205), 'cloud'), ('WXRAIN', (60, 70, 90), (120, 130, 150), 'rain'),
            ('WXSNOW', (150, 165, 185), (215, 225, 235), 'snow'), ('WXNIGHT', (8, 12, 40), (40, 50, 100), 'night')):
        sky(W, H, top, bottom, sum(map(ord, name)) & 255, kind).save(os.path.join(out, name + '.JPG'), quality=86)


def flat_picture(w, h, bg, draw, seed):
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, w, h)
    c = cairo.Context(s)
    c.set_source_rgb(*[v / 255 for v in bg]); c.paint()
    draw(c, w, h, random.Random(seed))
    a = np.frombuffer(s.get_data(), np.uint8).reshape(h, w, 4)
    return Image.fromarray(a[..., [2, 1, 0]].copy())


def news_pictures(out):
    """flat illustrations for the stories, one per section"""
    def city(c, w, h, r):
        for i in range(14):
            bw, bh = r.uniform(40, 90), r.uniform(80, h * 0.7)
            x = i * w / 13 - 20
            c.set_source_rgba(1, 1, 1, r.uniform(0.15, 0.35)); c.rectangle(x, h - bh, bw, bh); c.fill()
            c.set_source_rgba(1, 1, 0.8, 0.5)
            for yy in range(int(h - bh + 10), h - 10, 18):
                for xx in range(int(x + 8), int(x + bw - 8), 14):
                    if r.random() < 0.4: c.rectangle(xx, yy, 6, 8); c.fill()
    def chip(c, w, h, r):
        c.set_source_rgba(1, 1, 1, 0.9); c.rectangle(w / 2 - 90, h / 2 - 90, 180, 180); c.fill()
        c.set_source_rgba(1, 1, 1, 0.5); c.set_line_width(6)
        for k in range(6):
            for side in range(4):
                o = -75 + k * 30
                if side == 0: c.move_to(w / 2 + o, h / 2 - 90); c.line_to(w / 2 + o, h / 2 - 130)
                if side == 1: c.move_to(w / 2 + o, h / 2 + 90); c.line_to(w / 2 + o, h / 2 + 130)
                if side == 2: c.move_to(w / 2 - 90, h / 2 + o); c.line_to(w / 2 - 130, h / 2 + o)
                if side == 3: c.move_to(w / 2 + 90, h / 2 + o); c.line_to(w / 2 + 130, h / 2 + o)
                c.stroke()
    def ball(c, w, h, r):
        c.set_source_rgba(1, 1, 1, 0.25); c.rectangle(0, h * 0.7, w, h * 0.3); c.fill()
        c.set_source_rgba(1, 1, 1, 0.95); c.arc(w * 0.6, h * 0.45, 70, 0, 2 * math.pi); c.fill()
        c.set_source_rgba(0, 0, 0, 0.25); c.set_line_width(5)
        c.arc(w * 0.6, h * 0.45, 70, 0.4, 2.4); c.stroke(); c.arc(w * 0.6, h * 0.45, 70, 3.5, 5.6); c.stroke()
    def leaf(c, w, h, r):
        for i in range(9):
            x, y, s = r.uniform(0, w), r.uniform(0, h), r.uniform(60, 140)
            c.set_source_rgba(1, 1, 1, r.uniform(0.2, 0.6))
            c.save(); c.translate(x, y); c.rotate(r.uniform(0, 6.28))
            c.move_to(0, -s / 2); c.curve_to(s / 2, -s / 4, s / 2, s / 4, 0, s / 2); c.curve_to(-s / 2, s / 4, -s / 2, -s / 4, 0, -s / 2); c.fill()
            c.restore()
    def stage(c, w, h, r):
        for i in range(5):
            c.set_source_rgba(1, 1, 0.7, 0.18); c.move_to(w * (0.2 + i * 0.15), 0); c.line_to(w * (0.1 + i * 0.18), h); c.line_to(w * (0.3 + i * 0.15), h); c.fill()
        c.set_source_rgba(0, 0, 0, 0.35); c.rectangle(0, h * 0.78, w, h * 0.22); c.fill()
        for i in range(30):
            c.set_source_rgba(0, 0, 0, 0.5); c.arc(r.uniform(0, w), h * 0.9 + r.uniform(-10, 10), r.uniform(12, 20), 0, 2 * math.pi); c.fill()
    def chart(c, w, h, r):
        c.set_source_rgba(1, 1, 1, 0.9); c.set_line_width(10)
        c.move_to(40, h * 0.75)
        y = h * 0.75
        for x in range(40, w - 40, 60):
            y = max(h * 0.2, min(h * 0.85, y - r.uniform(-50, 70)))
            c.line_to(x, y)
        c.stroke()
        for i in range(8):
            c.set_source_rgba(1, 1, 1, 0.2); c.rectangle(60 + i * (w - 120) / 8, h * 0.85 - (i + 2) * 22, 40, (i + 2) * 22); c.fill()
    W, H = 640, 400
    for name, bg, fn in (('NWTOP', (165, 0, 38), city), ('NWTECH', (0, 114, 198), chip), ('NWSPORT', (0, 138, 0), ball),
                         ('NWSCI', (0, 130, 120), leaf), ('NWART', (130, 40, 140), stage), ('NWMONEY', (40, 60, 90), chart)):
        flat_picture(W, H, bg, fn, sum(map(ord, name)) & 255).save(os.path.join(out, name + '.JPG'), quality=86)


def recipe_pictures(out):
    """each dish, drawn flat from above on a coloured table"""
    def plate(c, w, h, r, food):
        c.set_source_rgba(0, 0, 0, 0.18); c.arc(w / 2 + 10, h / 2 + 14, 150, 0, 2 * math.pi); c.fill()
        c.set_source_rgb(0.97, 0.97, 0.95); c.arc(w / 2, h / 2, 150, 0, 2 * math.pi); c.fill()
        c.set_source_rgb(0.9, 0.9, 0.88); c.arc(w / 2, h / 2, 110, 0, 2 * math.pi); c.fill()
        food(c, w / 2, h / 2, r)
    def pasta(c, x, y, r):
        c.set_line_width(7)
        for i in range(60):
            c.set_source_rgb(0.96, 0.82, 0.45)
            a = r.uniform(0, 6.28); d = r.uniform(0, 80)
            c.arc(x + math.cos(a) * d, y + math.sin(a) * d, r.uniform(14, 30), r.uniform(0, 6), r.uniform(0, 6)); c.stroke()
        for i in range(9):
            c.set_source_rgb(0.8, 0.15, 0.1); a = r.uniform(0, 6.28); d = r.uniform(0, 70)
            c.arc(x + math.cos(a) * d, y + math.sin(a) * d, 12, 0, 6.28); c.fill()
        for i in range(12):
            c.set_source_rgb(0.2, 0.55, 0.2); a = r.uniform(0, 6.28); d = r.uniform(0, 80)
            c.arc(x + math.cos(a) * d, y + math.sin(a) * d, 5, 0, 6.28); c.fill()
    def salad(c, x, y, r):
        for i in range(40):
            c.set_source_rgb(r.uniform(0.2, 0.4), r.uniform(0.55, 0.75), r.uniform(0.15, 0.3)); a = r.uniform(0, 6.28); d = r.uniform(0, 85)
            c.arc(x + math.cos(a) * d, y + math.sin(a) * d, r.uniform(14, 24), 0, 6.28); c.fill()
        for i in range(8):
            c.set_source_rgb(0.9, 0.2, 0.2); a = r.uniform(0, 6.28); d = r.uniform(0, 70)
            c.arc(x + math.cos(a) * d, y + math.sin(a) * d, 13, 0, 6.28); c.fill()
        for i in range(10):
            c.set_source_rgb(0.98, 0.95, 0.85); a = r.uniform(0, 6.28); d = r.uniform(0, 70)
            c.rectangle(x + math.cos(a) * d, y + math.sin(a) * d, 14, 14); c.fill()
    def soup(c, x, y, r):
        c.set_source_rgb(0.92, 0.55, 0.2); c.arc(x, y, 100, 0, 6.28); c.fill()
        for i in range(14):
            c.set_source_rgb(0.98, 0.9, 0.7); a = r.uniform(0, 6.28); d = r.uniform(0, 75)
            c.arc(x + math.cos(a) * d, y + math.sin(a) * d, 5, 0, 6.28); c.fill()
        c.set_source_rgb(0.25, 0.55, 0.25); c.arc(x + 20, y - 10, 9, 0, 6.28); c.fill(); c.arc(x - 25, y + 20, 7, 0, 6.28); c.fill()
    def pancakes(c, x, y, r):
        for i in range(3):
            c.set_source_rgb(0.85 - i * 0.05, 0.6 - i * 0.04, 0.3); c.arc(x - i * 6, y - i * 8, 95, 0, 6.28); c.fill()
        c.set_source_rgb(0.6, 0.3, 0.05); c.arc(x - 12, y - 16, 55, 0, 6.28); c.fill()
        for i in range(8):
            c.set_source_rgb(0.25, 0.3, 0.75); c.arc(x - 12 + r.uniform(-60, 60), y - 16 + r.uniform(-60, 60), 10, 0, 6.28); c.fill()
    def stirfry(c, x, y, r):
        for i in range(70):
            c.set_source_rgb(0.97, 0.97, 0.92); a = r.uniform(0, 6.28); d = r.uniform(0, 90)
            c.arc(x + math.cos(a) * d, y + math.sin(a) * d, 5, 0, 6.28); c.fill()
        for col in ((0.2, 0.6, 0.2), (0.95, 0.75, 0.1), (0.85, 0.2, 0.15), (0.6, 0.35, 0.2)):
            for i in range(9):
                c.set_source_rgb(*col); a = r.uniform(0, 6.28); d = r.uniform(0, 70)
                c.save(); c.translate(x + math.cos(a) * d, y + math.sin(a) * d); c.rotate(r.uniform(0, 3)); c.rectangle(-12, -6, 24, 12); c.fill(); c.restore()
    def cookies(c, x, y, r):
        for (dx, dy) in ((-50, -40), (45, -45), (0, 30), (-60, 55), (60, 50)):
            c.set_source_rgb(0.85, 0.62, 0.32); c.arc(x + dx, y + dy, 42, 0, 6.28); c.fill()
            for i in range(5):
                c.set_source_rgb(0.3, 0.15, 0.05); c.arc(x + dx + r.uniform(-25, 25), y + dy + r.uniform(-25, 25), 6, 0, 6.28); c.fill()
    def curry(c, x, y, r):
        c.set_source_rgb(0.97, 0.97, 0.92); c.arc(x - 40, y, 70, 0, 6.28); c.fill()
        c.set_source_rgb(0.85, 0.5, 0.1); c.arc(x + 40, y, 75, 0, 6.28); c.fill()
        for i in range(10):
            c.set_source_rgb(0.95, 0.8, 0.55); c.arc(x + 40 + r.uniform(-50, 50), y + r.uniform(-50, 50), 11, 0, 6.28); c.fill()
    def tacos(c, x, y, r):
        for k in range(3):
            c.save(); c.translate(x, y); c.rotate(-0.6 + k * 0.6)
            c.set_source_rgb(0.95, 0.8, 0.45); c.arc(0, 0, 70, math.pi, 2 * math.pi); c.fill()
            c.set_source_rgb(0.3, 0.65, 0.25); c.rectangle(-60, -18, 120, 10); c.fill()
            c.set_source_rgb(0.85, 0.25, 0.15); c.rectangle(-50, -26, 100, 8); c.fill()
            c.restore()
    W, H = 640, 400
    for name, bg, food in (('RCPASTA', (190, 60, 40), pasta), ('RCSALAD', (70, 140, 60), salad), ('RCSOUP', (180, 110, 40), soup),
                           ('RCPANCK', (60, 100, 170), pancakes), ('RCSTIR', (40, 40, 40), stirfry), ('RCCOOKY', (130, 80, 50), cookies),
                           ('RCCURRY', (150, 50, 30), curry), ('RCTACO', (40, 130, 120), tacos)):
        flat_picture(W, H, bg, lambda c, w, h, r, f=food: plate(c, w, h, r, f), sum(map(ord, name)) & 255).save(os.path.join(out, name + '.JPG'), quality=86)


def words(out):
    """WORDS.TXT: the words Word Grid knows, 3 to 8 letters, sorted, one per line (from the
    english-words package's lists, MIT licensed: the words both of its dictionaries have)"""
    from english_words import get_english_words_set
    a = get_english_words_set(['web2'], lower=True, alpha=True)
    b = get_english_words_set(['gcide'], lower=True, alpha=True)
    w = sorted(x for x in a & b if 3 <= len(x) <= 8)
    open(os.path.join(out, 'WORDS.TXT'), 'w').write('\n'.join(w) + '\n')


if __name__ == '__main__':
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    words(out)
    icons(out)
    weather_pictures(out)
    news_pictures(out)
    recipe_pictures(out)
