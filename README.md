# Cowhop 3DS

An unofficial fan port of **Cowhop**, the mobile platformer by Cowbelly Studio, to the Nintendo 3DS.
The original Android game (v1.2.21, GameMaker Studio 2.3) can't be played officially anymore; this
port brings the full single-player game back, rebuilt in C for the 3DS, with saves on the SD card.

> Not affiliated with or endorsed by Cowbelly Studio. Cowhop, its characters, art, music and level
> designs belong to their creators. If you're from Cowbelly Studio and want this taken down or
> changed, please open an issue.

## Screenshots

<table>
  <tr>
    <td><img src="screenshots/title.png" alt="Title screen" width="260"></td>
    <td><img src="screenshots/launch-pad.png" alt="Launching from the city" width="260"></td>
    <td><img src="screenshots/into-the-sunset.png" alt="Climbing into the sunset" width="260"></td>
  </tr>
  <tr>
    <td><img src="screenshots/top-screen-play.png" alt="Playing on the top screen" width="260"></td>
    <td><img src="screenshots/pet-room.png" alt="Pet room" width="260"></td>
    <td><img src="screenshots/radio.png" alt="Cowhop Radio" width="260"></td>
  </tr>
</table>

<sub>Captured on real hardware.</sub>

## Features

- The whole game: endless climbing through the city, sky and space, every enemy, box, chest,
  power-up, pet and skin, the shop, daily gifts and all 14 trophies
