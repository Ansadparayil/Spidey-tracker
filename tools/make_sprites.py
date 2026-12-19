#!/usr/bin/env python3
"""Packs artwork into src/generated/sprites.h so it can live in the ESP32's flash.

assets/sprites.json lists every sprite. An entry with a "sheet" is cut out of a
sprite sheet: "cell" is the grid size in pixels, "frames" lists [column, row]
pairs counted from 0, "scale" enlarges with hard pixel edges, and "rotate" tilts
anticlockwise by that many degrees.

An entry with an "image" uses that one picture, trimmed to its edges and shrunk
to "max_size". "grey": true removes the colour.

Entries with the same "group" are also listed together, so the app can pick one
at random: group "visitors" becomes VISITORS[] in the generated file.

Files in assets/custom/ replace any entry. Entries with neither "sheet" nor
"image" use the first of these that exists:
    assets/custom/<name>.gif | .png | .webp      one file, animated or still
    assets/custom/<name>_00.png, _01.png ...     a numbered sequence
    assets/hero/<name>_00.png ...                the built-in hero

Speed, loop point and size come from assets/sprites.json.

Format: each frame is run-length encoded as (count, colour) byte pairs, left to
right and top to bottom. Colour 0 is transparent; the rest index a palette.
"""
import json
from pathlib import Path
from PIL import Image, ImageSequence

ROOT = Path(__file__).resolve().parent.parent
CUSTOM, HERO = ROOT / "assets" / "custom", ROOT / "assets" / "hero"
CANVAS = 233
OUT = ROOT / "src" / "generated" / "sprites.h"


def custom_exists(name):
    return any(CUSTOM.glob(f"{name}.*")) or any(CUSTOM.glob(f"{name}_[0-9]*.png"))


def picture(c):
    path = ROOT / "assets" / c["image"]
    if not path.exists():
        raise SystemExit(f"Picture not found: {path.relative_to(ROOT)}")
    im = Image.open(path).convert("RGBA")
    im = im.crop(im.getchannel("A").getbbox())
    if c.get("grey"):
        a = im.getchannel("A")
        im = im.convert("L").convert("RGBA")
        im.putalpha(a)
    return [im], path


def load(name):
    for ext in ("gif", "png", "webp"):
        f = CUSTOM / f"{name}.{ext}"
        if f.exists():
            with Image.open(f) as im:
                return [fr.convert("RGBA").copy() for fr in ImageSequence.Iterator(im)], f
    for folder in (CUSTOM, HERO):
        files = sorted(folder.glob(f"{name}_[0-9]*.png"))
        if files:
            return [Image.open(f).convert("RGBA") for f in files], files[0]
    raise SystemExit(f"No artwork for '{name}'. Run tools/draw_hero.py first.")


def cut(c):
    """Cut frames out of a sprite sheet."""
    path, n, k = ROOT / "assets" / c["sheet"], c["cell"], c.get("scale", 1)
    if not path.exists():
        raise SystemExit(f"Sprite sheet not found: {path.relative_to(ROOT)}")
    sheet = Image.open(path).convert("RGBA")
    frames = []
    for col, row in c["frames"]:
        if (col + 1) * n > sheet.width or (row + 1) * n > sheet.height:
            raise SystemExit(f"[{col},{row}] is outside {path.name}")
        cell = sheet.crop((col * n, row * n, (col + 1) * n, (row + 1) * n))
        if c.get("rotate"):
            # Tilt a much bigger copy, then shrink it, so the pixels stay tidy.
            big = cell.resize((n * 16, n * 16), Image.NEAREST).rotate(c["rotate"], Image.NEAREST, expand=True)
            frames.append(big.resize((round(big.width * k / 16), round(big.height * k / 16)), Image.BOX))
        else:
            frames.append(cell.resize((round(n * k), round(n * k)), Image.NEAREST))
    return frames, path


def shrink(frames, limit):
    w, h = frames[0].size
    k = min(1, limit / max(w, h))
    size = (max(1, round(w * k)), max(1, round(h * k)))
    return [f if f.size == size else f.resize(size, Image.BOX) for f in frames], size


def index(frames):
    """One shared 255-colour palette for the whole sequence."""
    w, h = frames[0].size
    sheet = Image.new("RGB", (w, h * len(frames)))
    for i, f in enumerate(frames):
        sheet.paste(f.convert("RGB"), (0, i * h), f.getchannel("A"))
    q = sheet.quantize(255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    raw, pal = q.tobytes(), q.getpalette()
    data = []
    for i, f in enumerate(frames):
        alpha = f.getchannel("A").tobytes()
        part = raw[i * w * h:(i + 1) * w * h]
        data.append(bytes(c + 1 if a > 127 else 0 for c, a in zip(part, alpha)))
    used = max(max(d) for d in data)
    rgb565 = [0] + [((pal[i*3] >> 3) << 11) | ((pal[i*3+1] >> 2) << 5) | (pal[i*3+2] >> 3)
                    for i in range(used)]
    return data, rgb565


def rle(data):
    out, i = bytearray(), 0
    while i < len(data):
        n = 1
        while i + n < len(data) and n < 255 and data[i + n] == data[i]:
            n += 1
        out += bytes((n, data[i]))
        i += n
    return out


def c_array(values, per_line=24):
    values = [str(v) for v in values]
    return ",\n  ".join(",".join(values[i:i + per_line]) for i in range(0, len(values), per_line))


def main():
    cfg = json.loads((ROOT / "assets" / "sprites.json").read_text())
    text = ["// GENERATED by tools/make_sprites.py. Do not edit: change assets/ and re-run it.",
            "#pragma once", '#include "../app/sprite.h"', ""]
    total = 0
    groups = {}
    for name, c in cfg.items():
        if custom_exists(name):
            frames, source = load(name)
        elif "sheet" in c:
            frames, source = cut(c)
        elif "image" in c:
            frames, source = picture(c)
        else:
            frames, source = load(name)
        frames, (w, h) = shrink(frames, c.get("max_size", CANVAS))
        data, pal = index(frames)
        blob, offsets = bytearray(), []
        for d in data:
            offsets.append(len(blob))
            blob += rle(d)
        total += len(blob)
        if "group" in c:
            groups.setdefault(c["group"].upper(), []).append(f"&SPRITE_{name.upper()}")
        loop = min(c.get("loop_from", 0), len(frames) - 1)
        text += [f"static const uint16_t {name}_pal[] = {{\n  {c_array(pal)}}};",
                 f"static const uint32_t {name}_off[] = {{{c_array(offsets)}}};",
                 f"static const uint8_t {name}_rle[] = {{\n  {c_array(blob)}}};",
                 f"static const Sprite SPRITE_{name.upper()} = "
                 f"{{{w}, {h}, {len(frames)}, {c.get('fps', 1)}, {loop}, {name}_pal, {name}_off, {name}_rle}};", ""]
        print(f"{name:18} {len(frames):3} frames {w}x{h}  {len(blob)/1024:6.1f} KB  from {source.relative_to(ROOT)}")
    for group, members in groups.items():
        text += [f"static const Sprite* const {group}[] = {{{', '.join(members)}}};",
                 f"static const int {group}_COUNT = {len(members)};", ""]
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text("\n".join(text))
    print(f"wrote {OUT.relative_to(ROOT)} ({total/1024:.0f} KB of flash)")


if __name__ == "__main__":
    main()
