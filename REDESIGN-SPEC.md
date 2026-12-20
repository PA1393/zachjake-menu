# Zach Jake Menu: redesign spec (v2 look)

This folder holds the working v1 of Zach Jake Menu plus a website prototype of the new look.
The job is to make the real DSi menu look and move like the prototype, without breaking the parts of v1 that already work.

## 1. What this project is

- Zach Jake Menu is a custom home menu for a Nintendo DSi XL. It is one homebrew program, `zachjake.nds`.
- The DSi gets unlocked with Unlaunch, and Unlaunch is set to start `sd:/zachjake/zachjake.nds` at power-on.
- The menu scans the SD card, shows the games, and starts them: homebrew `.nds` directly, DS game dumps through nds-bootstrap, other systems by handing the game file to an emulator.
- When a game exits, the DSi comes back to this menu.
- Owners: Pouya and his brother Aryan. Hardware: a midnight blue DSi XL, still on the stock Nintendo menu (not unlocked yet).

## 2. Where things stand

- v1 builds with no errors or warnings and was tested only in the melonDS emulator (DS mode, fake SD card). It has never run on a real DSi.
- v1 draws everything in software into two 256x192 buffers and only redraws when something changes. That is fine for a still picture and too slow for smooth animation.
- The new look was prototyped in the browser and approved: `prototype/index.html`. Screenshots: `prototype/night-park.png` and `prototype/big-picture.png`.

## 3. Files: keep or redo

Keep working as is (change only if a build or a bug forces it):

- `source/launch.cpp`, `source/launch.h`: starting games and emulators, save files, nds-bootstrap settings
- `source/nds_loader_arm9.c`, `source/nds_loader_arm9.h`: the loader, including `setReturnFile()` which makes games return to this menu
- `bootloader/`, `bootstub/`: devkitPro code, unmodified
- `source/library.cpp`, `source/library.h`: SD scan, system detection, DS banner title and icon reading, favorites, recents, settings files
- `tools/make_fonts.py`, `source/font_data.h`: the fonts
- `Makefile`, `icon.bmp`, `COPYING`

Redo:

- `source/gfx.cpp`, `source/gfx.h`: the drawing code
- the drawing and animation parts of `source/main.cpp` (keep its game list, tabs, favorites, settings and input logic where it still fits)

## 4. Build and test

- Toolchain: devkitARM with libnds (the newer calico-based libnds). Easiest build:
  `docker run --rm -v "$PWD":/w -w /w devkitpro/devkitarm make`
- Output: `zachjake.nds`.
- Test in the melonDS emulator with an SD card folder (melonDS can sync a folder as the DLDI SD card). DSi mode cannot be tested without Nintendo's system files, so test in DS mode.
- For test content, make a small fake SD folder: a tiny homebrew test app, and empty or random files with game-like names and the right extensions so the list has entries. Do not download commercial games.
- First step before any redesign work: build v1 unchanged and see it run in the emulator, so the toolchain is known to work.

## 5. The look to build

The prototype file is the source of truth. It is commented and every number below comes from it. Open it in a browser to see the motion.

### 5.1 Screens

- Top screen: the 3D scene, with a text layer drawn over it.
- Bottom screen (touch): 2D only. Tabs, the game list, three touch buttons.
- Two skins the user can switch between: **Night Park** (default) and **Big Picture**. Same layout and logic, different scenery and colors.

### 5.2 Shared motion rules

