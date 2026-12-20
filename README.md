# Zach Jake Menu

A custom home menu for the Nintendo DSi. When the DSi turns on, it opens Zach Jake Menu instead of Nintendo's menu.

![Zach Jake Menu](screenshot.png)

## What it does

- Finds every game on your SD card by itself and sorts them into tabs: **DS, GBA, SNES, NES, Game Boy, Sega, Master System/Game Gear, PC Engine**
- Shows real icons and names for DS games, and colored badges for everything else
- Opens each game in the right emulator automatically
- **Favorites** tab (press X) and **Recent** tab (the last 12 games you played)
- 6 color themes: Midnight Blue, Toad Red, Luigi Green, Banana, Purple Haze and Clean White
- Clock and battery on the top screen
- Works with buttons or the touchscreen
- When you quit a game, you come back to Zach Jake Menu

## What you need first

1. **A hacked DSi with Unlaunch.** Follow the guide at **dsi.cfw.guide**. It uses the Camera app trick (Memory Pit). **Make the NAND backup it tells you to make.**
2. **TWiLight Menu++**, which the same guide installs. Zach Jake Menu borrows two things from it:
   - **nds-bootstrap**, which runs DS game files from the SD card
   - **the emulators** (nesDS, SNEmulDS, GameYob, PicoDriveTWL and others). GBARunner2 for GBA is a separate download.

## Install

1. Copy the `zachjake` folder from `ZachJakeMenu-SD.zip` to the **root of your SD card**, so you have `SD:/zachjake/zachjake.nds`.
   - **Keep it at exactly that path.** The menu uses it to come back after a game closes.
2. Put the SD card back in the DSi.
3. Hold **A + B** while turning the DSi on to open the **Unlaunch** menu.
4. Go to **OPTIONS → NO BUTTON** and choose `zachjake/zachjake.nds`. Then pick **SAVE & EXIT**.
5. Turn the DSi off and on. It now starts in Zach Jake Menu.

**To get back to the normal Nintendo menu or TWiLight**, hold **A + B** while turning on to reach Unlaunch, and pick it from the list.

## Putting games on the SD card

Put them **anywhere**. The menu searches the whole card (up to 4 folders deep). A tidy layout:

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

After adding games, go to **START → Find games again**.

Only use games you own or free homebrew. Don't download or share pirated games.

## Controls

| Button | What it does |
|---|---|
| D-pad up/down | Move through the list |
| D-pad left/right | Jump a page |
| L / R | Switch tabs |
| A | Play |
| X | Add to or remove from Favorites |
| Y | Sort A–Z or by recently played |
| START | Settings |
| B | Back |

Touchscreen: tap a tab to switch, tap a game to select it, and tap it again to play. The buttons at the bottom work too.

## Emulators

The first time it runs, the menu looks for emulators where TWiLight Menu++ keeps them (`SD:/_nds/TWiLightMenu/emulators/`) and in `SD:/zachjake/emulators/`. It saves what it found in `SD:/zachjake/emulators.ini`. You can edit that file to pick a different emulator:

```
gba=sd:/_nds/GBARunner2_arm7dldi_dsi.nds
snes=sd:/_nds/TWiLightMenu/emulators/SNEmulDS.nds
nes=sd:/_nds/TWiLightMenu/emulators/nesds.nds
...
```

To see what it's using, go to **START → Emulators**.

## How DS games work

- **Homebrew apps** start directly.
- **DS game files** start through nds-bootstrap. The menu writes the game's path into `SD:/_nds/nds-bootstrap.ini` and makes a save file at `<game folder>/saves/<name>.sav`. That's the same place TWiLight uses, so your saves work in both menus.

## Files the menu makes

All of these are inside `SD:/zachjake/`:

- `settings.ini`: theme and options
- `favorites.txt` and `recent.txt`
- `emulators.ini`

## What's tested and what isn't

Tested in the melonDS emulator (DS mode, with a fake SD card):

- Startup, finding games, tabs, touch and buttons, favorites, settings and all 6 themes
- Launching a homebrew app and returning to the menu afterward
- Handing a game to an emulator, which receives the game's path
- Handing a DS game to nds-bootstrap, with the settings file and save file written correctly

**Not tested yet:**

- **A real DSi.** The emulator can't run DSi mode without Nintendo's system files, so the first real test is on your console.
- **The real emulators and nds-bootstrap.** Tests used a stand-in program that just shows what it was handed.
- **New save files.** They're always made 512 KB. Most games are fine with that, but if a game won't save, launch it once from TWiLight Menu++, which knows each game's exact save size, and Zach Jake Menu will then use that save file.
- **Quitting a DS game.** When you quit a game that was started through nds-bootstrap, nds-bootstrap decides where you go, so you may land somewhere other than Zach Jake Menu.

## Building it yourself

You need devkitPro's devkitARM. The easiest way is with Docker:

```
docker run --rm -v "$PWD":/w -w /w devkitpro/devkitarm make
```

This produces `zachjake.nds`. To regenerate the fonts, run `python3 tools/make_fonts.py`.

## Credits and license

- Game launching code (`bootloader/`, `bootstub/`, `source/nds_loader_arm9.c`) is from devkitPro's **Homebrew Menu** (GPL-2.0-or-later) by Chishm, WinterMute and others. Because of that, Zach Jake Menu is also **GPL-2.0-or-later** (see `COPYING`).
- The text font is **DejaVu Sans Bold** (free license).
