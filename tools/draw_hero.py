#!/usr/bin/env python3
"""Draws the built-in hero (Spidey tracker, an original moth character) as PNG frames.

    python3 tools/draw_hero.py      -> writes assets/hero/*.png
    python3 tools/make_sprites.py   -> packs them into src/generated/sprites.h

Every frame is one call to hero(...) with a different pose, so to change the
animation you change the numbers in pop_frames() or dizzy_frames().
"""
import math
from pathlib import Path
from PIL import Image, ImageChops, ImageDraw, ImageFilter

OUT = Path(__file__).resolve().parent.parent / "assets" / "hero"
SIZE = 140          # frame width and height, in canvas pixels
SS = 4              # draw 4x too big, then shrink: smoother shapes

INK, PLUM, VIOLET = (24, 14, 34), (74, 38, 92), (122, 72, 140)
CREAM, SAND = (246, 230, 200), (206, 172, 128)
OCHRE, RUST = (222, 146, 58), (150, 78, 44)
TEAL, MINT = (44, 164, 156), (166, 240, 214)
GLOW, WHITE = (255, 216, 96), (255, 255, 255)
PALETTE = [INK, PLUM, VIOLET, CREAM, SAND, OCHRE, RUST, TEAL, MINT, GLOW, WHITE]


class Pen:
    """ImageDraw, but every coordinate is in canvas pixels."""
    def __init__(self):
        self.im = Image.new("RGBA", (SIZE * SS, SIZE * SS), (0, 0, 0, 0))
        self.d = ImageDraw.Draw(self.im)

    def oval(self, x, y, rx, ry, c):
        self.d.ellipse([(x - rx) * SS, (y - ry) * SS, (x + rx) * SS, (y + ry) * SS], fill=c)

    def poly(self, pts, c):
        self.d.polygon([(x * SS, y * SS) for x, y in pts], fill=c)

    def line(self, pts, w, c):
        self.d.line([(x * SS, y * SS) for x, y in pts], fill=c, width=int(w * SS), joint="curve")
        for x, y in (pts[0], pts[-1]):
            self.oval(x, y, w / 2, w / 2, c)


def wing(p, side, flap):
    """flap: 1 = wide open, 0 = folded."""
    cx, w = 70, 0.35 + 0.65 * flap
    lift = (flap - 0.5) * 16
    X = lambda dx: cx + side * dx * w
    p.poly([(cx, 72), (X(26), 50 - lift), (X(56), 44 - lift), (X(60), 56 - lift),
            (X(50), 78 - lift / 2), (X(24), 88), (cx, 88)], OCHRE)
    p.poly([(cx, 80), (X(36), 82), (X(44), 98), (X(34), 114), (X(20), 110), (cx, 92)], RUST)
    p.line([(X(26), 51 - lift), (X(56), 45 - lift), (X(59), 56 - lift)], 3, SAND)
    p.oval(X(43), 62 - lift * .8, 7 * w + 1, 7, CREAM)          # eye spot
    p.oval(X(43), 62 - lift * .8, 4 * w + 1, 4, PLUM)
    p.oval(X(33), 98, 4 * w + .5, 4, SAND)


def antenna(p, side, sway):
    pts = []
    for i in range(9):
        t = i / 8
        pts.append((70 + side * (7 + 17 * t) + sway * t * t, 34 - 22 * t + 6 * t * t))
    p.line(pts, 2, SAND)
    for i in range(2, 9):                                       # feathery barbs
        x, y = pts[i]
        r = 5.5 - i * .35
        p.line([(x, y), (x + side * r, y + 2)], 1.4, CREAM)
        p.line([(x, y), (x - side * r * .4, y - r * .9)], 1.4, CREAM)


def eye(p, x, y, mode, spin):
    if mode == "blink":
        p.line([(x - 6, y + 1), (x, y + 3), (x + 6, y + 1)], 2.2, MINT)
        return
    p.oval(x, y, 8, 8.5, TEAL)
    if mode == "spiral":
        p.oval(x, y, 7, 7.5, WHITE)
        p.line([(x + math.cos(a * .45 + spin) * a * .30, y + math.sin(a * .45 + spin) * a * .31)
                for a in range(1, 22)], 1.7, PLUM)
    else:
        p.oval(x, y, 6.2, 6.8, MINT)
        p.oval(x + 1, y + 1, 3, 3.6, INK)
        p.oval(x - 2, y - 3, 1.8, 1.8, WHITE)


