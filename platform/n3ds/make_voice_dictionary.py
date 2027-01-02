#!/usr/bin/env python3
"""Cut the big Open JTalk dictionary down to the words that some texts can need.

usage: make_voice_dictionary.py DICTIONARY_FOLDER TEXTS.txt voice.dic

DICTIONARY_FOLDER holds sys.dic, unk.dic and matrix.bin (UTF-8). TEXTS.txt: UTF-8, one
text per line; {D}, {F} and {?} stand for what the game fills in. Every word found anywhere
in the texts is kept, with the connection costs of its kind. The result is read by
n3ds_voice_words.cpp."""
import re, struct, sys, unicodedata

folder, texts, out = sys.argv[1:]

def load(name):
    d = open(f"{folder}/{name}", "rb").read()
    _, _, _, _, lsize, rsize, dsize, tsize, fsize, _ = struct.unpack_from("<10I", d)
    at = 72
    da = struct.unpack_from(f"<{dsize // 4}i", d, at); at += dsize
    return da, d[at:at + tsize], d[at + tsize:at + tsize + fsize]

def tokens(dic, value):
    _, tok, feat = dic
    for i in range(value >> 8, (value >> 8) + (value & 255)):
        l, r, _, cost, f, _ = struct.unpack_from("<HHHhII", tok, i * 16)
        yield l, r, cost, feat[f:feat.index(b"\0", f)].decode("utf-8")

def prefixes(da, key):
    """All words that key begins with: (length in bytes, value)."""
    b = da[0]
    for i, c in enumerate(key):
        if da[b * 2 + 1] & 0xffffffff == b and da[b * 2] < 0 and i: yield i, -da[b * 2] - 1
        p = b + c + 1
        if p * 2 + 1 >= len(da) or da[p * 2 + 1] & 0xffffffff != b: return
        b = da[p * 2]
    if da[b * 2 + 1] & 0xffffffff == b and da[b * 2] < 0: yield len(key), -da[b * 2] - 1

def wide(text): # as text2mecab does
    return "".join(chr(ord(c) + 0xFEE0) if "!" <= c <= "~" else "\u3000" if c == " " else c
                   for c in text)

system, unknown = load("sys.dic"), load("unk.dic")
words = {}
pieces = set("０１２３４５６７８９、。？！・「」　")
for line in open(texts, encoding="utf-8"):
    for piece in re.split(r"\{.\}", line.rstrip("\n")): pieces.add(wide(piece))
for piece in pieces:
    for i in range(len(piece)):
        for size, value in prefixes(system[0], piece[i:i + 24].encode("utf-8")):
            words.setdefault(piece[i:].encode("utf-8")[:size], value)
entries = []
for word, value in words.items():
    entries += [(word, *t) for t in tokens(system, value)]
entries.sort(key=lambda e: e[0])
for kind in ("KATAKANA", "DEFAULT"): # names that the player made up; anything else
    value = [v for n, v in prefixes(unknown[0], kind.encode()) if n == len(kind)][0]
    found = [t for t in tokens(unknown, value) if t[3].startswith("名詞,一般" if kind == "KATAKANA" else "記号")]
    entries.append((b"", *found[0]))

d = open(f"{folder}/matrix.bin", "rb").read()
lsize, rsize = struct.unpack_from("<HH", d)
# Of a pair of words the left one counts with its right number, and the other way round.
rights, lefts = sorted({0} | {e[2] for e in entries}), sorted({0} | {e[1] for e in entries})
ri, li = {v: i for i, v in enumerate(rights)}, {v: i for i, v in enumerate(lefts)}
matrix = b"".join(d[4 + 2 * (r + lsize * l):][:2] for l in lefts for r in rights)

pool, places = bytearray(), {}
def place(data):
    if data not in places:
        places[data] = len(pool); pool.extend(data + b"\0")
    return places[data]
table = b"".join(struct.pack("<IIHHhH", place(w), place(f.encode("utf-8")), li[l], ri[r], cost, len(w))
                 for w, l, r, cost, f in entries)
open(out, "wb").write(b"PMVD" + struct.pack("<IHHI", len(entries), len(rights), len(lefts), len(pool)) +
                      table + matrix + bytes(pool))
print(len(words), "words,", len(entries), "entries,", len(rights), "x", len(lefts), "costs,",
      20 + len(table) + len(matrix) + len(pool), "bytes")
