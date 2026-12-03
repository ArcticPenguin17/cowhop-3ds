# Cowhop 3DS

An unofficial fan port of **Cowhop**, the mobile platformer by Cowbelly Studio, to the Nintendo 3DS.
The original Android game (v1.2.21, GameMaker Studio 2.3) can't be played officially anymore; this
port brings the full single-player game back, rebuilt in C for the 3DS, with saves on the SD card.

> Not affiliated with or endorsed by Cowbelly Studio. Cowhop, its characters, art, music and level
> designs belong to their creators. If you're from Cowbelly Studio and want this taken down or
> changed, please open an issue.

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
matches that release's .cia only. Its in-game list opens with R + A + Left by default, which is also a
normal Cowhop button combination, so you may want to pick other buttons in its settings.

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

## How it works

- Menus are rebuilt from the original: the hangar title room (top screen), the Play / Pets! / Settings /
  Scores / Trophies buttons, Shop sign, coin counter, radio and gear (touch screen), and the oSettings
  pages (Audio, Controls, Display, End Run) and the radio page. All text uses the game's own m5x7 font with its outline.

- All gameplay runs in the original 640x360 room coordinates with the original numbers
  (walk 2.2, jump 6, gravity 0.2, 2 jumps, death below y=380), so it plays like the phone version.
  Rendering is exactly 0.5x (clean 2:1 pixel art).
- **Two connected screens:** you play on the bottom screen (the 640-wide room fills its 320 px);
  the top screen shows the world directly above it, so you see the level coming as you climb.
  The 40 px strips on the sides of the top screen hold the HUD. The optional screen gap (Settings > Display) adds
  hidden px between the screens (see Screen gap below).
- Chunks spawn 3 slots further ahead than the original so nothing ever pops in on the top screen,
  even with the largest screen gap; the order and difficulty of chunks is unchanged.
- **Screen gap** (Settings > Display): hides some of the level "behind the hinge" so both screens act
  like one tall window. Presets for 3DS, 3DS XL, 2DS, New 3DS, New 3DS XL and New 2DS XL are estimates
  from each model's screen size and bezels; pick Custom and line up the stripe pattern to match yours.
- Platforms use the original biome skins: bars (<1000 m), clouds (<10000 m), asteroids beyond,
  with each skin's own collision box.
- Levels come from the 60 hand-made chunk templates in the original game (`source/chunks.h`).
  The chunk picker uses the original Park–Miller RNG and difficulty tiers, so the level order
  matches the phone version.
- One-way platforms, vanishing boxes (with timers that speed up with height), spikes,
  magnet coins, the 3-heart system, the respawn ghost, and the scrolling world all follow the
  decompiled code.
- 
## Regenerating assets

The sprites in `gfx/` and the headers `source/sprites.h` / `source/chunks.h` are generated.
Re-run this if you change the scale or want to add the skipped skin sprites:

```
python tools/prepare_assets.py ../extracted/assets data/objinfo.json data/chunks.json
```

(needs Python 3 + Pillow). `SCALE` and `SKIP_PREFIX` are at the top of the script.

## Enemies

Spawned per chunk with the original seeded rolls (birds from the start, homing flyers above 2500 m,
ice flyers above 5000 m; walkers/turrets/goldbas dropped on platforms by the original objectCreator
sweep). Because the top screen shows the level ahead, enemies are created 4 chunks early and the
ones that react to you (homing flyers, turrets) sleep until they reach their original spawn point.

- Land on an enemy to stomp it: a big boost jump. Press jump right after (5-frame window) for a
  **critical jump**: an aura that smashes enemies and spikes until you start falling.
- Spiked walkers can't be stomped. Ice flyers freeze you for 2 seconds instead of hurting you.
- Turrets fire every 1.5 s while on screen. Goldbas (one per ~500 m) burst into 15-30 coins.
- Dying turns every enemy on screen into smoke and blows up the spikes, like the original.

## Cow-belly boxes & items

