# Progress

Where the redesign stands. Read this after `CLAUDE.md` and `REDESIGN-SPEC.md`. Then read `docs/feel.md`: the timing rules for everything that moves.

## Done

- Setup: repo is public at https://github.com/PA1393/zachjake-menu, Docker build works, melonDS is installed.
- Spec step 1: v1 built unchanged and ran in melonDS.
- Spec step 2: 3D Night Park scene on the top screen (sky, stars, tents, wheel, game tiles with real icons).
- Spec step 3: motion (gliding wheel, selected tile grows, bobs and glows, bulbs, stars, fireworks).
- Spec step 4: text over the scene (header, clock, battery, title, system pill, favorite star, counter, arrows).
- Spec step 5: the bottom screen (sliding tab pill, game list with a sliding pulsing bar and smooth scrolling, hopping icon, FAVE / MENU / PLAY buttons that shrink when pressed, slow stripes, touch).
- The list wraps around: left on the first game goes to the last one, right on the last goes to the first. With 8 or more games the wheel takes the short way round.
- The feel round (`docs/feel.md`), in three parts:
  - The selection move: the wheel turns one slot in 12 frames, goes a touch past and settles. Holding the D-pad spins it steadily. The selected tile pops, the gondolas swing like pendulums, and the bottom screen's highlight slides in 7 frames.
  - The launch: the tile dips, flies at the camera, both screens fade to white, then the game starts. B calls it off before the screens are white.
  - The return from a game: no splash, fade in from white with the same game selected, the tile pops in.
- Launching a game and returning to the menu still work, with the same game selected on return (tested with the hello world test app, started by A, by the PLAY button and by tapping the selected row; a game with no emulator shows "Couldn't start" after the screens fade back).

## Not done

- Step 6: only the splash is left. Right now a power-on shows v1's splash and a simple fade from black into the menu. The screens are white when the splash starts (see "Changes after testing" in `docs/feel.md`), so the new splash should start from white.
- Step 7: Big Picture skin, skin switching, folding the settings screen in. v1's six color themes still exist, but now they only color the old screens: settings, popups, the splash and the "finding games" screen.
- Step 8: sounds.
- Step 9: `README.md`. It still describes v1 (old screenshot, old D-pad controls).
- Nothing has run on a real DSi yet.

## Where the code is

- `source/scene.cpp`: everything the 3D chip draws on the top screen.
- `source/bottom.cpp`: everything on the bottom screen. Its header comment explains the layers.
- `source/gfx.cpp`: screen setup and 2D drawing onto "canvases" (top text layer, bottom screen, a 32x32 scratch canvas for icons, a 256x32 one for list rows).
- `source/main.cpp`: game list, tabs, buttons and touch, top screen text, the launch and return timelines, the v1 settings screen and popups.
- `source/ease.cpp`: the easing curves and the small tween that every timed move uses.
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

Bottom screen (step 5):

- **It is built from layers and sprites, not redrawn each frame.** Redrawing the whole bottom screen takes more than one frame. So the stripes are a layer that slides, the list rows, bar, panels and icons are sprites that just get moved, and the tabs and buttons sit on a thin picture in front.
- **The middle button says MENU, not LOOK.** There is only one look so far, so it opens settings (same as START). The spec allows this. Decide in step 7 whether it becomes LOOK.
- **The RECENT tab stays** (v1 had it, the prototype does not). With every system there can be 11 tabs, more than fit, so the tab row slides sideways to keep the current tab in the middle.
- **Fonts are v1's here too**, so the list text is bigger and rounder than the prototype's. Titles are in capitals like the prototype. The system name under the title uses the same colors as the pill on the top screen.
- **Games without a DS icon** show the system badge shrunk to 24x24. The letters on it get a bit rough at that size.
- **The bar covers the dim panel it slides over.** In the prototype the panel shows through for those few frames. Not noticeable.
- **Only one list row is repainted per frame**, and the bar and tabs wait a frame when a row is being repainted. After a tab change the rows pop in over about 4 frames. This is what keeps every frame under 100%.
- **The pill, list and bar start in place** when the menu opens, instead of gliding in from the top-left corner like the prototype. It looks better when coming back from a game.
- **MENU shrinks late.** The settings screen takes over the screen at once, so its shrink only shows when you come back. FAVE and PLAY shrink right away (PLAY shows during the launch animation).

The feel round changed more of the spec's motion (the glide, the launch length, the fade from black on return). Those changes and their reasons are in `docs/feel.md`, under "Choices the rules leave open" and "Changes after testing".

## Frame rate

Measured in melonDS in DS mode, not on a real DSi. Hold SELECT in the menu to see the numbers live. Both screens are running in all of these.

| What is happening | FPS | Average frame | Worst frame |
| --- | --- | --- | --- |
| Sitting still | 60 | 16% | 42% |
| Tapping the D-pad fast | 60 | 49% | 76% |
| Holding the D-pad | 60 | 52% | 76% |
| Changing tabs | 60 | 43% | 68% |
| Starting a launch and calling it off, over and over | 60 | 17% | 55% |

