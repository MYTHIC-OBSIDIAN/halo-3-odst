#!/usr/bin/env python3
"""Bake the keycaps again at the heights HD Text draws them above the font strikes (keycap.c: port_keycap_hd).

The font strikes (pack_keycaps.py) stop at 42 px; a 4K screen draws a 21 px menu glyph 63 px tall. Each height here is
one PNG atlas per colour, the keys in the strikes' order (sorted labels) at the same places in every colour.

keycaps_hd.bin, little-endian:
  u16 key_count, size_count, color_count, 0
  size_count x { u16 height, atlas_width, atlas_height, 0 }
  size_count x key_count x { u16 x, y, width, height }
  size_count x color_count x { u32 offset, size }   (from the start of the pack; PNG, 4-byte aligned)
"""
import argparse
import hashlib
import io
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path
from xml.etree import ElementTree as ET

from PIL import Image
from generate_keycap import PALETTES, keycap
from pack_keycaps import COLORS, LABELS

# keycap.c picks the smallest height at least 0.9 times the height on screen (the largest above that)
HEIGHTS = (48, 96)
# the atlas width for each height; rows are filled left to right
WIDTHS = {48: 1024, 96: 2048}
GAP = 2       # transparent texels around every key: bilinear filtering never reaches a neighbour
SUPERSAMPLE = 2


def layout(widths, height, atlas_width):
    """Key rectangles (x, y, w, h) in rows, and the atlas height."""
    rects, x, y = [], GAP, GAP
    for w in widths:
        if x + w + GAP > atlas_width:
            x, y = GAP, y + height + GAP
        rects.append((x, y, w, height))
        x += w + GAP
    return rects, y + height + GAP


def render(svg_text, width, height, tmp):
    src, png = Path(tmp) / 'sheet.svg', Path(tmp) / 'sheet.png'
    src.write_text(svg_text)
    if shutil.which('rsvg-convert'):
        subprocess.run(['rsvg-convert', '-w', str(width), '-h', str(height), '-o', str(png), str(src)], check=True)
    else:
        subprocess.run(['inkscape', str(src), f'--export-width={width}', f'--export-height={height}',
                        f'--export-filename={png}'], check=True)
    return Image.open(png).convert('RGBA')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output_dir', type=Path)
    output = parser.parse_args().output_dir
    labels = sorted(LABELS)  # pack_keycaps.py's order: keycap.c's key index
    assets = {label: keycap(label, 'silver') for label in labels}
    units = [int(ET.fromstring(assets[label]).get('width')) for label in labels]

    sizes, rect_table, pngs = [], [], []
    with tempfile.TemporaryDirectory() as tmp:
        for height in HEIGHTS:
            atlas_width = WIDTHS[height]
            rects, atlas_height = layout([round(w * height / 28) for w in units], height, atlas_width)
            sizes.append((height, atlas_width, atlas_height))
            rect_table.append(rects)
            for c, color in enumerate(COLORS):
                groups = []
                for i, label in enumerate(labels):
                    svg = assets[label]
                    for before, after in zip(PALETTES['silver'], PALETTES[color]):
                        svg = svg.replace(before, after)
                    svg = svg.replace('id="rim"', f'id="r{i}"').replace('#rim)', f'#r{i})')
                    svg = svg.replace('id="face"', f'id="f{i}"').replace('#face)', f'#f{i})')
                    x, y, w, h = rects[i]
                    # each key fills its rectangle exactly, as a strike's key fills its glyph
                    sx, sy = w * SUPERSAMPLE / units[i], h * SUPERSAMPLE / 28
                    groups.append(f'<g transform="translate({x * SUPERSAMPLE} {y * SUPERSAMPLE}) '
                                  f'scale({sx:.6f} {sy:.6f})">{svg}</g>')
                sw, sh = atlas_width * SUPERSAMPLE, atlas_height * SUPERSAMPLE
                sheet = (f'<svg xmlns="http://www.w3.org/2000/svg" width="{sw}" height="{sh}" '
                         f'viewBox="0 0 {sw} {sh}">' + ''.join(groups) + '</svg>')
                master = render(sheet, sw, sh, tmp)
                atlas = master.resize((atlas_width, atlas_height), getattr(Image, 'Resampling', Image).LANCZOS)
                data = io.BytesIO()
                atlas.save(data, 'PNG', compress_level=9)
                pngs.append(data.getvalue())

    header = struct.pack('<4H', len(labels), len(HEIGHTS), len(COLORS), 0)
    header += b''.join(struct.pack('<4H', h, w, ah, 0) for h, w, ah in sizes)
    header += b''.join(struct.pack('<4H', *rect) for rects in rect_table for rect in rects)
    header += bytes(-len(header) % 4)
    blobs = bytearray()
    offsets = []
    start = len(header) + 8 * len(pngs)
    for png in pngs:
        offsets.append((start + len(blobs), len(png)))
        blobs.extend(png)
        blobs.extend(bytes(-len(blobs) % 4))
    pack = header + b''.join(struct.pack('<2I', o, n) for o, n in offsets) + bytes(blobs)
    output.mkdir(parents=True, exist_ok=True)
    (output / 'keycaps_hd.bin').write_bytes(pack)
    digest = hashlib.sha256(pack).hexdigest()
    (output / 'keycaps_hd.inc').write_text(f'/* {digest} */\n#embed "keycaps_hd.bin"\n')


if __name__ == '__main__':
    main()
