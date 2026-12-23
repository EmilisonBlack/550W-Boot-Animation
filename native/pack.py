"""Encode the public artwork as timed BGR pixels, with no machine information."""
import json
from math import dist
from pathlib import Path
import struct
import zlib

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
RECORD = struct.Struct("<IHBBB")  # index, low 16 bits BGR, red, first, last


def segments():
    # Reuse the web player's brush coordinates, without executing JavaScript.
    src = (ROOT / "animation.js").read_text(encoding="utf-8")
    paths = json.loads(src.split("const strokes = ", 1)[1].split(";", 1)[0])
    groups = [[], []]
    for index, (start, end, points) in enumerate(paths):
        total = sum(map(dist, points, points[1:]))
        offset = 0
        for (x, y), (u, v) in zip(points, points[1:]):
            length = dist((x, y), (u, v))
            if length:
                groups[index >= 4].append((x, y, u-x, v-y, length, offset, total, start, end))
            offset += length
    return groups


def brush(x, y, group):
    best, progress, a, b = float("inf"), 0, 0, 0
    for u, v, dx, dy, length, offset, total, start, end in group:
        s = min(1, max(0, ((x-u)*dx + (y-v)*dy) / (length*length)))
        d = (x-u-dx*s)**2 + (y-v-dy*s)**2
        if d < best:
            best, progress, a, b = d, (offset + length*s)/total, start, end
    # Invert the smoothstep curve used in animation.js.
    lo, hi = 0, 1
    for _ in range(10):
        m = (lo+hi)/2
        if m*m*(3-2*m) < progress:
            lo = m
        else:
            hi = m
    return a + (b-a)*m


def window(x, y, red, paths):
    if 720 <= x < 1200 and 385 <= y < 557:
        if (x-1006)**2 + (y-399)**2 < 49:
            return 0, 160
        t = brush(x-728, y-391, paths[red])
        return t-23, t+23
    if 565 <= y < 585:
        t = 1370 + 510*min(1, abs(x-960)/232)
        return t-16, t+16
    if y < 150:
        return 1970, 2420
    if y < 590:
        return 1280, 1700
    if y < 655:
        return 1480, 1900
    if y < 830:
        return 1670, 2090
    return 1680, 2420


def encode():
    paths = segments()
    with Image.open(ROOT / "assets" / "frame-150.png") as plate:
        if plate.size != (2560, 1600) or plate.mode != "RGB":
            raise ValueError("Expected a 2560 x 1600 RGB plate")
        rgb = plate.tobytes()
    out = bytearray()
    for i in range(0, len(rgb), 3):
        r, g, b = rgb[i:i+3]
        if not (r or g or b):
            continue
        row, col = divmod(i//3, 2560)
        x, y = col*0.75, row*0.75
        # Leave out the two model/RAM captions from the original notebook.
        if 1108 <= y <= 1145 and (90 <= x <= 470 or 1450 <= x <= 1830):
            continue
        a, b_ms = window(x, y, r > g+20, paths)
        first = max(0, round(a*0.06))
        last = max(first+1, round(b_ms*0.06))
        if last > 150:
            raise ValueError("Timing outside the 150-frame timeline")
        out.extend(RECORD.pack(i//3, b | (g << 8), r, first, last))
    return struct.pack("<II", len(out)//RECORD.size, zlib.crc32(out)) + out
