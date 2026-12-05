# Building Open It UP: Rebirth Reimplementation

You only need this if you want to modify the game or prefer to compile it yourself. To just play, see the [README](README.md).

Download this repository and open a terminal in its folder. Then run the script for your platform. On macOS and Windows, the result is saved in a folder on your **Desktop**, and the script tells you where it went.

| Version | Command | Output |
|---|---|---|
| Web | `sh run-web.sh` | `build-web/`, served on `localhost:8000` |
| macOS | `sh run-mac.sh` | `Desktop/Open It UP Rebirth/` |
| Windows, from a PC | `run-windows.bat` | `Desktop\Open It UP Rebirth\` |
| Windows, from macOS or Linux | `sh run-windows.sh` | `Desktop/Open It UP Rebirth (Windows)/` |

Building downloads [libchdr](https://github.com/rtissera/libchdr) (BSD-3) and, on macOS and Windows, [SDL2](https://github.com/libsdl-org/SDL) (zlib) and [minimp3](https://github.com/lieff/minimp3) (CC0, to play the MP3 music), all pinned to an exact commit. The web version plays the music with the browser. The first build takes a few minutes.

Rebuilding only replaces the program, so the `Data` folder next to it is kept.

## Web

**Requirements:** [Emscripten](https://emscripten.org), CMake 3.20 or newer, Git and Python 3.10 or newer. On macOS: `brew install emscripten cmake git python`. On Windows, use WSL.

```sh
sh run-web.sh
```

The game reads its files from the browser while it runs, so it is built with Asyncify (Emscripten 3.1 or newer). The script builds the game and starts a local server. Leave it running and open <http://localhost:8000/piu.html>. Press `Ctrl+C` to stop it.

To distribute it, you need these six files from `build-web/`:

- `piu.html`, `piu.js`, `piu.wasm`
- `piu_extract.js`, `piu_extract.wasm`, `extract_worker.js`

## macOS

**Requirements:** macOS 11 or newer, Apple's command line tools (`xcode-select --install`), CMake 3.20 or newer and Git. With Homebrew: `brew install cmake git`.

```sh
sh run-mac.sh
```

The app is saved in `Desktop/Open It UP Rebirth/` and opens by itself. If a copy was already open, the script closes it first. macOS may ask for permission to use the Desktop: accept it. Build details are written to `build-mac.log`.

## Windows

The Windows version of Rebirth has not been tested on a Windows PC yet.

**From a Windows PC.** Requirements: Windows 10 or newer, [CMake](https://cmake.org/download/) 3.20 or newer, [Git](https://git-scm.com/download/win) and Visual Studio with the **Desktop development with C++** workload. Double-click `run-windows.bat` or run it in a terminal.

```bat
run-windows.bat
```

The game is saved in `Desktop\Open It UP Rebirth\` and opens by itself. Build details are written to `build-windows.log`.

**From macOS or Linux.** Requirements: CMake, Git and mingw-w64. On macOS: `brew install cmake git mingw-w64`.

```sh
sh run-windows.sh
```

The game is saved in `Desktop/Open It UP Rebirth (Windows)/`. Copy that folder to a Windows PC and open `Open It UP Rebirth.exe`. Nothing else needs to be installed.

## Packaging a release

On a Mac with all the requirements above installed, run:

```sh
sh package-release.sh
```

It builds the three versions and leaves these files in `release/`, ready to upload to a GitHub release:

- `OpenItUPRebirth-Windows.exe`
- `OpenItUPRebirth-macOS.zip`, with the `.app`
- `OpenItUPRebirth-Web.zip`, with the six web files

The script stops without packing anything if a program contains the path of the account that built it.

## Tests

The tests do not need any game files.

```sh
cmake -S . -B build && cmake --build build && ctest --test-dir build
```

## The 60 FPS limit

The game is limited to 60 frames per second because that is how it was made, and some things depend on the frames drawn. To see what happens without the limit, uncomment `#define PIU_UNLOCK_FPS` in `src/core/frame_limiter.h`. Do it at your own risk.

## Project structure

