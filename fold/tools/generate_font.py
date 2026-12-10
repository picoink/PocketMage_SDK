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
        fonts.append((cmap, ImageFont.truetype(str(path), 24)))
    bitmaps = bytearray()
    fallback = []
    for c in chars:
        font = next((f for cmap, f in fonts if ord(c) in cmap), None)
        if font is None:
            raise ValueError(f"missing U+{ord(c):04X}")
        if ord(c) not in fonts[0][0]:
            fallback.append(c)
        image = Image.new("L", (24, 24))
        left, top, right, bottom = font.getbbox(c, anchor="ls")
        x = min(max(0, -left), 24 - right)
        baseline = min(max(21, -top), 24 - bottom)
        ImageDraw.Draw(image).text(
            (x, baseline), c, font=font, fill=255, anchor="ls", stroke_width=0
        )
        bits = image.point(lambda p: 255 if p >= 96 else 0, mode="1").tobytes()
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