- `carouselPos` is a smooth number that glides toward the selected index. Each frame: `pos += (selected - pos) * (1 - exp(-dt * 9))`. On the DSi, a fixed-point version per frame at 60 fps is fine (about 14 percent of the remaining distance per frame).
- `closeness = clamp(1 - abs(index - carouselPos), 0, 1)`: 1 for the tile at the selected spot, 0 one step away. Size, brightness and glow all use it.
- Tiles: a 1.3 x 1.3 frame quad with the 32x32 game icon (1.14 x 1.14) on top. The icon keeps hard pixel edges (no smoothing).
- Far tiles are darker: brightness `0.5 + closeness * 0.5`.
- Selected tile frame uses the skin's accent color. Other frames use a dim color.
- Glow: one soft round alpha-blended quad behind the selected tile, in the accent color, size pulsing with `sin(time * 4)`, about 3.9 units across at full size, opacity `0.75 * closeness`.
- Title text slides up 8 pixels and fades in over 0.2 seconds whenever the selection changes.
- Camera in the prototype: field of view 40 degrees, 10 units back, looking at the origin. At that distance the screen shows about 9.7 units wide by 7.3 tall, so 1 unit is about 26 pixels.

### 5.3 Night Park (default skin)

- Sky: one big quad with a vertical gradient, dark navy `#0a0a2e` at the top to purple `#7a2a7a` at the bottom.
- 36 small star quads that blink on and off.
- Dark ground strip and 4 tents (a box, a triangle roof, a small pink flag) far in the back.
- Fireworks: bursts of 14 small square sparks that fly outward, fall with gravity, and shrink. A new burst every 2 to 4 seconds. Colors: pink, yellow, cyan, green.
- Ferris wheel: center at y = 3.15, radius 3.9, 12 slots, 30 degrees apart. Outer rim, inner rim at 55 percent radius, 12 spokes, a yellow hub. 24 bulbs on the rim; every other bulb is lit, and they swap twice a second.
- The wheel rotates by `-carouselPos * 30 degrees`, so it turns as the selection moves.
- Game tiles are the gondolas. Tile at offset `o = index - carouselPos` sits at angle `o * 30 degrees` from the bottom: `x = sin(angle) * 3.9`, `y = 3.15 - cos(angle) * 3.9`. Tiles stay upright.
- Selected gondola (bottom of the wheel): scale `1 + closeness * 0.7`, moved 1 unit toward the camera, bobbing gently.
- Each gondola has a small hanger bar above it and swings a little; it swings more when the wheel turns fast.
- Colors for 2D parts: accent `#ffc94a`, text on accent `#2a1500`, panel `#2a1f4f`, text `#fff6e0`, dim text `#b3a6d9`, bottom screen gradient `#2b1a55` to `#100a24`.

### 5.4 Big Picture skin

- Sky gradient `#071a33` to `#124a6b`, 5 faint slanted light bars drifting sideways, 18 small squares rising slowly.
- A row of covers standing on a floor line at y = -1.0.
- With `bend = clamp(offset, -1, 1)`: `x = bend * 2.3 + (offset - bend) * 1.15`, `z = 0.8 - abs(bend) * 2.0`, scale `1 + closeness * 1.1`, turned around the vertical axis by `-bend * 0.95` radians. Tile bottoms sit on the floor line.
- Under each tile, a flipped copy at about 22 percent opacity, like a reflection.
- Colors: accent `#5cc8ff`, text on accent `#031726`, panel `#1c3350`, text `#eef7ff`, dim text `#8fa9c4`, bottom screen gradient `#12304d` to `#060d18`.

### 5.5 Top screen text layer (pixel positions, 256x192)

- Header bar, y 0 to 15, dark and see-through: "ZACH JAKE MENU" on the left in the accent color, clock and battery on the right.
- Bottom 46 pixels: dark fade behind the text. Game title centered around y 157, system pill centered at y 177, a star left of the pill if it is a favorite, "n/total" at the right.
- Small "<" and ">" arrows at the sides that nudge left and right when there are more games in that direction.
- Empty tab: "NOTHING HERE YET" and a hint line.

### 5.6 Bottom screen (pixel positions, 256x192)

