#!/usr/bin/env python3
"""Exit 1 when a PNG screenshot is one flat colour (a black or missing picture). Uses the Python standard library only.

Usage: check_screen.py shot.png [--min-variety 0.02]
"""
import struct
import sys
import zlib


def read_png(path):
    data = open(path, "rb").read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("not a PNG")
    pos, idat, w, h, ct = 8, b"", 0, 0, 0
    while pos < len(data):
        n = struct.unpack(">I", data[pos:pos + 4])[0]
        kind, body = data[pos + 4:pos + 8], data[pos + 8:pos + 8 + n]
        pos += 12 + n
        if kind == b"IHDR":
            w, h, depth, ct = struct.unpack(">IIBB", body[:10])
            if depth != 8 or ct not in (2, 6):
                raise ValueError("unsupported PNG layout")
        elif kind == b"IDAT":
            idat += body
        elif kind == b"IEND":
            break
    bpp = 4 if ct == 6 else 3
    raw, stride = zlib.decompress(idat), w * bpp
    rows, prev, i = [], bytearray(stride), 0
    for _ in range(h):
        f, line = raw[i], bytearray(raw[i + 1:i + 1 + stride])
        i += 1 + stride
        for x in range(stride):
            a = line[x - bpp] if x >= bpp else 0
            b = prev[x]
            c = prev[x - bpp] if x >= bpp else 0
            if f == 1:
                line[x] = (line[x] + a) & 255
            elif f == 2:
                line[x] = (line[x] + b) & 255
            elif f == 3:
                line[x] = (line[x] + ((a + b) >> 1)) & 255
            elif f == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[x] = (line[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        rows.append(line)
        prev = line
    return w, h, bpp, rows


def main():
    path = sys.argv[1]
    limit = float(sys.argv[sys.argv.index("--min-variety") + 1]) if "--min-variety" in sys.argv else 0.02
    w, h, bpp, rows = read_png(path)
    seen = {}
    count = 0
    sx, sy = max(1, w // 200), max(1, h // 200)  # about 40,000 samples spread over the picture
    for y in range(0, h, sy):
        row = rows[y]
        for x in range(0, w, sx):
            key = bytes(row[x * bpp:x * bpp + 3])
            seen[key] = seen.get(key, 0) + 1
            count += 1
    if count == 0:
        print("no pixels in", path)
        return 1
    top = max(seen.values())
    variety = len(seen) / count
    dark = top / count
    print(f"{path}: {w}x{h}, {len(seen)} colours in {count} samples, most common colour {dark:.0%}")
    return 0 if variety >= limit and dark < 0.9 else 1


if __name__ == "__main__":
    sys.exit(main())