- Percent means "of the time one frame has". Anything under 100% means no dropped frame.
- These are from after the feel round. Moving costs more than before it (holding was 44% with a worst frame of 55%), because a held D-pad now moves 10 games a second and each move restarts the title's slide-in and repaints a list row. The launch and the return add almost nothing.
- What the big jobs cost, in percent of one frame: 3D scene 10 to 19, title strip on the top screen 25 to 29, repainting one list row about 30, repainting the tab row about 30, repainting the bar 15.
- The title strip is still the biggest single cost while moving. If a later step needs more room, start there.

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
python3 tools/emu.py film out 1.5      # every frame for 1.5 seconds, into the folder out/
```

Checking motion: `film` saves one picture per frame (60 a second) plus `top.png` and `bottom.png` with all frames side by side. Start the button press in the background first, so it lands while filming:

```
(sleep 0.3; python3 tools/emu.py key Down) & python3 tools/emu.py film out 1.5
```

Checking launch and return: pick "hello built with devkitARM", press A (the X key), wait for the app, then press START (Enter) inside it. The app exits and the menu comes back.

## Gotchas

Emulator:

- Key presses only reach melonDS when the mouse is over its window. `emu.py tap` moves the mouse there, so tap once before sending keys. `tap 252 100` hits a spot on the bottom screen that does nothing.
- melonDS ignores a normal `kill`. Use `kill -9` on the `melonDS` process, and only one copy should run at a time.
- Copy the new `zachjake.nds` into `test-sd/zachjake/` before each run, or returning from a game loads the old menu.
- melonDS settings are in `~/.var/app/net.kuribo64.melonDS/config/melonDS/melonDS.toml`. The SD folder goes in a top-level `[DLDI]` table. If you add `[Instance0.Something]`, add an empty `[Instance0]` line first or melonDS crashes when saving.
- `sudo` cannot ask for a password from a background command. `xdotool` is not installed and not needed.
- `test-sd/zachjake/settings.ini` can look like junk on the computer after melonDS is killed. That is melonDS's copy of the folder, not the menu: inside one run the menu saves and reads it fine. To start clean, delete `zachjake-test-sd.bin` and `zachjake-test-sd.bin.idx` next to `melonDS.toml` and run `tools/make_test_sd.sh` again.
- Screenshots are over 0.1 seconds late, so short things (a button shrinking) need the tap started in the background and the shot taken at once: `(python3 tools/emu.py tap 40 165 &); python3 tools/emu.py shot out.png`.
- Check small details by zooming in or counting pixels, not by looking at a row of small screenshots. For motion, read numbers off the filmed frames (where the yellow tile frame is, how bright the screen is) instead of judging by eye.
- Starting melonDS straight into the menu skips the part where a real DSi loads the menu. So a normal start in the emulator shows a few white frames before the splash, and a return from a game shows white the whole way.

Build and git:

- Keep the `-u "$(id -u):$(id -g)"` flag on docker, or the build files end up owned by root.
- This repo's git author is set to "Pouya" with GitHub's no-reply address (in `.git/config`), so the school email stays out of the public history. Do not change it without asking.

Launch and return:

- `launchGame` only runs after the 48-frame launch animation, from `finishLaunch()` in main.cpp. Nothing else may change the selected game while `launchFrame` is 0 or more.
- The menu leaves `zachjake/playing.txt` on the SD card right before a game starts and deletes it at startup. That file is the only way it knows a game just exited. Delete it by hand to see the splash again after a killed emulator run.
- The loader sets the screen brightness back to normal before the game starts, so the white fade does not leak into the game.
- A popup or the settings screen stops the main loop. If one opens during a fade, the screens stay part-faded until it closes. The "couldn't start" message waits for the fade to finish for this reason.

DSi 3D:

- Vertex numbers only reach 8 units. `scene.cpp` sends every position at quarter size and scales the world by 4. Use its `vertex()` and `moveOrigin()` helpers, never raw positions.
- A see-through amount of 0 means "draw outlines only" to the 3D chip. Skip the shape instead.
- See-through shapes that overlap each other need different polygon IDs, or one will not blend over the other.
- Calling `glTexImage2D` again on a texture of the same size reuses its memory. That is how icon slots get new pictures.
- Only one new icon texture is made per frame, so a slow SD card read cannot stall the animation for long.
- The top text layer is two strips (header rows 0 to 14, title area rows 146 to 191). Redraw and copy only the strip that changed. After anything draws over the whole top screen (settings, splash), call `clearTopText()`.

DSi 2D (bottom screen):

- After anything paints over the whole BOTTOM canvas (settings, a popup, the scan screen), call `bottomRedraw()`. `showMenuAgain()` in main.cpp does both screens.
- Never call `videoSetModeSub` after `bottomInit()`. It switches the sprites, the stripe layer and the window off.
- The BOTTOM canvas only owns rows 0 to 191 of its video memory. Row 192 and below is past the end of the memory bank. Never write there.
- A tiled layer's map has to sit in the first 62 KB of the bank. That is why the stripe layer is at the start of bank C and the canvas picture after it.
- Sprite memory (bank D, 128 KB) is nearly full: 122 KB used. A new sprite picture needs an old one to go.
- A 16-bit sprite's "alpha" must be 1 to 15. 0 hides the sprite. Blending inside a window only works if bit 5 of `SUB_WIN_IN` is set.
- Each screen line can only show so many sprite pixels (about 2,100). The list uses about 1,350 at worst. melonDS does not check this, a real DSi does.
- `bottomDraw()` must be the first thing after `swiWaitForVBlank()`, so sprites move while the screen is between pictures.

Working with helpers (subagents):

- A helper's private copy of the repo starts from the last pushed commit, not from local commits. Push first, or tell the helper to merge the local commit.
- Helpers cannot run the emulator. Give them the exact design (names, numbers, which files they may touch), have them build with no warnings and commit in their copy, then bring the commit over with `git cherry-pick -n` and test it here.
- Two helpers can work at once only if they touch different files (the feel round split `bottom.cpp` from `scene.cpp` and `main.cpp`).
