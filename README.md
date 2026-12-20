# Zach Jake Menu

A custom home menu for the Nintendo DSi. When the DSi turns on, it opens Zach Jake Menu instead of Nintendo's menu. Made by Pouya and Aryan.

| Night Park | Big Picture |
|---|---|
| ![Night Park](docs/night-park.png) | ![Big Picture](docs/big-picture.png) |

**Nothing here has run on a real DSi yet.** Everything was tested in the melonDS emulator. See "Tested and not tested" below.

## What it does

- Finds every game on the SD card by itself and sorts them into tabs: All, Faves, Recent, and one tab for each system that has games (DS, GBA, SNES, NES, Game Boy, Sega, Master System/Game Gear, PC Engine).
- Top screen: a 3D scene with the games in it, plus the clock, the battery and the selected game's name. DS games show their real icons. Other games show a colored badge.
- Bottom screen: the tabs, the game list and three touch buttons.
- Starts each game the right way: homebrew apps directly, DS game files through nds-bootstrap, everything else in its emulator.
- When you quit a game, you come back to the menu with the same game selected.
- Everything moves at 60 frames a second: the games glide, the selected one pops, a game flies at you when it starts.

## The two looks

- **Night Park** (the default): the games ride a Ferris wheel in a night-time fair, with stars, tents and fireworks.
- **Big Picture**: a row of covers on a shiny floor under a blue sky, with the selected cover big in the middle.

Switch with the LOOK button on the touch screen, or with "Look" in the settings. The menu remembers the choice.

## Controls

| Button | What it does |
|---|---|
| D-pad | Pick a game. Past the last game it comes round to the first. Hold to keep moving. |
| L / R | Change tab |
| A | Play |
| B | Back. During the launch animation it calls the launch off. |
| X | Add to or remove from Faves |
| Y | Sort A to Z, or recently played first |
| START | Settings |
| SELECT (hold) | Show how fast the menu is running |

Touch screen:

- Tap a tab to switch to it.
- Tap a game to pick it. Tap it again to play.
- **FAVE** and **PLAY** do the same as X and A. **LOOK** switches between the two looks.

Any button or a tap skips the splash that shows at power-on.

Settings (START): Look, Sound, Fast CPU, how DS games open, Find games again, Emulators, Restart DSi, About.

## Sounds

Short sounds for moving, changing tabs, adding and removing a favorite, starting a game, coming back from one, and the splash. They are made by a script in this repo (`tools/make_sounds.py`), so nothing is downloaded. "Sound" in the settings switches them off.

## Install on the SD card

You need first:

1. **A DSi unlocked with Unlaunch.** Follow the guide at **dsi.cfw.guide**. **Make the NAND backup it tells you to make.**
2. **TWiLight Menu++**, which the same guide installs. The menu borrows two things from it: **nds-bootstrap** (runs DS game files) and **the emulators** (nesDS, SNEmulDS, GameYob and others). GBARunner2 for GBA is a separate download.

Then:

1. Build `zachjake.nds` (see below).
2. Make a folder called `zachjake` at the top of the SD card and copy `zachjake.nds` into it, so you have `SD:/zachjake/zachjake.nds`. **Keep it at exactly that path.** The menu uses it to come back after a game.
3. Put the card in the DSi. Hold **A + B** while turning it on to open Unlaunch.
4. Go to **OPTIONS → NO BUTTON**, choose `zachjake/zachjake.nds`, then **SAVE & EXIT**.
5. Turn the DSi off and on. It now starts in Zach Jake Menu.

To get back to Nintendo's menu or TWiLight, hold **A + B** while turning on and pick it in Unlaunch.

### Games

Put them anywhere on the card. The menu searches the whole card, up to 4 folders deep. A tidy layout:

```
SD:/roms/nds/     DS games (.nds)
SD:/roms/gba/     Game Boy Advance (.gba)
SD:/roms/snes/    Super Nintendo (.sfc, .smc)
SD:/roms/nes/     NES (.nes)
SD:/roms/gb/      Game Boy / Color (.gb, .gbc)
SD:/roms/gen/     Sega Genesis (.gen, .md, .smd)
SD:/roms/sms/     Master System / Game Gear (.sms, .gg)
SD:/roms/pce/     PC Engine (.pce)
SD:/nds/          Homebrew apps (.nds)
```

