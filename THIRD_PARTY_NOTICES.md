# Third-party notices

## Original source

[ritsuro/PrincessMaker2xPC9801](https://github.com/ritsuro/PrincessMaker2xPC9801): copyright (c) 2025 ritsuro, MIT. The original programmer's license and game-rights notice must be preserved. See `UPSTREAM_README.md` for the original notice. Princess Maker 2 game rights: Takami Akai / Yonago Gainax Co., Ltd. The upstream author requests direct permission for commercial use of the game system. The original Music Driver P.M.D. is copyright (c) 1989 M. Kajihara (KAJA); the original resident driver is not distributed or linked here. 98fmplayer is a separate implementation of the format.

## Bundled third-party code

[98fmplayer](https://github.com/myon98/98fmplayer), version 0.1.14 from the supplied `98fmplayer-master.zip` (SHA-256 `8bd19f9b742edc6bae01185a4cfa94bef58b585d34b965ec8ee202713cb6089a`). Copyright (c) 2016, Takamichi Horikawa. BSD-2-Clause. The original license is included verbatim in `third_party/98fmplayer/LICENSE` and installed with PM2X binaries. Only the PMD/PPZ8 and portable C OPNA core and required headers are bundled. The upstream GUI, ROMs, data files and other backends are not included. PM2X's own `src/fm98.c` bridge and in-memory EFC adapter are new engine code under MIT. No PMDmini, PMDWin or FMGen source or binaries are included or linked.

## External dependencies (not bundled)

| Dependency | Role | License | Source |
| --- | --- | --- | --- |
| SDL2 | Display, input and queued PCM audio | zlib | https://github.com/libsdl-org/SDL |
| FluidSynth | Optional General MIDI synthesis, dynamically loaded | LGPL-2.1-or-later | https://github.com/FluidSynth/fluidsynth |
| Munt / libmt32emu | Optional MT-32 synthesis, shared library | LGPL-2.1-or-later | https://github.com/munt/munt |

These libraries are installed separately by the user. Their licenses and copyright notices continue to apply to them. Except for the BSD-licensed 98fmplayer source subset described above, no audio library binaries or source trees, SoundFonts, ROM images, fonts, or game-data archives are bundled.

PC-98 hardware behavior and format research is described in the relevant source comments. These comments preserve provenance of technical observations; they do not assert that the referenced programs are bundled or linked.

## New Nintendo 3DS version (`platform/n3ds`)

- `small_font.bdf` and `letters.bin`: from the Shinonome fonts, public domain.
- `third_party/open_jtalk` and `third_party/hts_engine`: parts of Open JTalk and
  hts_engine API (HTS Working Group, Nagoya Institute of Technology), modified BSD
  licence, see `COPYING` there. Changed for the 3DS: single precision, no files, no
  sound card, 24 kHz output.
- `third_party/opus`: the decoding half of Opus 1.4 (Xiph.Org and others), BSD licence, see
  `COPYING` there. Unchanged.
- `voice_mei.htsvoice`: the voice "Mei" (normal) by the MMDAgent Project Team, Nagoya
  Institute of Technology, Creative Commons Attribution 3.0, see `voice_mei.LICENSE`.
- `voice_words.dic`: words, readings and accents from the dictionary of pyopenjtalk-plus
  (NAIST Japanese Dictionary and UniDic, BSD licences, see `voice_words.COPYING`), made
  smaller and packed by `make_voice_dictionary.py`.
- `kana_font.inc`: kana from the Misaki font (Num Kadoma), which may be used and
  redistributed freely, modified or not.
- Built with libctru, citro2d and citro3d (zlib licence) from devkitPro; they are
  linked into the program and not part of this repository.
- `story_english.tsv`, `letter_english.tsv`, `menu_english.tsv`: an unofficial fan
  translation. Rights in the original game and its text stay with their owners, and
  the MIT licence of this repository does not cover them.
