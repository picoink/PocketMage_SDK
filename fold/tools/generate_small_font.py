"""Generate native UI glyphs and small Latin letters for Fold's monochrome display."""
import argparse
import hashlib
import json
import re
import struct
from collections import Counter
from pathlib import Path
from fontTools.ttLib import TTFont
from PIL import ImageFont
from generate_font import ASSETS, small_glyph


def generate(inputs, output):
    manifest = json.loads((ASSETS / "sources.json").read_text())
    for name, spec in manifest["inputs"].items():
        if hashlib.sha256((inputs / name).read_bytes()).hexdigest() != spec["sha256"]:
            raise ValueError(f"Unexpected source {name}")
    han = (ASSETS / "han24.bin").read_bytes()
    count, = struct.unpack_from("<I", han)
    chars = [chr(c) for c in struct.unpack_from(f"<{count}I", han, 4)] + [chr(i) for i in range(32, 127)]
    weights = Counter()
    rows = (inputs / "8105.dict.yaml").read_text().split("\n...\n", 1)[1]
    for line in rows.splitlines():
        if line and not line.startswith("#"):
            char, _, weight = line.split("\t")
            weights[char] += int(weight)
    ui = set(Path(__file__).with_name("ui32-characters.txt").read_text().strip())
    ui.update(sorted(weights, key=lambda ch: (-weights[ch], ch))[:512])
    ui.update(chars[count:])
    ids = [i for i, char in enumerate(chars) if char in ui]
    assert len(ids) == len(ui)
    header = (ASSETS.parent / "third_party/font/FreeInkUIFont.h").read_text().split("kNotoSansGlyphs[] = {")[1].split("};")[0]
    advances = [int(x) for x in re.findall(r"\{\d+, \d+, \d+, (\d+),", header)]
    with TTFont(inputs / "Noto.otf") as f:
        primary = set(f.getBestCmap())
    small = ImageFont.truetype(str(inputs / "Noto.otf"), 24 * 4)
    fonts = [ImageFont.truetype(str(inputs / name), 32 * 4) for name in ("Noto.otf", "Plangothic.ttf")]
    latin = b"".join(small_glyph(c, small, 24, 128, min(24, advances[ord(c)-32])) for c in chars[count:])
    bitmaps = bytearray()
    for i in ids:
        c = chars[i]
        advance = min(32, (advances[ord(c)-32] * 4 + 1) // 3) if i >= count else None
        bitmaps.extend(small_glyph(c, fonts[int(ord(c) not in primary)], 32, 112, advance))
    data = struct.pack("<I", len(ids)) + latin + struct.pack(f"<{len(ids)}H", *ids) + bitmaps
    output.write_bytes(data)
    print(f"{len(ids)} UI glyphs, {len(data)} bytes, {hashlib.sha256(data).hexdigest()}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("inputs", type=Path)
    parser.add_argument("--output", type=Path, default=ASSETS / "small.bin")
    args = parser.parse_args()
    generate(args.inputs, args.output)