After adding games, use **START → Find games again**.

Only use games you own or free homebrew. Don't download or share pirated games.

### Emulators and files

- The first time it runs, the menu looks for emulators where TWiLight Menu++ keeps them (`SD:/_nds/TWiLightMenu/emulators/`) and in `SD:/zachjake/emulators/`. It writes what it found to `SD:/zachjake/emulators.ini`. Edit that file to use a different emulator. **START → Emulators** shows what is in use.
- DS game files start through nds-bootstrap, with saves at `<game folder>/saves/<name>.sav`, the same place TWiLight uses.
- The menu keeps its own files in `SD:/zachjake/`: `settings.ini`, `favorites.txt`, `recent.txt`, `emulators.ini`, and `playing.txt` while a game is running.

## Build

You need Docker. From this folder:

```
docker run --rm -u "$(id -u):$(id -g)" -v "$PWD":/w -w /w devkitpro/devkitarm make
```

This makes `zachjake.nds`. The fonts and the sounds are already in the repo. To make them again: `python3 tools/make_fonts.py` and `python3 tools/make_sounds.py`.

## Test in melonDS

1. Make a fake SD card folder. It holds one free homebrew test app and empty files with made-up game names:
   ```
   tools/make_test_sd.sh
   ```
2. In melonDS's emulation settings, under DLDI, switch the SD card on and set it to sync with the `test-sd` folder.
3. Copy the fresh build in and start it:
   ```
   cp zachjake.nds test-sd/zachjake/zachjake.nds
   flatpak run net.kuribo64.melonDS "$PWD/zachjake.nds"
   ```

Keys: arrows = D-pad, X = A, Z = B, S = X, A = Y, Q/W = L/R, Enter = START, Backspace = SELECT.

To check launching and coming back: pick "hello built with devkitARM", press A, then press START inside the app.

`PROGRESS.md` has the rest: driving the emulator from scripts, filming frames, measuring the sounds, and the things that went wrong along the way.

## Tested and not tested

Tested, all in melonDS in DS mode with the fake SD card:

- Both looks, switching between them, and the look being remembered after a restart and after a game.
- The splash, moving, tabs, favorites, the settings screen, the "No SD card" screen.
- Starting the homebrew test app and coming back to the menu, in both looks, with sounds on and off.
- A game with no emulator shows "Couldn't start" instead of hanging.
- Speed: 60 frames a second in both looks, measured with the menu's own counter.
- The sounds: listened to in melonDS and approved. Also recorded and measured: how long, how loud, and that each starts with its action.

Tested in the first version only (that code has not changed since, but it was not tested again):

- Handing a game to an emulator and a DS game to nds-bootstrap. The tests used a stand-in program that shows what it was handed.

**Not tested:**

- **A real DSi. Nothing has run on one yet.** melonDS cannot run DSi mode without Nintendo's system files, so the first real test is on the console. That includes the install steps above, the speed, the real SD card and the real speakers.
- **The sounds on a real DSi.** They were only heard through the emulator, not through the DSi's own speakers.
- **The real emulators and nds-bootstrap.**
- **New save files.** They are always made 512 KB. If a game won't save, start it once from TWiLight Menu++ and the menu will use that save file.
- **Quitting a DS game.** nds-bootstrap decides where you land, which may not be this menu.

## More

- `REDESIGN-SPEC.md`: the plan for this version. `prototype/index.html`: the approved look, as a web page.
- `docs/feel.md`: the timing of everything that moves and sounds.
- `PROGRESS.md`: where things stand and how to work on it.

## Credits and license

- Game launching code (`bootloader/`, `bootstub/`, `source/nds_loader_arm9.c`) is from devkitPro's **Homebrew Menu** (GPL-2.0-or-later) by Chishm, WinterMute and others. Because of that, Zach Jake Menu is also **GPL-2.0-or-later** (see `COPYING`).
- The text font is **DejaVu Sans Bold** (free license).
