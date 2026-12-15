#!/usr/bin/env python3
"""Pre-generate the glyph overlay masks for VGamePadDesign buttons.

Writes res/glyphs/<name>.png: 128x128 8-bit grayscale (= coverage), ink centred.
  - text glyphs (letters, digits, labels) from Blinker Bold (OFL, modules/goost),
    all at one cap height so a row of buttons reads as one set; labels wider
    than the box are shrunk to fit;
  - symbols (cross, circle, square, triangle, arrows, plus, minus, menu, dot, home)
    drawn geometrically with round joins.
Everything is rendered at 8x and downsampled for anti-aliasing.

Run:  python3 -I tools/gen_glyph_masks.py   (then tools/gen_res.py to refresh the tables)
"""

import math
import os
import shutil

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
RES = os.path.join(HERE, "..", "res")
FONT = os.path.join(HERE, "..", "..", "..", "..", "goost", "main", "fonts", "blinker", "Blinker-Bold.ttf")
OUT = os.path.join(RES, "glyphs")

SIZE = 128
SS = 8  # supersampling
BIG = SIZE * SS
CAP = 0.62  # cap height as a fraction of SIZE
MAX_W = 0.90  # widest label as a fraction of SIZE
SYMBOL = 0.76  # symbol extent as a fraction of SIZE
STROKE = 0.115  # symbol stroke width as a fraction of SIZE

TEXT = [chr(c) for c in range(ord("A"), ord("Z") + 1)] + [str(d) for d in range(10)]
TEXT += ["L1", "R1", "L2", "R2", "L3", "R3", "LB", "RB", "LT", "RT", "ZL", "ZR", "SL", "SR"]
TEXT += ["START", "SELECT", "MENU", "BACK", "HOME", "OPTIONS", "SHARE", "VIEW", "OK", "GO", "FIRE", "JUMP", "RUN"]
SYMBOLS = [
    "cross",
    "circle",
    "square",
    "triangle",
    "up",
    "down",
    "left",
    "right",
    "plus",
    "minus",
    "menu",
    "dot",
    "home",
]


