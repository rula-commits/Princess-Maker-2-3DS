#!/usr/bin/env python3
"""Build a PC-98-layout FONT.BMP (2048x2048, 1 bit) from BDF bitmap fonts.

usage: make_font.py KANJI16.bdf ANK8x16_JISX0201.bdf FONT.BMP

KANJI16 must be a 16x16 JIS X 0208 font, ANK an 8x16 JIS X 0201 font. The
result replaces a dump of a real PC-98 font chip; glyph shapes differ slightly.
"""
import struct
import sys


def glyphs(path):
    code, box, rows, ascent = None, None, None, None
    for line in open(path, encoding="latin-1"):
        word = line.split()
        if not word:
            continue
        if word[0] == "FONT_ASCENT":
            ascent = int(word[1])
        elif word[0] == "ENCODING":
            code = int(word[1])
        elif word[0] == "BBX":
            box = list(map(int, word[1:5]))
        elif word[0] == "BITMAP":
            rows = []
        elif word[0] == "ENDCHAR":
            yield code, box, rows, ascent
            rows = None
        elif rows is not None:
            rows.append(word[0])


def main(kanji, ank, output):
    sheet = bytearray(256 * 2048)  # top-down, 1 = ink

    def draw(x0, y0, width, item):
        _, (w, h, dx, dy), rows, ascent = item
        for r, text in enumerate(rows):
            bits, size = int(text, 16), len(text) * 4
            y = ascent - dy - h + r
            for c in range(w):
                if bits >> (size - 1 - c) & 1 and 0 <= y < 16 and 0 <= c + dx < width:
                    x = x0 + c + dx
                    sheet[(y0 + y) * 256 + x // 8] |= 0x80 >> (x & 7)

    count = 0
    for item in glyphs(ank):
        if 0x20 <= item[0] <= 0xFF:
            draw(item[0] * 8, 0, 8, item)
            count += 1
    for item in glyphs(kanji):
        row, cell = item[0] >> 8, item[0] & 0xFF
        if 0x21 <= row <= 0x7E and 0x21 <= cell <= 0x7E:
            draw((row - 0x20) * 16, cell * 16, 16, item)
            count += 1

    pixels = b"".join(bytes(sheet[y * 256:(y + 1) * 256]) for y in range(2047, -1, -1))
    header = struct.pack("<2sIHHI", b"BM", 62 + len(pixels), 0, 0, 62)
    header += struct.pack("<IiiHHIIiiII", 40, 2048, 2048, 1, 1, 0, len(pixels), 2835, 2835, 2, 2)
    header += bytes([255, 255, 255, 0, 0, 0, 0, 0])
    with open(output, "wb") as file:
        file.write(header + pixels)
    print(f"{output}: {count} characters")


if __name__ == "__main__":
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    main(*sys.argv[1:])
