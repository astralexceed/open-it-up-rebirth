# Open It UP: Rebirth Reimplementation

An open-source reimplementation of the **Pump It Up: Rebirth** (2002) engine, made to play the game on modern platforms without the original arcade hardware. It follows Open It UP: 1st, 2nd, 3rd, 3rd SE, The Collection, Perfect Collection, EXTRA, The Premiere, The PREX and The Premiere 2 Reimplementation.

Rebirth was released only in South Korea. It is an earlier build of the game that became **The Premiere 2**: the same new engine (the one that gave Rebirth its name), the same charts and nearly the same program, with its own song list, covers, title loop and help screen, a service menu in Korean and its own lock chip. This port started from Open It UP: The Premiere 2 and was then checked function by function against Rebirth's own `PIU.EXE`.

> **New, in testing.** The whole machine runs: attract loop and demo, title, how-to-play screen, the mode and song carousels, the game in every mode (Normal, Hard, Crazy, Half-Double, Double, Battle and Division), results, the extra stage and the service menu, all checked against the game's own program. There is little footage of the original to compare with, so expect small differences.

> This repository contains no game files. You need your own copy to play.

> **Web version:** it only works from a web server. Double-clicking `piu.html` will not load the game. See [Web version](#web-version).

## About

Open It UP replicates the behavior of the original binary: game rules, timing, scoring, the life bar, screens, the service menu and game modes. The goal is to behave like the machine, not to reinterpret it. That is why the game runs at a fixed 60 frames per second, at any resolution you want, and why **the original's bugs are kept on purpose** (see [Original bugs kept on purpose](#original-bugs-kept-on-purpose)): they are part of how the machine played.

- **Open source.** All the code in this repository is under the [MIT](LICENSE) license. Anyone can study it, fix it or port it.
- **BYOG: bring your own game.** The engine includes no images, music, charts or code from the original game. The launcher reads a backup of your own copy and extracts the files once, on your own computer. Nothing is uploaded anywhere.
- **100% AI-assisted.** This project was made entirely with the help of artificial intelligence. We aim to make the game available and preserve it, not to produce handcrafted work. Fixes are welcome.
- **Preservation.** We support the preservation and rescue of abandonware. Arcade games depend on hardware that ages and disappears, and this is an attempt to keep this one playable.

### What Rebirth brings

- **A new engine.** Charts are `.STX` files with up to 50 sections, each with up to 10 alternative parts; rows have 10 cells for both players; speed, tempo and start live in each part.
- **Seven modes:** Normal, Hard, Crazy, Half-Double, Double, Battle (two players, Hard then Crazy songs) and **Division**, where how you play a section picks the next one.
- **36 songs**, all of them new, from *Dr. M* to *Will-O-The-Wisp* and the Korean songs of the list, with their own covers and title pictures.
- **Its own lock.** The disc's files are encrypted and the machine needs its security chip (a Namco CAT702) to read them. Rebirth's chip is not The Premiere 2's. The extractor answers the chip's questions with a model of it, recovered from the 100 questions and answers stored in `PIU.EXE` itself, so no dump of a board is needed.

### How it differs from The Premiere 2

Comparing both programs function by function, only about two dozen of the game's functions differ; the game itself (charts, judging, life, scoring and modes) is the same.

- **Song list:** only the 36 new songs (The Premiere 2 adds songs of the earlier games), and 40 seconds to choose one (The Premiere 2: 60).
- **Title:** its own loop (`82K.DAT`, 616 frames), and the year **2002** printed in its corner.
- **How to play:** `03K.DAT`, whose picture shows the Rebirth logo.
- **Credits:** no limit (The Premiere 2 stops at 9); the CREDIT label moves left as the number grows.
- **Service menu** in Korean, with no COIN2 SETTING and no COIN 2 counter; LANGUAGE stays on Korean (see [Service menu](#service-menu)).

## Download and play

Download your version from the **Releases** section of this repository. None of them include game files.

| Version | File | Status |
|---|---|---|
| Windows | `.exe` | New, in testing |
| macOS (Apple Silicon) | `.zip` with the `.app` | New, in testing |
| Web | `.zip` (needs a web server, see [below](#web-version)) | New, in testing |

You will need these files from your own copy:

| File | Purpose | Required? |
|---|---|---|
| Rebirth's CHD (any file name) | BGAs, steps, sprites, jackets, title pictures and the music | Yes |
| `piu10.u9` | Extra sound effects (grades, coins, menus and more), the same file the O.B.G. uses | No, but those effects will be missing |

To make the CHD from a BIN/CUE backup, use `chdman` (part of MAME's tools, for example from `brew install rom-tools`):

```
chdman createcd -i game.cue -o game.chd
```

The launcher checks the disc's contents, not the file's name. It needs Rebirth's disc (with `BGA/0971.DAT` and a `PIU.EXE` that calls itself `PUMP IT UP (REBIRTH / %d)`). The disc is a mixed CD: two audio tracks, then the data track; `chdman` keeps them all.

**Windows.** Put the `.exe` in its own folder and open it. The program is not signed, so Windows may block it: choose **More info > Run anyway**.

**macOS.** Unzip the file, put the `.app` in its own folder and open it. It is not signed by Apple, so macOS will block it the first time: allow it in **System Settings > Privacy & Security > Open Anyway**.

To modify the game or compile it yourself, see [BUILDING.md](BUILDING.md).

### Web version

The web version **needs a web server**. If you double-click `piu.html`, the browser opens it as a local file and blocks the storage the game needs, so it will not load.

1. Unzip `OpenItUPRebirth-Web.zip` into its own folder.
2. Open a terminal in that folder and start a local server ([Python](https://www.python.org/downloads/) required; on Windows, use `py` if `python3` is not found):

   ```sh
   python3 -m http.server 8000 --bind 127.0.0.1
   ```

3. Open <http://localhost:8000/piu.html> in a recent browser with WebGL 2 (Chrome, Edge, Firefox or Safari). Keep the terminal open while you play; `Ctrl+C` stops the server.

Any other web server works too. To put it online, upload the contents of the `.zip` to a static host served over **HTTPS**. Never upload the game files: each visitor picks their own copy, and it is extracted in their browser.

### Updating and saved data

Download the new version and replace the program. On Windows and macOS, keep the `Data` folder next to it so you don't have to extract again. On the web, reload the page with `Cmd+Shift+R` or `Ctrl+Shift+R`.

| Version | Extracted files | Settings, controls and the machine's settings |
|---|---|---|
| Web | That site's browsing data | That site's browsing data |
| macOS and Windows | `Data` folder, next to the game | `Data/settings.json` and `Data/eeprom.bin` |

On the web, clearing the site's data means extracting again. If macOS or Windows cannot write next to the program, they use `~/Library/Application Support/Open It UP Rebirth` or `%LOCALAPPDATA%\Open It UP Rebirth`. Other versions of Open It UP keep their files apart, so they can live side by side.

## How to play

1. In the launcher, choose the game's CHD (any file name) and, if you have it, `piu10.u9`. You only do this once.
2. Adjust the settings, such as the aspect ratio and screen filter (turn on [AUTO PLAY](#auto-play) if you play without a dance pad), then press **Launch game**. Launching is like turning the machine on: it starts with no credits.
3. Insert coins. By default, 5 coins are 1 credit, and each player pays one credit.
4. Step on the **center** of your pad on the title screen.
5. On the mode carousel, the lower corners turn it; step on the **center twice** to choose the card in the middle, before the 20-second countdown ends.
6. On the song carousel, the lower corners turn it (hold them to keep turning). Step on the center once to mark the song in the middle (its preview plays half a second later) and again to play it. You have 40 seconds.
7. Step on each arrow as it reaches the fixed arrows at the top.

With SHOW HELP on (and GAME MODE Normal), a how-to-play screen comes before the mode carousel. While nobody plays, the attract loop has seven turns: the logo, the title, a pause, a demo song, the logo, the title and another demo song. (The loop shows the how-to-play screen instead of the first demo only with a LANGUAGE other than Korean, which Rebirth does not offer.)

A second player can join on either carousel by stepping on their center panel, if there is a credit (not in Double, and not while the fourth card or the fourth song of the list is in the middle; see [bugs](#original-bugs-kept-on-purpose)).

### Controls

These are the default keys.

| Panel | Player 1 | Player 2 |
|---|---|---|
| Up-left ↖ | `Q` | `U` |
| Up-right ↗ | `E` | `O` |
| Center ● | `S` | `K` |
| Down-left ↙ | `Z` | `M` |
| Down-right ↘ | `C` | `.` |

| Action | Key |
|---|---|
| Insert coin (COIN1) | `5` or `6` |
| Service menu: open and move (TEST) | `F2` |
| Service menu: select (SERVICE) | `F3` |
| CLEAR button | `F4` |
| Back to the launcher (turns the machine off) | `Esc` |
| Close the game | `Cmd+Q` on macOS, `Alt+F4` on Windows |

On some Macs the `F` keys need `Fn`. Game keys do not work in the launcher. Outside the service menu, SERVICE also counts as a coin (counted apart in BOOKKEEPING). The board has a second coin slot, COIN2, which Rebirth's menus leave out; the port has no key for it. CLEAR empties the coins.

To change them, open **Additional settings > Map controls** in the launcher. Click a panel, coin or service button, press the key you want, and press **Save** when you are done. A key cannot be used for two things. **Reset** restores the defaults, and `Esc` cancels. `Esc` cannot be assigned.

### Audio calibration

If the music feels out of step with the arrows, open **Additional settings > Calibrate audio** in the launcher. Listen to the beat, press any key on each one 20 times, and press **Save**. The arrows then wait for what you actually hear. It does not change the game's rules or timing windows. Calibrate again if you change speakers or headphones. **Set to 0** turns it off.

### Adaptive aspect ratio

**Adaptive (fills the screen)** in **Aspect ratio** stretches the game to the whole window, or the whole screen in fullscreen, whatever its shape: 16:10 like many Macs, 21:9, or a window you resized. **Original (4:3)** keeps the shape of the arcade monitor and **Widescreen (16:9)** stretches it to 16:9. Adaptive is not part of the original game.

### CRT Filter

**Screen filter** lets you play as if on an arcade monitor. **CRT Filter** works with every aspect ratio. **CRT Filter (Bezel)** is only offered with **Widescreen (16:9)**: the game keeps its 4:3 shape inside a 16:9 bezel. Both have soft scanlines on the game's 480 lines, the fine grid of a tube and a little glow around bright things. The game is still drawn at your screen's resolution, so nothing gets blurry. They only change how it looks, not the game, and they are not part of the original game.

The bezel is `Data/crt/bezel.png`, next to the game; it is written there the first time you use **CRT Filter (Bezel)**. To use another one, replace that file with a PNG of any size whose middle is see-through: the game puts the picture in the see-through window, and the frame's shadow falls on its edges. If the file cannot be read, the game goes back to the one it carries. The web version uses `bezel.png` next to `piu.html`.

### AUTO PLAY

To follow the songs without a dance pad, turn on **AUTO PLAY (every arrow PERFECT)** in **Additional settings**. The machine steps every arrow on its exact time and judges it PERFECT; your own steps still light the pads but do not count. It works in every mode, with one or two players. In Division it also chooses for you: at each choice section it picks at random to step the G, the W, both or neither, so the songs change from play to play.

Songs played with AUTO PLAY count like any other: the score and the grade show them, and they can earn the [bonus stage](#bonus-stage). It is saved with the other settings, so remember to turn it off when you want to play for real. It is not part of the original game and does not change the demo.

### Anti screen burn

Rebirth draws two things on every other frame, so they flicker 30 times a second (on a CRT they looked half bright): the red warning by the life bar when STAGE BREAK can end the game, and the DEMO sign of the attract loop. The life bar itself no longer flickers in this version. Shown for a long time, that flicker can leave marks on some modern screens. Turn on **Anti screen burn (no flicker)** in **Additional settings** and they stay on screen without flickering, at the brightness the flicker gives to the eye. It only changes how they look, not the game, and it is not part of the original game.

## Game rules

### Judging

Each row is judged as a whole: the worst judgment of its arrows counts once. The windows are in sixtieths of a beat around the row, and LEVEL in the service menu chooses them:

| LEVEL | PERFECT | GREAT | GOOD | BAD |
|---|---|---|---|---|
| 1. Easy | -12 to 7 | -17 to 12 | -22 to 17 | -27 to 22 |
| 2. Normal | -10 to 5 | -15 to 10 | -20 to 15 | -25 to 20 |
| 3. Hard | -8 to 3 | -13 to 8 | -18 to 13 | -23 to 18 |

A row that goes past the BAD window with an arrow not stepped is a MISS. **GOOD breaks the combo.**

Double and Half-Double judge their ten panels differently: a step marks its arrow in the first row of the window, and while that row still has arrows left, the step goes on to mark the next row too. A row is judged when all its arrows are marked, by the window of its last step (there is no worst-of), and a MISS can come in the first row of a section.

### Score and life

| Judgment | Score | Life |
|---|---|---|
| PERFECT | 1,000, and from a combo of 4 on, 1,000 + 100 x combo more | + gain x 12 / 1000, then gain + 20 |
| GREAT | 500, and from a combo of 4 on, 500 + 100 x combo more | + gain x 10 / 1000, then gain + 16 |
| GOOD | | |
| BAD | | -50, gain - 350 |
| MISS | | loses a quarter of itself and 20 more, gain - 700 |

The life starts at 500. The gain stays between a minimum and a maximum set by LEVEL (200 to 1,000, 100 to 900 and 0 to 800; it starts at 500, 300 and 100). The ratio that decides the grade is (PERFECT + 0.9 GREAT + 0.6 GOOD - 0.5 BAD - MISS + 0.03 x max combo) / arrows; in Event mode the max combo does not count.

### Stages

A stage is cleared with a ratio of 0.6 or more (the first stage in Normal is always cleared). With STAGE BREAK on, a life of 0 ends the game, and 50 MISSes in a row end it at any time. After three stages, a player with a ratio of 0.9 or more in all three plays an **extra stage**. The results show one of six grades: a ratio of 1.0 or more with no MISS, then 0.9, 0.8, 0.7, 0.6 and below; Battle shows a winner and a loser instead.

### Division

Division charts are made of sections. Each section has up to ten parts, and each part says which counts (PERFECTs, GREATs, MISSes, the special arrows stepped...) lead to it. Stepping a special arrow picks the next section's part: the last one whose ranges hold your counts, or the first part if none does. Every section starts its counts from zero.

- **The letters.** In a choice section, ATTENTION – CHOICE SECTION blinks on the screen and two special arrows come down with the others: a turquoise **G** (GROOVE) and a pink **W** (WILD). Step the G, the W, both or neither: that picks how the next section goes. Stepping a letter shows its sign for a moment, in place of the judgment.
- **The sign at the bottom** (GROOVE, WILD or NORMAL STYLE) belongs to the part being played now, so it changes when the next section starts, not when you step a letter. Stepping both letters can lead to a NORMAL STYLE part.
- **The list.** 23 of the 36 songs have a Division chart. Their level in `STAGE.CFG` is 99, which the list draws as Division's own level picture instead of a number.
- **No Random:** the Random code does nothing in the Division list, and its icon turns red there.

## Codes

Enter them by stepping on the panels on either carousel (modes or songs). The keys shown are the defaults. Each player has their own, and only a player who has joined can enter them. Entering a code again turns it off. The program remembers each player's last six panels and looks for codes of three, five and six panels.

The panels also play on those screens: the lower corners turn the carousel and the center marks the card in the middle. Stepping on the center twice in a row without turning the carousel in between chooses it.

| Code | Sequence | P1 keys | P2 keys | Effect |
|---|---|---|---|---|
| Speed | ↖ ↖ ↖ | `Q Q Q` | `U U U` | x2 → x3 → x4 → x1, and Random speed off. |
| Random speed | ↗ ↗ ↖ ↗ ↘ | `E E Q E C` | `O O U O .` | A new speed (x1 to x4) every 48 rows. Turns the fixed speed off. |
| Vanish | ↗ ↗ ↖ ↗ ↖ | `E E Q E Q` | `O O U O U` | The arrows fade out before reaching the receptors. |
| Mirror | ↖ ↖ ↗ ↖ ↙ | `Q Q E Q Z` | `U U O U M` | Mirrors the arrows. |
| Random | ↖ ↖ ↗ ↖ ↗ | `Q Q E Q E` | `U U O U O` | Each row's arrows fall on random panels. Not in Division, where its icon turns red. |
| No arrows | ↖ ↗ ↖ ↘ ↙ | `Q E Q C Z` | `U O U . M` | The arrows are not drawn, but they still count. |
| Difficulty | ↗ ↗ ↗ | `E E E` | `O O O` | Song list only, in Normal, Hard or Crazy: Normal → Hard → Crazy → Normal, with that difficulty's list. In the other lists it only plays its sound. |
| Clear all | ↖ ↗ ↖ ↗ ↖ ↗ | `Q E Q E Q E` | `U O U O U O` | Removes all of that player's codes. |

- Every panel stepped on the carousels plays a sound, even on the pad of a player who has not joined; a code that changes something plays another.
- These are the same codes as The Premiere 2. The later games (The PREX 2 on) moved to codes of nine panels ending on the center.

## Work in progress

The whole game is read from the binary and checked by the tests (every chart of the disc plays to the end with AUTO PLAY and no MISS). What the binary can't show is how the machine's screen looked; captures of the real game are welcome to compare.

## Secrets and curiosities

- **Made the same afternoon as The Premiere 2.** Rebirth's disc volume, `20020311`, was created on March 11, 2002 at 14:25; The Premiere 2's, with the same name, nine minutes later. Their BGAs are the same files except for the title loop, the how-to-play screen, the covers and one song's background.
- **"2002" in the corner.** The title screen prints the program's version in its upper right corner, in white over a black shadow, and the service menu ends with `PUMP IT UP (REBIRTH / 2002)`. In The Premiere 2 the function that gives that number is empty and the title prints garbage instead.
- **The service menu writes its own Korean.** The program carries an 8x16 font and builds each Hangul syllable from its initial, medial and final pieces, like Korean DOS programs did. The extractor saves that font as `piu.fnt`, and the port draws the menu with it.
- **STAGE BREAK is "game over".** In Korean, the option is called 게임 오버, and BOOKKEEPING is 통계 ("statistics").
- **A keyboard does things.** With a PC keyboard plugged into the machine, Esc sends it back to the attract loop, and F12 in the middle of a song ends it at once as a clear with 500 PERFECT, 400 GREAT, 300 GOOD, 200 BAD, 100 MISS, a max combo of 900 and 123456 points. The port has no keyboard for the game, so neither key does this.
- **Free play shortens the attract loop.** The logo, the help and the demo end as soon as there is a coin, and in FREE PLAY or EVENT the game counts 99 coins: only the title stays on screen.
- **The help's grey gauge is never seen.** The help screen's files carry their own `game-256.tga`, with a black and white life bar. The game's texture manager finds textures by file name, and the game's own `game-256.tga` (with the blue bar) is already loaded at power on, so the help always shows the blue one.
- **Battle has no draw on the results.** The higher max combo wins; with the same max combo, the higher score. With both the same (two full PERFECT runs of the same chart), player 1 gets WIN and player 2 LOSE. The board during the song does show the tie, as "=".
- **60 Hz.** The program opens its Voodoo screen at 60 Hz (the Mesa driver's 75 Hz default is only for programs that ask for the "best" mode), so its frame-counted animations run at the same speed in the port.
- **Two Andamiro logos in each loop.** The attract loop is a table of seven turns: logo, title, pause, how-to-play, logo, title, demo. With LANGUAGE Korean, the how-to-play turn plays a demo instead, and Rebirth only has Korean, so the loop runs logo, title, pause, demo, logo, title, demo: the logo really does show twice in every cycle. The Premiere 2 does the same with Korean.
- **22 minutes of silence.** The disc starts with two audio tracks of 10 and 12½ minutes that hold nothing but digital silence; the game's data comes after them, in a second session. Pushing the data toward the outer edge of the disc, where a CD drive reads faster, is the likely reason.
- **Zzanga slows down with a jolt.** One section of 짱가 (Zzanga) runs at 54 BPM with rows of eighths. The next section's rows are drawn with their own spacing but move at the current section's pace, so they arrive bunched together and slow down all at once when their section starts (and the other way around on the way back). It is the original's own calculation, kept as is.
- **The chip answers itself.** `PIU.EXE` keeps 100 questions for the CAT702 with the answers it expects; they were enough to rebuild the chip's key.

### Original bugs kept on purpose

- **BATTLE twice on the mode carousel.** The carousel counts its cards when it loads (five with two players, six with one). If player 2 joins on the title in the very frame it moves on, the cards roll in for one player: during the entry the cards left of the middle are off by one, and BATTLE shows twice. Once the carousel can be turned, it counts five again.

- **The Hard demo plays Normal songs.** The demo counts in the Hard list's size but takes songs from the first entries of the whole table.
- **Every step sounds twice in the carousels.** The carousel plays its own sound, and the code reader plays the same sound again for any panel.
- **Division's sections use the first part's length** to know when a section ends, whatever part is being played.
- **A letter hides an arrow's judgment.** In Division, when a G or W is stepped in the same frame as another arrow is judged, the letter's sign takes the judgment's place on screen. The arrow still counts.
- **Player 2's flashes are brighter.** After drawing player 2's life frame, the game leaves additive blending on, so player 2's receptor flashes are added to the screen while player 1's are not.
- **Receptor flashes end with a pop.** A flash fades over 16 frames, but its last frame reads one value past its alpha table and draws at full alpha.
- **TEST at the wrong moment stops the machine.** Pressing TEST in the single frame where a song is about to start sets a state that doesn't exist, and the game stays there until it is turned off.

## Service menu

Press `F2` at any time to open it. It is in Korean: 환경 설정 (SETUP MENU) with I/O TEST, EEPROM TEST, SCREEN TEST, GAME OPTION, COIN OPTION, SOUND TEST and BOOKKEEPING. SCREEN TEST adds two lines in Korean asking to fit the border to the monitor's edges and to set its colors.

| Option | Values | Default |
|---|---|---|
| GAME MODE | Normal, Event (one song per credit) | Normal |
| LEVEL | 1. Easy, 2. Normal, 3. Hard (judging windows and life) | 2. Normal |
| STAGE BREAK | Off, 1 to 4 Stage | 2 Stage |
| LANGUAGE | Korean only: the option is shown, but it cannot be changed. The menus use the English pictures | Korean |
| DEMO SOUND | Off, On | Off |
| SHOW HELP | Off, On | Off |
| COIN1 SETTING | Free play, or 1 to 10 coins per credit | 5 |

SOUND TEST plays the effects 0 to 34. Its AUDIO line does nothing: the number is never changed and always reads #00. COIN OPTION has no COIN2 SETTING, and BOOKKEEPING counts COIN 1 and SERVICE only.

## Disclaimer

This is a fan project with no affiliation with Andamiro or the Pump It Up rights holders. Trademarks and game content belong to their respective owners. Only use files obtained from a legal backup of your own copy.

## Thanks

The setup screens use the [Inter](https://github.com/rsms/inter) typeface, under the [SIL Open Font License](assets/fonts/OFL-Inter.txt).

To the whole Pump It Up community: to everyone who has kept the machines alive, documented the game and kept dancing for more than 25 years. This is for you. We hope you enjoy it.
