"""Turns the game's P6 screenshots (made by saltmarket --shots) into PNG files beside them, so CI can upload pictures.

Run: python tools/ppm_to_png.py shots
"""
import glob
import os
import struct
import sys
import zlib


def read_ppm(path):
    data = open(path, 'rb').read()
    fields, i = [], 0
    while len(fields) < 4:  # magic, width, height, maximum value
        while data[i:i + 1].isspace():
            i += 1
        j = i
        while not data[j:j + 1].isspace():
            j += 1
        fields.append(data[i:j])
        i = j
    i += 1  # one whitespace byte separates the header from the pixels
    if fields[0] != b'P6':
        raise ValueError(path + ' is not a P6 picture')
    return int(fields[1]), int(fields[2]), data[i:]


def chunk(kind, body):
    return struct.pack('>I', len(body)) + kind + body + struct.pack('>I', zlib.crc32(kind + body) & 0xFFFFFFFF)


def write_png(path, width, height, pixels):
    rows = b''.join(b'\x00' + pixels[y * width * 3:(y + 1) * width * 3] for y in range(height))
    png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0))
    png += chunk(b'IDAT', zlib.compress(rows, 9)) + chunk(b'IEND', b'')
    open(path, 'wb').write(png)


def main(folder):
    pictures = sorted(glob.glob(os.path.join(folder, '*.ppm')))
    for ppm in pictures:
        width, height, pixels = read_ppm(ppm)
        write_png(ppm[:-4] + '.png', width, height, pixels)
        print('wrote', ppm[:-4] + '.png', width, 'x', height)
    if not pictures:
        sys.exit('no pictures in ' + folder)


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'shots')
