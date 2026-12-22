#!/usr/bin/env python3
"""Bake the VISR's bumper prompts with keyboard and mouse keys in them (keycap.c: port_keycap_visr_bumper).

The VISR screen (ui\\halox\\pda\\pda_screen) shows LB and RB beside NAV / INTEL / COMM as two 28x20 bitmaps, bumper_l
and bumper_r: a thin blue outline of a bumper, its outer top corner rounded wide, the button's letters inside in the
same blue. With keyboard and mouse the port draws these instead: the same outline, drawn here, around the key's name
(the keycaps' labels and font), wider for a longer name. Colours are the bitmaps' stored values: the texture is fetched
with the same gamma (keycap.c).

keycaps_visr.bin has keycaps_hd.bin's layout (pack_keycaps_hd.py), its "colours" the two bumpers (0 left, 1 right).
"""
import argparse
import hashlib
import io
import struct
import tempfile
from pathlib import Path

from PIL import Image
from fontTools.pens.boundsPen import BoundsPen
from fontTools.pens.svgPathPen import SVGPathPen
from generate_keycap import typeface
from pack_keycaps import LABELS
from pack_keycaps_hd import GAP, SUPERSAMPLE, layout, render

HEIGHTS = (32, 64)
WIDTHS = {32: 1024, 64: 2048}
UNIT_HEIGHT = 20          # the bitmaps' height; their width is 28
BLUE = '#217594'          # the bitmaps' outline and letters (stored values)
OUTLINE_OPACITY = 0.5
LETTER_OPACITY = 0.78
CAP = 8.0                 # the letters' height: rows 6 to 13 of 20
BASELINE = 14.0
TOP, BOTTOM = 2.2, 17.8   # the outline's top and bottom edges
EDGE = 2.6                # the outline's left and right edges from the bitmap's sides
WIDE_X, WIDE_Y = 7.5, 9.0 # the outer top corner's radii
CORNER = 1.2              # the other corners'
STRETCH = 1.25            # the bitmaps' letters are wider than the font's
OUTER_PAD, INNER_PAD = 7.5, 3.5  # the letters from the outline: on the wide corner's side, on the other


def letters(label):
    """the label's outline path (font units) and its ink's left and right"""
    font = typeface()
    glyphs = font.getGlyphSet()
    cmap = font.getBestCmap()
    paths, left, right, advance = [], float('inf'), float('-inf'), 0
    for char in label:
        glyph = glyphs[cmap[ord(char)]]
        pen = SVGPathPen(glyphs)
        glyph.draw(pen)
        bounds = BoundsPen(glyphs)
        glyph.draw(bounds)
        if bounds.bounds:
            x0, _, x1, _ = bounds.bounds
            left, right = min(left, advance + x0), max(right, advance + x1)
            paths.append(f'<path transform="translate({advance})" d="{pen.getCommands()}"/>')
        advance += glyph.width
    return ''.join(paths), left, right


def bumper(label, right_hand):
    """(svg, width in units): the bumper, UNIT_HEIGHT tall"""
    font = typeface()
    paths, left, right = letters(label)
    scale = CAP / font['OS/2'].sCapHeight
    ink = (right - left) * scale * STRETCH
    width = max(28, int(round(ink + OUTER_PAD + INNER_PAD + 2 * EDGE + 0.5)))
    x0, x1 = EDGE, width - EDGE
    # the letters centred between the pads (the wide corner's side is the left bumper's left)
    lo, hi = (x0 + OUTER_PAD, x1 - INNER_PAD) if not right_hand else (x0 + INNER_PAD, x1 - OUTER_PAD)
    tx = (lo + hi) / 2 - (left + right) / 2 * scale * STRETCH
    r = CORNER
    outline = (f'M {x0 + WIDE_X:.3f} {TOP} H {x1 - r:.3f} A {r} {r} 0 0 1 {x1:.3f} {TOP + r:.3f} '
               f'V {BOTTOM - r:.3f} A {r} {r} 0 0 1 {x1 - r:.3f} {BOTTOM} H {x0 + r:.3f} '
               f'A {r} {r} 0 0 1 {x0:.3f} {BOTTOM - r:.3f} V {TOP + WIDE_Y:.3f} '
               f'A {WIDE_X} {WIDE_Y} 0 0 1 {x0 + WIDE_X:.3f} {TOP} Z')
    mirror = f' transform="translate({width} 0) scale(-1 1)"' if right_hand else ''
    svg = (f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{UNIT_HEIGHT}" '
           f'viewBox="0 0 {width} {UNIT_HEIGHT}">'
           f'<path{mirror} d="{outline}" fill="none" stroke="{BLUE}" stroke-opacity="{OUTLINE_OPACITY}" '
           f'stroke-width="1.5"/>'
           f'<g transform="translate({tx:.3f} {BASELINE}) scale({scale * STRETCH:.6f} {-scale:.6f})" fill="{BLUE}" '
           f'fill-opacity="{LETTER_OPACITY}" stroke="{BLUE}" stroke-opacity="{LETTER_OPACITY}" '
           f'stroke-width="{0.6 / scale:.2f}" stroke-linejoin="round">{paths}</g></svg>')
    return svg, width


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output_dir', type=Path)
    output = parser.parse_args().output_dir
    labels = sorted(LABELS)  # keycap.c's key index
    shapes = [[bumper(label, hand) for label in labels] for hand in (False, True)]
    units = [w for _, w in shapes[0]]
    sizes, rect_table, pngs = [], [], []
    with tempfile.TemporaryDirectory() as tmp:
        for height in HEIGHTS:
            atlas_width = WIDTHS[height]
            rects, atlas_height = layout([round(w * height / UNIT_HEIGHT) for w in units], height, atlas_width)
            sizes.append((height, atlas_width, atlas_height))
            rect_table.append(rects)
            for hand in (0, 1):
                groups = []
                for i, (svg, w) in enumerate(shapes[hand]):
                    x, y, pw, ph = rects[i]
                    sx, sy = pw * SUPERSAMPLE / w, ph * SUPERSAMPLE / UNIT_HEIGHT
                    groups.append(f'<g transform="translate({x * SUPERSAMPLE} {y * SUPERSAMPLE}) '
                                  f'scale({sx:.6f} {sy:.6f})">{svg}</g>')
                sw, sh = atlas_width * SUPERSAMPLE, atlas_height * SUPERSAMPLE
                sheet = (f'<svg xmlns="http://www.w3.org/2000/svg" width="{sw}" height="{sh}" '
                         f'viewBox="0 0 {sw} {sh}">' + ''.join(groups) + '</svg>')
                atlas = render(sheet, sw, sh, tmp).resize((atlas_width, atlas_height),
                                                          getattr(Image, 'Resampling', Image).LANCZOS)
                data = io.BytesIO()
                atlas.save(data, 'PNG', compress_level=9)
                pngs.append(data.getvalue())

    header = struct.pack('<4H', len(labels), len(HEIGHTS), 2, 0)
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
    (output / 'keycaps_visr.bin').write_bytes(pack)
    digest = hashlib.sha256(pack).hexdigest()
    (output / 'keycaps_visr.inc').write_text(f'/* {digest} */\n#embed "keycaps_visr.bin"\n')


if __name__ == '__main__':
    main()