| Folder | Contents |
|---|---|
| `src/core` | Game rules, screens and clock, independent of the platform |
| `src/render` | OpenGL drawing |
| `src/extractor` | CHD reading (the data track, in the disc's second session) and conversion of Rebirth's formats and its CAT702 model |
| `src/platform` | Web and desktop adapters |
| `assets/icons` | Game icon |
| `cmake` | Building for Windows from macOS or Linux |
| `web` | Launcher of the browser version and the extraction worker |
| `tests` | Engine tests |
| `tools` | Generates the font data of the setup screens and the icon |

## How Rebirth's files are read

All of this was read from Rebirth's own program (`PIU.EXE`, a DOS/4GW executable) and checked against every file of the disc.

- **The lock.** The game asks its security chip, a Namco CAT702, to transform 8-byte blocks; every key of the disc comes from it. `PIU.EXE` keeps 100 questions for the chip with the answers it expects (questions of 1 to 14 bytes, answers right after them). The chip's 8-byte key (`FC F9 08 10 E2 C2 40 80`, not The Premiere 2's) was solved from those 100 pairs and is in the extractor, with the model MAME documents; before decrypting anything, the extractor checks it against all 100 answers of the user's own `PIU.EXE`.
- **Music** (`AUDIO/*.AUD`) and **title pictures** (`TITLE/*.PNZ`): a 4-byte Adler-32, a 1 KB block K, then the data. The chip's answer to K, 16 bytes at a time, is a 1 KB table; each byte is bit-reversed and XORed with the table, starting at the checksum. Inside are MP3s and 640x480 PNGs. `002`, `003` and `004` are the selection, how-to-play and title music; `Dnnn` the previews.
- **Resource files** (`BGA/*.DAT`, version 3): a 24-byte header and 44-byte entries XORed with a byte that starts at 0x5C and grows by 0xC1. Each entry has a name, a size, an offset, an Adler-32 and a 16-byte K; the file is XORed with the chip's answer to K, whose bytes grow by 0x54 each time they are used.
- **Steps** (`STEP/*.STX`, "STF4"): a 0x120-byte header with the offsets of 9 kinds of chart (1 Normal, 2 Hard, 4 Crazy, 5 Double, 6 Half-Double, 7 Division). Each kind has 50 sections of up to 10 parts; a part is zlib data: a 128-byte head (tempo, rows per beat, start, Division's ranges, speed) and rows of 10 cells (13 in the songs taken from later games). Single kinds keep one player's cells; the extractor copies them to the other's.
- **`STAGE.CFG`**: text. `T song:bpm:title` lines, then `MODE` sections of `S level song`: Easy, Hard, Double, Half-Double, Division, Crazy, Remix Crazy (empty) and `MENU`.
- **Jackets** (`BGA/90K.DAT`): `CD26`-`CD35`, four jackets each. Which jacket belongs to each song is a table of the program (10 entries).
- **Screens.** `099.DAT` the carousels (its `02.TGA` is the countdown), `099A.DAT` the mode carousel's light, `99.DAT` the seven mode cards, `0971`-`0977.DAT` the chosen mode's animation, `LT01`-`LT03.DAT` the stages' pictures, `82K.DAT` the title, `03K.DAT` the how-to-play screen, `0991`-`0993.DAT` the list's texts by language, `83.DAT` and `083.DAT` the ends of a stage and the results. `00.DAT` has the arrows (`arrow541`-`545.sp2`, `arrowETC.sp2`) and the game's frames (`GI*`, `HGI*`, `DVM*`, `BT_MC*` `.SPR`).

- **The service menu's font**: 0x5010 bytes of `PIU.EXE` from 0x13BD40: 256 ASCII glyphs of 8x16, then the pieces of the Hangul syllables (initials, medials and finals in several sets) and the tables that choose them, as Johab fonts of Korean DOS programs did.

The library the extractor writes: `stage.cfg`, `piu.bin`, `piu.fnt`, `png/` (textures, the title pictures in `png/title/`), `spr/`, `bga/`, `charts/` and `mp3/`.