- Background: vertical gradient plus faint diagonal stripes that slide slowly.
- Tabs along the top (y 5 to 20): ALL, FAVES, then one per system that has games. A pill in the accent color slides to the current tab.
- List: starts at y 27, rows 30 pixels tall, 4 rows visible. Each row: 24x24 icon at x 9, title at x 40, system name under it, star at the right for favorites.
- The selection bar slides between rows and pulses softly. The list scrolls smoothly so the selected row sits in the second slot when possible. The selected icon hops a little.
- Touch buttons at y 154, 30 tall: FAVE (x 6, w 72), LOOK (x 84, w 72, switches skins; on the real menu this can become MENU for settings), PLAY (x 162, w 88, accent color). A pressed button shrinks for a moment.
- Touch: tap a tab to switch, tap a row to select, tap the selected row to play.

### 5.7 Screen changes

- Boot splash, about 1.9 seconds: "ZACH JAKE" letters drop in one after another with a small bounce on the top screen, loading dots light up one by one on the bottom, then a half-second fade into the menu. The carousel starts 3 steps to the side so it spins into place.
- Launch, about 0.75 seconds: the selected tile grows and flies toward the camera while both screens fade to white. Then the game starts for real.
- Coming back from a game: fade in from black over half a second with the same game still selected (v1 already saves the last game).
- Switching skins: quick fade to black, swap, fade back.

### 5.8 Sounds (last, optional)

Short beeps: move (one high blip), tab change (two notes), favorite (two rising notes), launch (four rising notes), back (one low note).

## 6. How this maps to the DSi

These are starting points. Check them against the libnds headers that come with the toolchain before relying on them, because the calico-based libnds has changed some names.

- 3D hardware: only one screen can use it at a time. Put 3D on the top screen (main engine, 3D on background 0, `videoGL.h`).
- Budget: about 2048 triangles per frame. The prototype uses 100 to 280, so there is room.
- No floating point hardware. Use fixed-point numbers and the libnds sine and cosine helpers.
- Icons: DS banner icons are 32x32 with 16 colors, which fits a 16-color paletted texture directly. For non-DS systems, make badge textures.
- Glow and reflections: alpha-blended polygons. Translucent polygons need their own polygon IDs to blend with each other.
- No blur, no shaders, 15-bit color. The prototype already limits itself to this.
- Text over 3D on the top screen: a 2D background layer above the 3D layer, redrawn only when the text changes. The v1 font drawing code can be reused for this.
- Fades to white or black: the screen brightness registers do this for free on both screens.
- Bottom screen: no 3D there. Use 2D background layers and sprites, or software drawing that only redraws the parts that move. Measure the frame rate before choosing; a steady 60 or a steady 30 both feel fine, a jumpy rate does not.
- v1 uses VRAM bank A for the top bitmap and bank C for the bottom. 3D textures need their own VRAM bank, so the VRAM layout has to be replanned.

## 7. Order of work

Build and look at the result in the emulator after every step. Compare against the prototype screenshots.

1. Build v1 unchanged and run it in melonDS.
2. Top screen: 3D set up, Night Park sky, wheel, and tiles with real icons from the game list, not moving yet.
3. Motion and input: the wheel turns with the D-pad, selected tile grows, glow, bulbs, stars, fireworks.
4. Top screen text layer: header, title, system pill, counter.
5. Bottom screen: animated tabs, list, selection bar, touch buttons.
6. Splash, launch animation, return fade. Confirm launching and returning still work exactly like v1.
7. Big Picture skin and the switch between skins. Fold v1's settings screen back in.
8. Sounds.
9. Update `README.md` with what changed and what is and is not tested.

## 8. Rules

- No piracy. Free homebrew and games the owners own only. Do not download commercial games or Nintendo system files.
- Only the SD card ever changes. Nothing here should write to the DSi's internal memory.
- The menu must stay at `sd:/zachjake/zachjake.nds` because the return-to-menu code depends on that path.
- License stays GPL-2.0-or-later (the loader code is from devkitPro's Homebrew Menu).
- Code style for this owner: plain explicit loops, readable variable names, step-by-step comments, few files that read top to bottom, no dead code, no clever one-liners.
- When talking to Pouya and Aryan: plain words, short version first, casual, no buzzwords.
