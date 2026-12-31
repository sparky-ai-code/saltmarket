#!/usr/bin/env python3
"""Writes the Android launcher icon from icon.ico, using only the Python standard library.

The largest 32-bit or PNG frame in the .ico is used. Usage: make_android_icon.py icon.ico out.png
"""
import struct
import sys
import zlib


def frames(data):
    count = struct.unpack_from("<H", data, 4)[0]
    for i in range(count):
        w, h, _, _, _, bpp, size, offset = struct.unpack_from("<BBBBHHII", data, 6 + 16 * i)
        yield (w or 256), (h or 256), bpp, data[offset:offset + size]


def dib_to_rgba(blob, w, h):
    head = struct.unpack_from("<IiiHHIIiiII", blob, 0)
    bits, height = head[4], head[2] // 2
    if bits != 32 or head[2] != 2 * h:
        return None
    rows = []
    stride = w * 4
    start = head[0]
    for y in range(h):  # DIBs are stored bottom row first, as BGRA
        src = start + (h - 1 - y) * stride
        row = bytearray(blob[src:src + stride])
        row[0::4], row[2::4] = row[2::4], row[0::4]  # BGRA -> RGBA
        rows.append(bytes(row))
    return b"".join(rows)


def png(w, h, rgba):
    raw = b"".join(b"\x00" + rgba[y * w * 4:(y + 1) * w * 4] for y in range(h))
    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xFFFFFFFF)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def main():
    data = open(sys.argv[1], "rb").read()
    best = None
    for w, h, bpp, blob in frames(data):
        if blob[:8] == b"\x89PNG\r\n\x1a\n":
            pixels = None  # already a PNG: copy it straight across
            if best is None or w * h > best[0] * best[1]:
                best = (w, h, "png", blob)
        else:
            rgba = dib_to_rgba(blob, w, h)
            if rgba and (best is None or (best[2] != "png" and w * h > best[0] * best[1])):
                best = (w, h, "rgba", rgba)
    if best is None:
        sys.exit("no usable icon frame in " + sys.argv[1])
    w, h, kind, body = best
    import os; os.makedirs(os.path.dirname(os.path.abspath(sys.argv[2])), exist_ok=True)
    open(sys.argv[2], "wb").write(body if kind == "png" else png(w, h, body))
    print("wrote", sys.argv[2], w, "x", h)


if __name__ == "__main__":
    main()
