"""Rasterize Fold's shared 24px Han font from the pinned sources in assets/sources.json."""

import argparse
import hashlib
import json
import struct
from pathlib import Path

from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFont

ASSETS = Path(__file__).resolve().parents[1] / "assets"
PUNCT = "，。！？：；、‘’“”《》（）【】〈〉〔〕「」『』…—·％￥～　［］／－＋＝"


def small_glyph(char, font, size, threshold, advance=None):
    # Work in quarter pixels. The outline gains 1/4 px on each side before area
    # sampling at the actual display size. The panel consumes one bit per pixel.
    side = size * 4
    left, top, right, bottom = font.getbbox(char, anchor="ls", stroke_width=1)
    x = min(max(0, -left), side - right)
    baseline = min(max(side * 7 // 8, -top), side - bottom)
    image = Image.new("L", (side, side))
    ImageDraw.Draw(image).text((x, baseline), char, font=font, fill=255, anchor="ls", stroke_width=1)
    if advance is not None:
        width = min(side, max(1, round(font.getlength(char))))
        glyph = image.crop((0, 0, width, side)).resize((advance * 4, side), Image.Resampling.LANCZOS)
        image = Image.new("L", (side, side))
        image.paste(glyph)
    image = image.resize((size, size), Image.Resampling.BOX)
    return image.point(lambda value: 255 if value >= threshold else 0, mode="1").tobytes()


def generate(inputs, output):
    manifest = json.loads((ASSETS / "sources.json").read_text())
    for name, source in manifest["inputs"].items():
        if hashlib.sha256((inputs / name).read_bytes()).hexdigest() != source["sha256"]:
            raise ValueError(f"unexpected source: {name}")
    rows = (inputs / "8105.dict.yaml").read_text().split("\n...\n", 1)[1].splitlines()
    chars = {r.split("\t")[0] for r in rows if r and not r.startswith("#")}
    assert len(chars) == 8183
    chars = sorted(chars | set(PUNCT))
    fonts = []
    for name in ("Noto.otf", "Plangothic.ttf"):
        path = inputs / name
        with TTFont(path) as font:
            cmap = set(font.getBestCmap())
        fonts.append((cmap, ImageFont.truetype(str(path), 24 * 4)))
    bitmaps = bytearray()
    fallback = []
    for c in chars:
        font = next((f for cmap, f in fonts if ord(c) in cmap), None)
        if font is None:
            raise ValueError(f"missing U+{ord(c):04X}")
        if ord(c) not in fonts[0][0]:
            fallback.append(c)
        bits = small_glyph(c, font, 24, 128)
        if not any(bits) and not c.isspace():
            raise ValueError(f"blank glyph {c}")
        bitmaps.extend(bits)
    data = (
        struct.pack("<I", len(chars)) + b"".join(struct.pack("<I", ord(c)) for c in chars) + bitmaps
    )
    expected = manifest["output"]
    if (
        hashlib.sha256(data).hexdigest() != expected["sha256"]
        or "".join(fallback) != expected["fallback"]
    ):
        raise ValueError(
            "Bitmap differs from the pinned font. Check the recorded rasterizer versions."
        )
    output.write_bytes(data)
    print(f"{len(chars)} glyphs, {len(data)} bytes, fallback {''.join(fallback)}")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("inputs", type=Path)
    p.add_argument("--output", type=Path, default=ASSETS / "han24.bin")
    args = p.parse_args()
    generate(args.inputs, args.output)
