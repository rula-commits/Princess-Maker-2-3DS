# PM2X for New Nintendo 3DS

Unofficial 3DS version of PM2X, the Princess Maker 2 engine. No game data is included.

## Install

1. Install `pm2x.cia` with FBI, or copy `pm2x.3dsx` to `3ds/pm2x/` on the SD card for
   the Homebrew Launcher. You need only one of the two.
2. Copy the files of your own Japanese PC-98 Princess Maker 2 (`LIBINDEX.DIR`,
   `TXRT.LBX`, `NAMEFILE.EMS` and all the others) to `3ds/pm2x/game/`.
3. Put a PC-98 font there too, as `FONT.BMP` (see "The font").

The [main README](../../README.md#game-files-you-need) lists every file and explains how the
game stores its data.

Only the original, unpatched Japanese PC-98 version works. PM2X checks this.
Sound needs `sdmc:/3ds/dspfirm.cdc`, as in other homebrew (dump it with DSP1).

## Controls

| Control | What it does |
| --- | --- |
| Touch screen | Point and click |
| Circle Pad | Move the pointer |
| L or ZL / R or ZR | Left / right click |
| D-pad, A, B | Arrow keys, Enter, Esc |
| X (hold) | F3, runs text fast |
| SELECT | Skip the opening |
| START | Space |
| Y | Zoom the top screen in around the pointer, and back |
| L+R+Y | Switch between the sharp (800-dot) and normal top screen |

## Bottom-screen menus

When a menu opens, its choices appear as big buttons with English under the
Japanese. 全体画面 (Picture) shows the whole game picture instead; メニュー (Menu)
below it brings the buttons back. 戻る (Back) cancels, where the game allows it.

Shops and belongings show six cards at a time, with effects and prices.
Entering names, birthdays, age and blood type, saving and loading, and the
Status and Profile pages are in English too. Small kana above the kanji
(furigana) show how to read them, where there is room. The adventure map keeps
the whole picture.

## The voice

A voice reads in Japanese: the title and question of a menu, what the characters say, the
story, status pages, prices and effects. While it is on, the first tap on a button reads it
and the second tap chooses it. Letters and numbers, as for names and birthdays, take one tap.
"声 Voice" on the main menu turns it off or on; `voice.txt` keeps the choice.
The music gets quieter while it speaks.

The voice is made in the 3DS, without internet, by a small version of Open JTalk. Sexual
lines are not read.

Recordings can take its place. If `3ds/pm2x/voice.pack` is there, its lines are used and
the small voice says only the rest, such as lines with your daughter's name. To make a pack,
record the lines on a PC and build it with `make_voice_pack.cpp`, which describes the
format. Recordings of the game's text are for your own use and not in this repository.

## The story in English

When the game shows a text that has a translation, the English appears at the
bottom of the touch screen. Tap anywhere to go on. The whole game is covered:
opening, daily life, lessons, work, adventures, events, festivals and endings.
Sexual lines, and scenes that pair the daughter with her father or butler, are
left out; a short note in brackets appears instead. Readings of the names in the
staff credits are best guesses.

PM2X notes each line without English, once, in `3ds/pm2x/story.txt` (Shift-JIS).

The tables `story_english.tsv` and `letter_english.tsv` do not contain the game's
Japanese text, only a length and a fingerprint of each line, so the translation is of
no use without your own copy of the game. To add a line, put the Japanese from
`story.txt`, a tab and the English in the table, then run in `platform/n3ds`:

    python3 make_story.py --hide story_english.tsv story_english.tsv
    python3 make_story.py story_english.tsv story_english.inc

The first command turns the Japanese into a fingerprint; run it before you share the
file. The pages that scroll by after the last birthday (her letter, the results, the
credits) are written in pieces and have their own table:

    python3 make_story.py letter_english.tsv letter_english.inc kLetter

とばす (Skip opening) below the picture, or SELECT, runs the opening to its end.

To change or add English, edit `menu_english.tsv` and run, in `platform/n3ds`:

    python3 make_menu.py menu_english.tsv small_font.bdf menu_english.inc

## Achievements

Open them with 実績 (Achievements) on the main menu. There are 187: endings,
jobs, lessons, festivals, growing up, reputation, the castle, adventures and
secrets. They only read the game's own counters and never change the game or its
saves. All saves share one list, kept in `3ds/pm2x/awards.txt`. Delete that file
to start over. To change names or goals, edit `awards.tsv` and run
`python3 make_awards.py awards.tsv awards.inc`.

## Self-test

On the start screen, when files are missing, press X. It checks the screens,
touch, font, sound and saving. Press X again there to try the menus.

## The picture

The game draws 400 rows, the top screen has 240. The game also mixes colors from rows
and dots of two colors, which turn into stripes when shrunk plainly. So the top screen averages
four copies of the picture, one dot apart: mixed colors become even. It then sharpens the edges. Y shows part of the
picture dot for dot, with the game's own rows.

Letters 16 rows high end up with fewer than 10, too few for many kanji. So text in windows
is laid over the small picture again with a bold font made for 12 rows, in the same place
and color. Where rows stand too close for that, as in the name plate and in tables, the
game's own letters stay. Y and the bottom screen always show the game's own letters.

During a job or a lesson the bottom screen shows only its moving picture, dot for dot,
with the English text below it.

## Speed

Differences from the PC version, all on the 3DS only:

- A small thread reads the buttons and the touch screen 250 times a second, so a
  light tap between two pictures still counts.
- Only lines of the picture that changed are drawn again (`n3ds_frame.cpp`). A test
  compares this with the engine's own pictures, dot for dot.
- After each step the engine copies only the state that the screen needs.
- Texts appear at once instead of letter by letter, except in the opening.
- The save screen never asks for a floppy disk.

When the game ends, `log.txt` says how fast pictures were drawn.

## Saves and log

Saves are `F1xx.GNX` in `3ds/pm2x/game/`. Saving over a slot keeps the older one
as `.GNX.BAK`. If something goes wrong, `3ds/pm2x/log.txt` says what.

## Not included

General MIDI and MT-32 music. The game's FM soundtrack is used.

## The font

The game's Japanese text needs `FONT.BMP`, a picture of the PC-98's letters. It is not
in this repository. A dump of a real PC-98 font looks most like the original;
`make_font.py` makes one from Shinonome, a public-domain font.

## Build

**Windows:** install devkitPro (https://github.com/devkitPro/installer/releases) with
"3DS Development" ticked, then double-click `build-3ds.bat` in the main folder. It can
download `makerom`, which makes the `.cia`.

**Linux and macOS:** install devkitPro's `3ds-dev` package, then run:

    bash platform/n3ds/build.sh

For the `.cia`, get `makerom` from https://github.com/3DSGuy/Project_CTR/releases
and add it:

    MAKEROM=/path/to/makerom bash platform/n3ds/build.sh

The result is in `build-n3ds`. GitHub builds it with a normal devkitPro install after every
change, on Windows and on Linux.

## Where things are

| File | What it does |
| --- | --- |
| `platform/n3ds/n3ds_main.cpp` | Start-up, file checks, log |
| `platform/n3ds/n3ds_sdl.cpp` | Screens, touch, buttons, sound output |
| `platform/n3ds/n3ds_menu.cpp` | Bottom-screen menus |
| `platform/n3ds/n3ds_awards.cpp` | Achievements |
| `platform/n3ds/n3ds_frame.cpp` | Draws only what changed |
| `platform/n3ds/n3ds_files.cpp` | Writes files in the background |
| `platform/n3ds/n3ds_letters.cpp`, `letters.bin` | Sharp letters on the top screen |
| `platform/n3ds/n3ds_voice.cpp` | The voice: what to say when, recordings, sound |
| `platform/n3ds/n3ds_voice_speech.cpp` | From text to speech, with Open JTalk |
| `platform/n3ds/n3ds_voice_words.cpp` | Splits sentences into words |
| `platform/n3ds/voice_words.dic`, `voice_mei.htsvoice` | Its dictionary and voice |
| `platform/n3ds/make_letters.py`, `make_voice_dictionary.py`, `make_voice_pack.cpp` | Make those files |
| `platform/n3ds/story_english.tsv` | English for the story |
| `platform/n3ds/letter_english.tsv` | English for her letter, the results and the credits |
| `platform/n3ds/kana_font.inc` | Furigana letters, from the Misaki font |
| `platform/n3ds/awards.tsv` | Achievement names and goals |
| `platform/n3ds/menu_english.tsv` | English for the menus |
| `platform/n3ds/n3ds_selftest.cpp` | Self-test |
| `platform/n3ds/n3ds_no_midi.cpp` | Stands in for MIDI music |
| `platform/n3ds/pm2x.rsf` | Settings for the `.cia` |
| `platform/n3ds/make_font.py` | Makes `FONT.BMP` from BDF fonts |

Based on https://github.com/Haro-anise/PM2X, commit 7af31c4. Changed engine files:
`src/pc98_save.cpp`, `src/pc98_video_presenter.cpp`, `src/resource_provider.cpp`,
`src/sdl_audio.cpp`, `src/native_main.cpp`, `src/game_state_view.cpp`,
`src/pc98_script_session.cpp`, `src/pc98_script_session_natives_editor.cpp`,
`src/pc98_script_session_natives_text.cpp`, `src/pc98_script_session_save.cpp`,
`src/pmbasic_guest_memory.cpp`,
`src/pc98_vtx_writer.cpp`, `src/pmbasic_runtime.cpp`, `CMakeLists.txt`,
`include/pm2/pc98_vtx_writer.hpp`, `include/pm2/sdl_audio.hpp`,
`include/pm2/pc98_script_session.hpp`, `include/pm2/pmbasic_guest_memory.hpp`,
`include/pm2/resource_index.hpp`, and `opnafm.c`, `opnassg.c` and `opnassg.h` in
`third_party/98fmplayer/libopna`.