def hero(flap=1, arm=0, eyes="open", spin=0, sway=0, tilt=0, scale=1.0, dx=0, dy=0, kick=0):
    p = Pen()
    for s in (-1, 1):
        wing(p, s, flap)
    for s in (-1, 1):                                           # legs and boots
        p.line([(70 + s * 5, 98), (70 + s * (6 + kick), 113)], 7, PLUM)
        p.oval(70 + s * (8 + kick), 115, 6, 4, OCHRE)
    p.oval(70, 90, 12, 16, PLUM)                                # tunic
    p.poly([(64, 84), (76, 84), (70, 102)], VIOLET)
    p.line([(60, 97), (80, 97)], 3, OCHRE)                      # belt
    # right arm holds the lantern; arm: 0 = down, 1 = held high
    a, reach = math.radians(60 - 95 * arm), 17 + 12 * arm
    hx, hy = 80 + math.cos(a) * reach, 82 + math.sin(a) * reach
    p.line([(79, 82), (hx, hy)], 6, VIOLET)
    p.oval(hx, hy, 4, 4, CREAM)
    p.line([(60, 82), (51, 93)], 6, VIOLET)
    p.oval(50, 94, 4, 4, CREAM)
    p.line([(hx, hy), (hx, hy + 6)], 1.5, SAND)
    p.poly([(hx - 5, hy + 6), (hx + 5, hy + 6), (hx + 7, hy + 17), (hx - 7, hy + 17)], GLOW)
    p.oval(hx, hy + 12, 2.5, 3.5, WHITE)
    p.line([(hx - 6, hy + 6), (hx + 6, hy + 6)], 2.4, RUST)
    p.line([(hx - 7, hy + 18), (hx + 7, hy + 18)], 2.4, RUST)
    for i in range(-3, 4):                                      # fluffy collar
        p.oval(70 + i * 6, 74 - abs(i) * 1.2, 5.5, 5.5, CREAM if i % 2 else SAND)
    for s in (-1, 1):
        antenna(p, s, sway)
    p.oval(70, 49, 23, 21, CREAM)                               # hood
    p.poly([(60, 31), (70, 22), (80, 31)], CREAM)
    p.oval(70, 52, 18, 14, PLUM)                                # mask
    for s in (-1, 1):
        eye(p, 70 + s * 9, 51, eyes, spin * s)
    if eyes == "spiral":
        p.oval(70, 62, 3, 2.2, CREAM)

    im = p.im
    if tilt or scale != 1 or dx or dy:
        n = SIZE * SS
        c, s = math.cos(math.radians(tilt)) / scale, math.sin(math.radians(tilt)) / scale
        ox, oy = n / 2 + dx * SS, n / 2 + dy * SS
        im = im.transform(im.size, Image.AFFINE,
                          (c, s, n / 2 - c * ox - s * oy, -s, c, n / 2 + s * ox - c * oy))
    return pixelate(im)


def pixelate(im):
    """Shrink, snap to the palette, then add the one-pixel ink outline."""
    im = im.resize((im.width // SS, im.height // SS), Image.BOX)
    alpha = im.getchannel("A").point(lambda v: 255 if v > 120 else 0)
    pal = Image.new("P", (1, 1))
    flat = [v for c in PALETTE for v in c]
    pal.putpalette(flat + list(INK) * (256 - len(PALETTE)))
    rgb = im.convert("RGB").quantize(palette=pal, dither=Image.Dither.NONE).convert("RGB")
    fat = alpha.filter(ImageFilter.MaxFilter(3))
    out = Image.new("RGBA", im.size, (0, 0, 0, 0))
    out.paste(Image.new("RGBA", im.size, INK + (255,)), mask=fat)
    out.paste(rgb, mask=alpha)
    return out


def pop_frames():
    """Swoop in (0-7), land (8-11), then lift the lantern and blink (12-19)."""
    out = []
    for i in range(8):
        t = i / 7
        out.append(hero(flap=.5 + .5 * math.cos(i * 2.1), tilt=-28 * (1 - t), scale=.35 + .65 * t,
                        dx=-46 * (1 - t) ** 1.3, dy=-40 * (1 - t) + 14 * math.sin(t * math.pi),
                        sway=-8 * (1 - t), kick=3))
    for sq, arm in ((.94, 0), (1.04, .35), (.98, .75), (1.0, 1.05)):
        out.append(hero(flap=.9, arm=arm, scale=sq, dy=(1 - sq) * 40))
    for i in range(8):
        w = math.sin(i / 8 * 2 * math.pi)
        out.append(hero(flap=.88 + .12 * w, arm=1 + .08 * w, sway=2 * w,
                        eyes="blink" if i == 5 else "open"))
    return out


def dizzy_frames():
    out = []
    for i in range(12):
        a = i / 12 * 2 * math.pi
        out.append(hero(flap=.45 + .12 * math.sin(2 * a), arm=.1 + .1 * math.sin(a), eyes="spiral",
                        spin=a, sway=7 * math.sin(a), tilt=11 * math.sin(a),
                        dx=5 * math.sin(a), kick=2 + 2 * math.cos(a)))
    return out


def badge():
    """The map marker: a moth silhouette. The coloured disc is drawn by the app."""
    p = Pen()
    p.poly([(70, 64), (84, 52), (96, 54), (92, 70), (80, 76), (86, 88), (76, 90), (70, 80),
            (64, 90), (54, 88), (60, 76), (48, 70), (44, 54), (56, 52)], INK)
    p.oval(70, 70, 4, 14, INK)
    p.line([(70, 58), (63, 46)], 2.6, INK)
    p.line([(70, 58), (77, 46)], 2.6, INK)
    im = p.im.crop((40 * SS, 40 * SS, 100 * SS, 100 * SS)).resize((15, 15), Image.BOX)
    a = im.getchannel("A").point(lambda v: 255 if v > 100 else 0)
    out = Image.new("RGBA", im.size, (0, 0, 0, 0))
    out.paste(Image.new("RGBA", im.size, INK + (255,)), mask=a)
    return out


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    for old in OUT.glob("*.png"):
        old.unlink()
    for name, frames in (("pop", pop_frames()), ("dizzy", dizzy_frames()), ("badge", [badge()])):
        for i, f in enumerate(frames):
            f.save(OUT / f"{name}_{i:02d}.png")
        print(f"{name}: {len(frames)} frame(s)")