def finish(big):
    box = big.getbbox()
    if box is None:
        raise SystemExit("empty glyph")
    # centre the ink
    ink = big.crop(box)
    canvas = Image.new("L", (BIG, BIG), 0)
    canvas.paste(ink, ((BIG - ink.width) // 2, (BIG - ink.height) // 2))
    return canvas.resize((SIZE, SIZE), Image.LANCZOS)


def text_glyph(text):
    # Size the font so that "H" is CAP tall, then shrink if the label is too wide.
    probe = ImageFont.truetype(FONT, 400)
    b = probe.getbbox("H")
    px = int(400 * CAP * BIG / (b[3] - b[1]))
    font = ImageFont.truetype(FONT, px)
    w = font.getbbox(text)[2] - font.getbbox(text)[0]
    if w > MAX_W * BIG:
        font = ImageFont.truetype(FONT, int(px * MAX_W * BIG / w))
    big = Image.new("L", (BIG * 2, BIG * 2), 0)
    ImageDraw.Draw(big).text((BIG // 4, BIG // 2), text, font=font, fill=255)
    box = big.getbbox()
    ink = big.crop(box)
    if ink.width > BIG or ink.height > BIG:
        raise SystemExit("label too big: " + text)
    # The mask centres the ink; cap_dy is how far that ink centre sits below the
    # centre of the cap line (H top .. baseline), in mask pixels. Composing a label
    # from single characters shifts each by cap_dy so they share one baseline.
    h = font.getbbox("H")
    cap_mid = BIG // 2 + (h[1] + h[3]) / 2
    cap_dy = ((box[1] + box[3]) / 2 - cap_mid) / SS
    return finish(ink_canvas(ink)), cap_dy


def ink_canvas(ink):
    c = Image.new("L", (BIG, BIG), 0)
    c.paste(ink, ((BIG - ink.width) // 2, (BIG - ink.height) // 2))
    return c


def stroke_poly(d, pts, width, closed):
    if closed:
        pts = pts + [pts[0]]
    d.line(pts, fill=255, width=width, joint="curve")
    r = width / 2
    for x, y in pts:
        d.ellipse((x - r, y - r, x + r, y + r), fill=255)


def symbol_glyph(name):
    big = Image.new("L", (BIG, BIG), 0)
    d = ImageDraw.Draw(big)
    c = BIG / 2
    e = SYMBOL * BIG / 2  # half extent
    w = int(STROKE * BIG)
    h = e - w / 2  # stroked shapes: keep the outer edge at the extent
    if name == "cross":
        k = h * 0.86
        stroke_poly(d, [(c - k, c - k), (c + k, c + k)], w, False)
        stroke_poly(d, [(c - k, c + k), (c + k, c - k)], w, False)
    elif name == "circle":
        d.ellipse((c - e, c - e, c + e, c + e), fill=255)
        d.ellipse((c - e + w, c - e + w, c + e - w, c + e - w), fill=0)
    elif name == "square":
        k = h * 0.84
        stroke_poly(d, [(c - k, c - k), (c + k, c - k), (c + k, c + k), (c - k, c + k)], w, True)
    elif name == "triangle":
        pts = [
            (c + h * 1.12 * math.cos(a), c + h * 0.18 + h * 1.12 * math.sin(a))
            for a in (-math.pi / 2, math.pi / 6, 5 * math.pi / 6)
        ]
        stroke_poly(d, pts, w, True)
    elif name in ("up", "down", "left", "right"):
        rot = {"up": 0, "right": 90, "down": 180, "left": 270}[name]
        pts = [(0, -h), (h * 0.95, h * 0.55), (-h * 0.95, h * 0.55)]
        a = math.radians(rot)
        pts = [(c + x * math.cos(a) - y * math.sin(a), c + h * 0.0 + x * math.sin(a) + y * math.cos(a)) for x, y in pts]
        d.polygon(pts, fill=255)
        stroke_poly(d, pts, int(w * 0.6), True)
    elif name == "plus":
        stroke_poly(d, [(c, c - h), (c, c + h)], w, False)
        stroke_poly(d, [(c - h, c), (c + h, c)], w, False)
    elif name == "minus":
        stroke_poly(d, [(c - h, c), (c + h, c)], w, False)
    elif name == "menu":
        for dy in (-0.62, 0, 0.62):
            stroke_poly(d, [(c - h, c + dy * h), (c + h, c + dy * h)], int(w * 0.85), False)
    elif name == "dot":
        k = e * 0.55
        d.ellipse((c - k, c - k, c + k, c + k), fill=255)
    elif name == "home":
        roof = [(c - h, c - h * 0.05), (c, c - h), (c + h, c - h * 0.05)]
        stroke_poly(d, roof, w, False)
        body = [(c - h * 0.66, c - h * 0.2), (c - h * 0.66, c + h), (c + h * 0.66, c + h), (c + h * 0.66, c - h * 0.2)]
        stroke_poly(d, body, w, False)
    else:
        raise SystemExit("unknown symbol " + name)
    return finish(big)


def main():
    shutil.rmtree(OUT, ignore_errors=True)
    os.makedirs(OUT)
    metrics = []
    for t in TEXT:
        image, cap_dy = text_glyph(t)
        image.save(os.path.join(OUT, "%s.png" % t), optimize=True)
        metrics.append("%s %.3f" % (t, cap_dy))
    for s in SYMBOLS:
        symbol_glyph(s).save(os.path.join(OUT, "_%s.png" % s), optimize=True)
        metrics.append("#%s 0" % s)
    # name cap_dy (mask px): read by gen_res.py into vgamepad_glyphs.gen.h
    open(os.path.join(OUT, "metrics.txt"), "w").write("\n".join(metrics) + "\n")
    print("glyph masks: %d text + %d symbols" % (len(TEXT), len(SYMBOLS)))


if __name__ == "__main__":
    main()