Boxes cost coins (99, then +80 for every box you've opened this run) and are see-through until you
can afford them. Bump one from below to prime it, bump it again to pay: it cracks open and pops out
an item. They spawn every ~1000 m of climbing (50% chance per chunk once due) in place of that
chunk's ground enemy, 108 px above a platform - and the start room has two.

Items last for the run and stack up to the original caps: whoopie cushion (+1 jump), cow-zys (run
faster), ugly spring (jump higher), coin succ (coin magnet), blue leafed clover (luck), mom's sandals
(survive one hit with a nuke blast), popoato (auto-throw potatoes), helium tank (longer respawn
float), midas gauntlet (enemies drop coins), horns of santa (boosted jumps gore enemies), block of
soil (catches you near the bottom), crying nimbus (bigger stomp boost), vibe checker (auto sword
slashes) and poop sock (slower enemies). Icons show in the top screen's right panel.

## Skill bar, chests & power-ups

- The skill bar (top screen, left panel) fills as you defeat enemies (+2 per critical jump). When
  it's full it chimes and blinks: press X / Y / L / R for a **Mega Jump** (a -30 launch with an aura
  that smashes enemies).
- Treasure chests appear on platforms (about 5% of chunks once due, more with blue leafed clovers;
  above 10000 m they're already open). Land on one to pop out a power-up orb:
  Shield (30 s, enemies can't hurt you), 2x Coin (30 s), Big Jetpack (4 s straight up through
  everything), Penguin Wings (30 s, 1.6x speed / 1.4x jump), Hermes Foot (30 s, you bounce instead
  of falling out), Heart (+1, up to 5) and the JK-47 (30 s, auto-aims at enemies above you).
  Power-ups blink before they run out and are lost if you die.

## Audio

- Music: `romfs/music/music0-13.ogg`, streamed and decoded on a background thread. Like the original
  radio, a track plays once and then a random different one starts (or the same one with loop on).
  Change tracks on the Radio page (tap the radio on the menu or the radio icon in-game; the arrows or
  L/R move up/down the list).
- PERSONAL RADIO: your own music. Put songs in `sdmc:/3ds/cowhop/music/` (the game creates the
  folder on first boot), then tap "Personal" on the radio page (or press Y there) to switch stations;
  "Cowhop" switches back. Each station shuffles only its own songs and remembers its last track.
  Songs are named after their files (`_` becomes a space, characters the game font doesn't have
  become `?`); long names scroll. Formats:
  - `.wav`: 16-bit PCM, mono or stereo, any sample rate (always supported)
  - `.ogg`: needs Tremor (`pacman -S 3ds-libvorbisidec`, already needed for the radio)
  - `.mp3`: needs mpg123 (`pacman -S 3ds-mpg123`), then `make clean && make`
  Files that can't be played are greyed out and skipped. The folder is read at start-up, so restart
  the game after adding songs.
- Sound effects: `romfs/sfx/*.wav`, played with the original per-sound volume and the original pitch
  randomisation (first jump low, double jump high, coins high-pitched, etc.).
- Default volumes are the original's 30%; raise them in Settings > Audio if the speakers are quiet.

## Reference material (`../extracted/`)

- `assets/sprites/` – every sprite frame at the original size; `assets/audio/` – music (OGG) and SFX (WAV)
- `gml/` – the whole game's code lifted back to readable GML-like pseudo-code (one file per event/script)
- `asm/` – raw bytecode disassembly, for when the pseudo-code is ambiguous
- `indices.txt` – object / sprite / sound / room ID → name table (the code uses the numbers)

## Roadmap

- [x] Phase 1: core climb – player physics, chunks, platforms, vanishing boxes, spikes, coins,
      hearts/respawn, title/pause/game-over screens, save file
- [x] Enemies: all 8 types (walker, homing flyer, turret, goldba, spiked walker, ice flyer, rare spotiba,
      bird) with the original spawn rules, stomp boost, critical jump aura, freeze, bullets, coin drops
- [x] Cow-belly boxes + all 15 items (with the original stacking caps), item HUD + pick-up popup,
      blue item coins from enemies
- [x] Skill bar + Mega Jump, treasure chests and all 7 power-ups (shield, 2x coin, big jetpack,
      penguin wings, hermes foot, heart, JK-47)
- [x] Phase 3: audio – COWHOP RADIO (14 tracks, streamed OGG via Tremor) + sound effects with the original gains/pitches
- [x] Menus, settings pages, radio UI, touch controls, game font
- [x] Skins, shop and pets: 11 skin sets drawn as 7 separate parts (mix head/body/arms/feet), 22 hats,
      wardrobe (tap the cow on the title screen), shop laid out like the original (Pets / Skin Set /
      Accessory / coin exchange / Back, icon + price + name + Buy per item) with the original prices in
      blue Cowbelly coins, and the coin exchange (100 normie coins = 1 Cowbelly coin). The 5 items that
      cost real money ($2-5) in the original cost 10 Cowbelly coins per dollar.
      7 pets with their original bonuses follow you while you climb (Pets! button picks the active one).
- [x] Trophies: all 14 original achievements with their counters (per run / per session like the
      original), rewards (9 hats, cowbelly coins), the "ACHIEVEMENT UNLOCKED" popup and a trophy page.
      Sinking the Flying Dutchman with a nuke works again. Port extras: "We were just vibin :(" actually
      pays its 10 coins, and getting all 14 unlocks the Trophy Helmet (a contest prize on the phone).
- [x] Intro cutscene (rIntro: 4 panels, next / skip) before your first climb
- [x] `make cia` target with banner + jingle
- [x] Pet room matches rPetRoom: room backdrop, sofa in front, pets wander, inactive ones greyed
- [x] Clean-up pass against the original screens: trophies / scores on the sMenuBG backdrop, the
      title cow's shadow and the pet following it like oPet, settings text, HUD coin counter shows
      your whole wallet like the original
- [x] Daily rewards (oReward): the gift on the title screen. Play on consecutive days for a 7-day
      streak of 2 / 4 / 4 / 6 / 6 / 6 / 10 Cowbelly coins (missed days you come back for are paid
      when you claim; missing a day restarts the streak). Uses the 3DS clock instead of the old server.
- [x] Original full-screen notifications (oNotifications) for "Not enough monies!" and rewards;
      the rare spotiba announces itself in the item popup like the original
- [x] Safer saving: the save is written to save.tmp and swapped in, so switching off mid-save can't
      wipe it; damaged or hand-edited values are corrected on load; leaving any menu page saves
- [x] Secret code room (rSecretMenu, unreachable in the phone version): the coins on the title
      screen spin and jingle when tapped, and tapping them in the right order (SECRET_ORDER in
      menu.c) opens it. Codes are typed on the 3DS keyboard; the original's two codes work.
- [x] Small comforts: pressing HOME or closing the lid mid-run pauses the game (and saves); the BEST
      counter turns yellow and climbs with you once you pass your record; Settings > Intro rewatches the
      intro from the title; the daily reward also notices a new day if the game is left running
- [x] Stats page (replaces Scores): personal best, runs, average height, total climbed, time played,
      coins, Cowbelly coins, stomps, best stomp combo, boxes, chests, hearts collected / lost, jumps,
      skills. Counted from this version on and kept in your save.
- [x] Top screen play (Settings > Display > Play Screen): the run moves to the top screen (best with
      the 3D slider) and the touch screen becomes a dashboard: height, best, hearts, coins, skill
      charge, plus the radio / pause icons and the touch controls if they're on.
- [x] 3D slider: the sky and far background sit deep behind the screen, mountains and city a bit
      nearer, the platforms and your cow on the screen, the side panels and pop-ups in front. The
      menu rooms (title hangar, pet room, shop, stats, credits) get the same layering.
- [x] Credits page (Settings > Credits): rolls up the top screen, hold up/down to scroll. The
      porter's name is `PORT_BY` in menu.c.
- [x] Port-only hat: "Arctic's Hat", a teal recolour of the Holiday Hat, unlocked by its own secret code.
      Its art lives in `custom/` and is merged in by `tools/prepare_assets.py`.
- [x] Background like the original: sky gradient at height/5 (runs out ~8000 m, then space + stars
      after 9500 m), start scenery (rocket pad, city, mountains) and one background object at a time
      (Cessna/birds/Boeing, floating islands, airships, the Flying Dutchman, planets)
- Not porting: online MMO/races, accounts, cloud backup, merch store, ads/IAP