- Both screens: play on the touch screen (like the phone) or on the top screen with 3D depth
- Cowhop Radio with the game's soundtrack, plus a Personal Radio for your own MP3s from the SD card
- A stats page, credits and a few secrets
- Achievement support for [3DS Achievements](https://github.com/LiamTrader43/3ds-Achievements),
  with progress counters
- Runs at full speed on Old and New 3DS

## Install

### Quick install: scan with FBI

<img src="cia/qr_install.png" alt="QR code: installs the latest cowhop.cia" width="180" align="right">

On your 3DS, open **FBI**, choose **Remote Install → Scan QR Code**, and point the camera at this
code. FBI downloads the latest `cowhop.cia` from the Releases page and installs it to the HOME Menu.
(The code always points at the newest release, so it also installs updates.) For achievements, also
copy the `achievements` folder from the release zip to your SD card.

<br clear="right">

### Install from the zip

Download `Cowhop-v1.0.zip` from the [Releases](../../releases) page and copy everything inside it to
the root of your SD card (merge the folders). Then pick one:

- **HOME Menu (.cia):** in FBI, open `SD > cias > cowhop.cia` and choose *Install and delete CIA*.
- **Homebrew Launcher (.3dsx):** launch Cowhop from the Homebrew Launcher (`/3ds/cowhop.3dsx`).

Both use the same save (`/3ds/cowhop/save.txt`). Sound needs your 3DS's DSP firmware dumped once
(`/3ds/dspfirm.cdc`, made by the DSP1 homebrew); most setups already have it.

**Achievements:** with 3DS Achievements installed, the zip's `achievements` folder adds Cowhop's 15
achievements, pictures and background. Only the HOME Menu (.cia) version is tracked, and the list
matches that release's .cia only.

**Your own music:** put MP3s in `/3ds/cowhop/music/` and switch to Personal Radio on the radio page.

## Building from source

### Build (MSYS2 / devkitPro)

You need `3ds-dev` (devkitARM, libctru, citro2d, tex3ds) plus the OGG decoder for the music:

```
pacman -S 3ds-libvorbisidec
```

(Use `dkp-pacman` instead of `pacman` if devkitPro was installed into your own MSYS2.) If it isn't
installed, `make` prints a notice and builds without the radio's own music; sound effects and
.wav songs from the SD card still work. For .mp3 songs on the SD card also install `3ds-mpg123`.

Then from this folder:

```
make
```

That produces `cowhop.3dsx`. Copy it to `sdmc:/3ds/` and launch it from the Homebrew Launcher.
The save file goes to `sdmc:/3ds/cowhop/save.txt` (personal best, coins and settings).

### Version

The version (currently **1.0**) is set at the top of the Makefile (`VER_MAJOR`, `VER_MINOR`,
`VER_MICRO`). It shows in the credits, is stamped on the .cia, and names the achievements' `@version`
check, so the Achievements app can say which Cowhop version a list is for. For a new release, raise it
there, then rebuild with `./build_cia.sh`.

### Installable .cia (optional)

Put `makerom` (github.com/3DSGuy/Project_CTR releases) and `bannertool` on your PATH, or drop
`makerom.exe` / `bannertool.exe` next to the Makefile, then:

```
make cia
```

Or run `./build_cia.sh`. It checks for the two tools, builds, and lays out `sd/` like your SD card
(`cias/cowhop.cia` and the achievements folder), ready to copy over.

That builds `cowhop.cia` with its own HOME Menu banner (`cia/banner.png`) and jingle
(`cia/banner.wav`, the first 3 s of the radio's first track). Install it with FBI. It uses the same save file
as the .3dsx.

### 3DS Achievements

The 14 trophies (plus one for earning all of them) work with
[3DS Achievements](https://github.com/LiamTrader43/3ds-Achievements), the Luma3DS sysmodule that
watches a game's memory. The game keeps a small block for it, `cowhop_achv` in
`source/trophies.c`: `CWHP`, then one byte per trophy. Only the .cia is tracked, because the .3dsx runs
inside the Homebrew Launcher's title. Every trophy but the flying ship shows its count on the Trophies page (the list's "12/40", and
on the top screen what it counts: "This run", "This session", "Best this run" for the combos, "Best
height", "Coins", "Pets"). The block holds the same counts, so the app and its in-game list
(R + A + Left) show them too; those lines unlock only together with the game's own trophy. Run and
session counts stay at their last value in the app after the game closes, until they pass 0 again
(the tracker skips a count of 0).

`make cia` also writes `achievements/games/000400000C0B2100/` (the title ID from
`cia/cowhop.rsf`):

- `definitions.txt` points at the block's address in *this* build. Rebuilding can move the block, so
  copy the definitions made with the .cia you install. An out-of-date list switches itself off through
  its `@version` check rather than reading the wrong memory. `make achievements` remakes the
  definitions without building the .cia.
- `title.smdh` holds the game's icon and name for the app.
- `hero.bin` is the app's background for Cowhop: the title screen's hangar (`achievements/hero.png`),
  made with that project's `tools/hero_art.py`.
- `icons.bin` holds a picture per achievement: the game's own badges, and the Trophy Helmet for
  all 14. It's already made, from `achievements/icons/`, with that project's
  `tools/achievement_icons.py`.

Copy the `000400000C0B2100` folder to `sdmc:/achievements/games/` and the tracker picks it up the next
time Cowhop starts. Trophies you already have unlock straight away.

Sound needs the 3DS DSP firmware dumped once (`sdmc:/3ds/dspfirm.cdc`, made by the DSP1 homebrew).
Without it the game runs silently and says so on the touch screen.

## Controls

| Action | Buttons |
|---|---|
| Move | D-pad left/right or Circle Pad |
| Jump / double jump | A, B or D-pad up — or tap the touch screen |
| Mega Jump (skill bar full) | X, Y, L or R |
| Pause / settings | START, or tap the gear in the top-right of the touch screen |
| Title screen | START plays, SELECT exits |
| Menus | tap, or the D-pad + A; B goes back (the title screen and shop move in all 4 directions) |
| Radio | L / R or the arrows move up / down the list, Y switches COWHOP / PERSONAL RADIO |

**Touch Controls** (Settings > Controls) puts the original mobile buttons on the touch screen:
left/right bottom-left, jump bottom-right. The 3DS touch screen only reads one point at a time,
so hold a direction with your thumb and jump with A (or tap jump when standing still).

**Full Jump Control** (Settings > Controls) is the original advanced option: letting go of jump
cuts the jump short.
