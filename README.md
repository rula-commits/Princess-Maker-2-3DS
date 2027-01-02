# PM2X — Princess Maker 2 native engine reconstruction


https://github.com/user-attachments/assets/4a060470-7e63-414e-8857-527487e79f43


Experimental C++20 reconstruction of the 1993 Japanese PC-9801 game engine, based on the original 8086 assembly source released by [ritsuro](https://github.com/ritsuro/PrincessMaker2xPC9801). PM2X runs the game logic natively; the executable does not require a PC-98 or x86 CPU emulator.

This is an unofficial engine reconstruction. It is not a standalone copy of the game. The original Japanese PC-98 retail data and compatible bitmap font must be supplied by the user. This edition is not endorsed by the original rights holders.

## New Nintendo 3DS

This fork adds an unofficial New Nintendo 3DS version with touch menus, achievements
and English text on the bottom screen, and a voice that reads the Japanese text aloud. See [platform/n3ds/README.md](platform/n3ds/README.md).
You need your own copy of the Japanese PC-98 game; no game data is included.

## Features and status

- Native PM-BASIC interpreter, archive and image readers, indexed 16-color graphics, PC-98 VRAM/page and palette behavior.
- Game logic for character creation, scheduling, events, adventure, combat, festivals and classic saves; full playthrough and pixel-perfect parity are not yet established.
- General MIDI via an external FluidSynth shared library and user-supplied SoundFont.
- Optional MT-32/CM-32L synthesis via external Munt (`libmt32emu`) and user-supplied ROMs. The MT-32-enabled build and playback were not verified for this release.
- Linux x86-64 is the primary verified desktop configuration. The optional handheld configuration can also be built on an SDL2 host for controller and rendering tests.
- Japanese PC-9801 original retail edition only. FM background music uses the BSD-2-Clause 98fmplayer PMD/OPNA core. FM effects use an in-memory adapter for the original EFC table and a separate FM6 synthesis instance. FM6 of the music is masked while an effect owns it. This is an approximation of shared-chip behavior, not cycle-exact PMD emulation. The startup audio menu filters unavailable backends.

The engine retains the original startup MIDI selection flow and resource mapping. FM uses `.M` tracks, MT-32 uses `.MMD` tracks, and General MIDI uses the corresponding GM variants. The startup menu only offers backends that pass their runtime checks.

## Game files you need

You supply these from your own copy of the original, unpatched Japanese PC-98 version,
with its files copied off the floppies or from a hard disk install. Put them together in
one folder (on the 3DS: `3ds/pm2x/game/`).

| File | What it is | Needed |
| --- | --- | --- |
| `LIBINDEX.DIR` | Says which archive holds which file | Yes |
| `NAMEFILE.EMS` | List of the game's file names | Yes |
| `*.LBX` (59 files) | Archives with all scripts, pictures, maps and music | Yes, all of them |
| `FONT.BMP` | The PC-98's letters. It was in the computer, not in the game | Yes, see below |
| `PM2.EXE`, `PSHELL.EXE`, `INSTALL.COM` | The original program | No |
| `11110006.A` to `.L` | Small files of 512 bytes | No |

`FONT.BMP` is a black-and-white picture of 2048 x 2048 dots. Use a dump of a PC-98's font,
or make one from a free font with `platform/n3ds/make_font.py`.

Floppy images (`.FDI`, `.D88`, `.HDI`) do not work as they are: take the files out first.
At start PM2X checks `LIBINDEX.DIR` and `TXRT.LBX`, which holds the main scripts. Patched
games and versions for other computers (DOS, FM Towns, Windows) are not supported.

## How the original game stores its data

**Archives (`.LBX`).** Plain containers: the files one after another, then a table with
20 bytes for each file (name, position, size), then 6 bytes with the number of files and
where the table starts. `LIBINDEX.DIR` is a text file with name patterns such as `SSK*`,
each followed by its archive and a letter for its floppy.

| Inside | What it is |
| --- | --- |
| `.TXT` | Scripts: story, events and most rules |
| `.PT1` | Pictures |
| `.BNK`, `.MAP`, `.ATR` | Adventure maps and their pieces |
| `.M` | FM music, for the PMD sound driver |
| `.MMD` | MIDI music, for MT-32 and General MIDI |
| `.EFC` | Sound effects |

**Scripts (`.TXT`).** The text is Japanese in Shift-JIS, in the game's own language,
PM-BASIC. It is packed, and starts with the bytes `01 04`. To read one:

1. Subtract a repeating 6-byte key from the bytes after those two.
2. Unpack. The data is a row of 16-bit numbers. With the top bit clear, the number says how
   many 16-bit words follow as they are. With the top bit set, it says how many words to
   copy from earlier text, and the next number says how many bytes back. Zero ends it.
3. Put the kana back. Common hiragana are stored as one byte instead of two: `A0`-`DF` and
   `0D`-`1F`. `0C` is a new line, `0B` is the end, and `02` and `03` switch half-width
   katakana on and off.

**Pictures (`.PT1`).** A row of parts. Each has a 12-byte header (kind, x, y, width in
bytes, height, length) and data packed as in step 2, without the key. A picture part has
four layers of one bit per dot, which together give 16 colors. Other parts hold a mask,
for what is see-through, or a palette.

The code is in `src/lbx.cpp`, `src/resource_index.cpp`, `src/script_decoder.cpp` and
`src/pt1.cpp`.

## Build on Windows

Download this project (green **Code** button, **Download ZIP**), unpack it, and:

- **For the New 3DS:** install [devkitPro](https://github.com/devkitPro/installer/releases)
  with "3DS Development" ticked, then double-click `build-3ds.bat`. You get
  `build-n3ds\pm2x.3dsx`, and `pm2x.cia` if you let it download makerom.
- **For the PC:** install [MSYS2](https://www.msys2.org), then double-click
  `build-windows.bat`. You get `dist-windows\pm2x.exe`. Put your game files and `FONT.BMP`
  in `dist-windows\game` and start it.

The PC version is the plain Japanese game. The English text, touch menus and
achievements are only in the 3DS version.

## Build on Linux

Requirements: CMake 3.20+, C++20 compiler, SDL2 shared library, and POSIX threads. On Debian/Ubuntu:

```sh
sudo apt install build-essential cmake libsdl2-dev libfluidsynth3
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
ctest --test-dir build --output-on-failure
```

The FluidSynth library is dynamically loaded at runtime. Install the package appropriate to your distribution. Munt is optional: install compatible `libmt32emu` development headers and a shared library before configuring, or pass `-DPM2X_ENABLE_MT32EMU=OFF` to disable it explicitly. No network fetch is required: the 98fmplayer headless source subset is bundled and built statically.

For the optional handheld configuration, pass `-DPM2X_R36S_PORT=ON` when configuring a separate build directory. It uses SDL GameController mappings, with a raw GO-Super path for R36S, and adds fullscreen settings and callback audio. Default builds keep the desktop window and input paths. See [R36S build and deployment](platform/r36s/README-R36S.txt) for cross-compilation and controls.

The window regression uses optional retail and font fixtures. Pass `-DPM2X_JP_TEST_DATA=/path/to/game` and `-DPM2X_JP_TEST_FONT=/path/to/FONT.BMP` to enable it. CTest reports it as skipped when the fixtures are absent.

## Run

Extract the original Japanese PC-9801 retail files into a directory (including `LIBINDEX.DIR`, `TXRT.LBX`, `NAMEFILE.EMS`, and the other retail archives). Supply a compatible PC-98 bitmap font as `FONT.BMP` in that directory. The current build checks the original Japanese data fingerprints; patched or alternate editions are not supported. The original EXE is not required for normal native gameplay.

```sh
export PM2X_GM_SF2=/path/to/your/soundfont.sf2
./build/pm2x /path/to/japanese-retail-data
```

For optional MT-32 use, set `PM2X_MT32_CONTROL_ROM` and `PM2X_MT32_PCM_ROM` to the respective ROM files, or `PM2X_MT32_ROM_DIR` to a directory containing `MT32_CONTROL.ROM` and `MT32_PCM.ROM` (CM-32L equivalents are also recognized). No ROM, SoundFont or font is provided. Optional `PM2X_OPNA_DRUM_ROM` points to a user-supplied 8192-byte YM2608 rhythm ROM (rhythm samples are otherwise silent). External PMD sample banks (PPC/PPZ/PPS/P86) are not loaded by the bridge. FM fades use host PCM attenuation on the music bus only.

## Verification

See `FM98_VALIDATION.md` for Linux build, asset-free tests and private FM resource probes. The opening regressions check held F3, release, explicit PLUS, and presentation of every scroll and timer-poll frame. Set `PM2X_GEOMETRY_TRACE_PATH` to a writable path to enable geometry diagnostics. Full retail gameplay, comparison with original hardware audio, and physical handheld testing remain outside these checks.

## Upstream assembly layout

PM2X is reconstructed module by module from the original PC-9801 assembly source. The directory map below shows how the original `KOSO` modules (main, graphics, disk/EMS, windows, parameters, RPG map, music, endings, and so on) are organized upstream.

![Upstream PC-9801 assembly module directory map](dirlistPM2game.jpg)

## Rights and credits

The original assembly source is copyright (c) 2025 ritsuro, distributed under the MIT License. See [the original project README and license](https://github.com/ritsuro/PrincessMaker2xPC9801) and the preserved `UPSTREAM_README.md` and `THIRD_PARTY_NOTICES.md`. Rights in the game Princess Maker 2 belong to Takami Akai / Yonago Gainax Co., Ltd.; the original author asks that commercial use of the game system receive permission directly from the rights holder. This repository does not grant rights to the game, its retail assets, trademarks, ROMs or fonts. No retail archives, character-dialogue scripts, ending resources, or game executable are distributed in this engine snapshot. Resident cursor, icon and palette representations are derived from the published original source; the original notices apply to these materials. PM2X engine code uses MIT, subject to the original rights notices. The bundled 98fmplayer code retains its BSD-2-Clause license; see `THIRD_PARTY_NOTICES.md`.
