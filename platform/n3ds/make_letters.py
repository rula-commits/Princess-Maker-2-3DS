#!/usr/bin/env python3
"""Small letters for the top screen, from BDF fonts of 12x12 and 6x12 dots.

usage: make_letters.py KANJI12.bdf LATIN6x12.bdf KANA6x12_JISX0201.bdf letters.bin

84 rows of 94 kanji, 18 bytes each, then 256 half-width letters, 12 bytes each."""
import sys

def load(path):
    font, code, ascent = {}, None, 10
    for line in open(path, encoding="latin1"):
        word = line.split()
        if not word: continue
        if word[0] == "FONT_ASCENT": ascent = int(word[1])
        elif word[0] == "ENCODING": code = int(word[1])
        elif word[0] == "BBX": w, h, left, low = map(int, word[1:])
        elif word[0] == "BITMAP": rows = [0] * 12; y = ascent - low - h; reading = True; continue
        elif word[0] == "ENDCHAR": font[code] = rows; reading = False
        elif code is not None and len(word) == 1 and "reading" in locals() and reading:
            bits = int(word[0], 16) << (16 - 4 * len(word[0]))
            if 0 <= y < 12: rows[y] = bits >> left & 0xffff
            y += 1
    return font

kanji, latin, kana = (load(p) for p in sys.argv[1:4])
out = bytearray()
for high in range(0x21, 0x75):
    for low in range(0x21, 0x7f):
        value = 0
        for row in kanji.get(high << 8 | low, [0] * 12): value = value << 12 | row >> 4
        out += value.to_bytes(18, "big")
for code in range(256):
    out += bytes(row >> 8 for row in (latin if code < 0x80 else kana).get(code, [0] * 12))
open(sys.argv[4], "wb").write(out)
print(len(out), "bytes")
