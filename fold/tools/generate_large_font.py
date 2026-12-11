"""Build the compressed native 72 px Noto/Plangothic writing atlas."""
import argparse
import hashlib
import json
import re
import struct
import zlib
from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFont
from generate_font import ASSETS
from pathlib import Path


def generate(inputs, output):
    manifest = json.loads((ASSETS / "sources.json").read_text())
    for name in ("Noto.otf", "Plangothic.ttf"):
        if hashlib.sha256((inputs/name).read_bytes()).hexdigest() != manifest["inputs"][name]["sha256"]:
            raise ValueError(f"Unexpected {name}")
    font24 = (ASSETS/"han24.bin").read_bytes()
    count, = struct.unpack_from("<I", font24)
    chars = list(struct.unpack_from(f"<{count}I", font24, 4)) + list(range(32,127))
    source = (ASSETS.parent/"third_party/font/FreeInkUIFont.h").read_text().split("kNotoSansGlyphs[] = {")[1].split("};")[0]
    advances = [int(x) for x in re.findall(r"\{\d+, \d+, \d+, (\d+),",source)]
    assert len(advances) == 95
    fonts = [ImageFont.truetype(str(inputs/n),72) for n in ("Noto.otf","Plangothic.ttf")]
    with TTFont(inputs/"Noto.otf") as f:
        primary = set(f.getBestCmap())
    blocks, raw = [], bytearray()
    for i,code in enumerate(chars):
        char, font = chr(code), fonts[int(code not in primary)]
        left,top,right,bottom = font.getbbox(char,anchor="ls")
        img = Image.new("L",(72,72))
        ImageDraw.Draw(img).text((min(max(0,-left),72-right),min(max(63,-top),72-bottom)),
                                 char,font=font,fill=255,anchor="ls")
        if code < 128:
            # Retain the SDK pen advance, including narrow punctuation and spaces.
            width = min(72,max(1,round(font.getlength(char))))
            target = min(72,advances[code-32]*3)
            glyph = img.crop((0,0,width,72)).resize((target,72),Image.Resampling.LANCZOS)
            img = Image.new("L",(72,72))
            img.paste(glyph)
        # Keep low-coverage stroke edges in the final monochrome writing face.
        bitmap = img.point(lambda v: 255 if v >= 96 else 0, mode="1").tobytes()
        if not any(bitmap) and not char.isspace(): raise ValueError(f"Blank {char!r}")
        raw.extend(bitmap)
        if (i+1)%8==0 or i==len(chars)-1:
            blocks.append(zlib.compress(raw,9))
            raw.clear()
    offsets=[0]
    for block in blocks: offsets.append(offsets[-1]+len(block))
    output.write_bytes(struct.pack(f"<II{len(offsets)}I", len(chars),len(blocks),*offsets)+b"".join(blocks))
    print(len(chars),output.stat().st_size,hashlib.sha256(output.read_bytes()).hexdigest())


if __name__ == "__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("inputs",type=Path)
    p.add_argument("--output",type=Path,default=ASSETS/"writing72.bin")
    args=p.parse_args()
    generate(args.inputs,args.output)
