# Progress

Where the redesign stands. Read this after `CLAUDE.md` and `REDESIGN-SPEC.md`.

## Done

- Setup: repo is public at https://github.com/PA1393/zachjake-menu, Docker build works, melonDS is installed.
- Spec step 1: v1 built unchanged and ran in melonDS.
- Spec step 2: 3D Night Park scene on the top screen (sky, stars, tents, wheel, game tiles with real icons).
- Spec step 3: motion (gliding wheel, selected tile grows, bobs and glows, bulbs, stars, fireworks).
- Spec step 4: text over the scene (header, clock, battery, title, system pill, favorite star, counter, arrows).
- Launching a game and returning to the menu still work (tested with the hello world test app).

## Not done

- Step 5: bottom screen. It is still v1's look, colors and code.
- Step 6: splash, launch animation, return fade. Right now there is only v1's splash and a simple fade into the menu.
- Step 7: Big Picture skin, skin switching, folding the settings screen in. v1's six color themes still exist and only color the bottom screen and settings.
- Step 8: sounds.
- Step 9: `README.md`. It still describes v1 (old screenshot, old D-pad controls).
- Nothing has run on a real DSi yet.

## Open question for Pouya

With 8 or more games in a tab, the wheel shows the last games to the left of the first one (like the prototype picture). Pressing left on the first game does nothing. Should it wrap around to the last game? Not answered yet.

## Where the code is

- `source/scene.cpp`: everything the 3D chip draws on the top screen.
- `source/gfx.cpp`: screen setup and 2D drawing onto "canvases" (top text layer, bottom screen, a 32x32 scratch canvas for icons).
- `source/main.cpp`: game list, tabs, input, top screen text, the v1 bottom screen and settings.
- Untouched: `launch.cpp`, `library.cpp`, `nds_loader_arm9.c`, `bootloader/`, `bootstub/`, fonts.

## Changed from the spec, and why

- **Dark panels behind the text are drawn by the 3D chip.** The DSi's 2D text layer cannot be partly see-through pixel by pixel, so the header bar and the bottom fade are see-through 3D shapes in front of the scene. Text goes on the 2D layer above.
- **The title fade is faked.** The title is mixed toward the dark panel color instead of truly fading, because the text layer has no per-pixel see-through. It looks the same over the dark panel.
- **Only tiles near the selection are drawn.** The prototype puts every game on the wheel, which breaks past 12 games. Tiles more than 4 steps away are off screen anyway.
- **D-pad left/right move one game**, like up/down. v1 jumped a page. This matches the prototype.
- **Fonts are v1's** (the spec says keep them), so letters are rounder and bigger than the prototype's pixel fonts. A title too wide for the big font uses the small one.
- **Games without a DS icon** show v1's rounded system badge on a dark square.
- **Glow texture is 64x64** instead of 32x32, because the DSi cannot smooth a stretched picture.
- **Depth gaps between flat parts are bigger** (0.05 units instead of 0.01), so the 3D chip always knows which part is in front.

## Frame rate

Measured in melonDS in DS mode, not on a real DSi. Hold SELECT in the menu to see the numbers live.

- Sitting still: 60 FPS. About 11% of a frame's time is used, worst frame 38%.
- Tapping the D-pad: about 57 FPS. Each move takes about 1.8 frames of work, so one frame is dropped per move.
- Where a move's time goes (percent of one frame): 3D scene 15, title strip 30, v1 bottom screen redraw 120, copying the bottom screen 15.
- The fix is step 5: stop redrawing the whole bottom screen on every move.

## Build and test

Build:

```
docker run --rm -u "$(id -u):$(id -g)" -v "$PWD":/w -w /w devkitpro/devkitarm make
```

Make the fake SD card (only needed once, or after deleting `test-sd/`):

```
tools/make_test_sd.sh
```

Run it yourself in a window (arrows = D-pad, X = A, Z = B, S = X, A = Y, Q/W = L/R, Enter = START, Backspace = SELECT):

```
cp zachjake.nds test-sd/zachjake/zachjake.nds
flatpak run net.kuribo64.melonDS "$PWD/zachjake.nds"
```

Run it on a hidden display and drive it with the test helper:

```
Xvfb :99 -screen 0 800x900x24 -ac -nolisten tcp &
cp zachjake.nds test-sd/zachjake/zachjake.nds
env -u WAYLAND_DISPLAY DISPLAY=:99 flatpak run --socket=x11 --nosocket=wayland \
    --env=QT_QPA_PLATFORM=xcb net.kuribo64.melonDS "$PWD/zachjake.nds" &

python3 tools/emu.py tap 252 100       # do this first, see gotchas
python3 tools/emu.py key Down          # tap a key
python3 tools/emu.py key BackSpace 3   # hold a key for 3 seconds
python3 tools/emu.py shot out.png      # 256x384 picture of both screens
```

## Gotchas

Emulator:

- Key presses only reach melonDS when the mouse is over its window. `emu.py tap` moves the mouse there, so tap once before sending keys. `tap 252 100` hits a spot on the bottom screen that does nothing.
- melonDS ignores a normal `kill`. Use `kill -9` on the `melonDS` process, and only one copy should run at a time.
- Copy the new `zachjake.nds` into `test-sd/zachjake/` before each run, or returning from a game loads the old menu.
- melonDS settings are in `~/.var/app/net.kuribo64.melonDS/config/melonDS/melonDS.toml`. The SD folder goes in a top-level `[DLDI]` table. If you add `[Instance0.Something]`, add an empty `[Instance0]` line first or melonDS crashes when saving.
- `sudo` cannot ask for a password from a background command. `xdotool` is not installed and not needed.

Build and git:

- Keep the `-u "$(id -u):$(id -g)"` flag on docker, or the build files end up owned by root.
- This repo's git author is set to "Pouya" with GitHub's no-reply address (in `.git/config`), so the school email stays out of the public history. Do not change it without asking.

DSi 3D:

- Vertex numbers only reach 8 units. `scene.cpp` sends every position at quarter size and scales the world by 4. Use its `vertex()` and `moveOrigin()` helpers, never raw positions.
- A see-through amount of 0 means "draw outlines only" to the 3D chip. Skip the shape instead.
- See-through shapes that overlap each other need different polygon IDs, or one will not blend over the other.
- Calling `glTexImage2D` again on a texture of the same size reuses its memory. That is how icon slots get new pictures.
- Only one new icon texture is made per frame, so a slow SD card read cannot stall the animation for long.
- The top text layer is two strips (header rows 0 to 14, title area rows 146 to 191). Redraw and copy only the strip that changed. After anything draws over the whole top screen (settings, splash), call `clearTopText()`.
