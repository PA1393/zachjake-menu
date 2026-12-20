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
- Spec step 6 is complete with the boot splash (`docs/feel.md`, part 4): from white, the "ZACH JAKE" logo pops in inside the empty wheel, the bulbs and the bottom screen's dots light up one by one while the menu looks for games, then the logo fades and the tiles drop onto the wheel. Any button or a tap skips it from frame 30. A slow SD card just makes the bulbs and dots go round again. Coming back from a game still shows no splash.
- Spec step 7: the second look, Big Picture (blue sky, drifting light bars, rising squares, a row of covers on a floor line with reflections), and the switch between the two looks. The LOOK button on the touch screen switches, and so does "Look" in the settings screen. Both screens fade through white (`docs/feel.md`, part 5). The chosen look is saved in `settings.ini` as `skin`. Night Park is the default. The splash, the launch and the return all work in both looks.
- Spec step 8: the menu sounds (`docs/feel.md`, part 6). A tick for moving, two notes for tabs, favorite and unfavorite notes, a whoosh for the launch, a chime for the return and one for the splash. All made by `tools/make_sounds.py`, nothing downloaded. "Sound" in the settings screen switches them off, and that is saved. Pouya listened to them in melonDS and approved them. They were also measured (length, loudness, which frame they start on). Still untested on a real DSi.
- Spec step 9: `README.md` describes the menu as it is now (the two looks, the controls, the sounds, installing, building, testing in melonDS, what is tested and what is not). Its two pictures are `docs/night-park.png` and `docs/big-picture.png`: `emu.py shot` pictures from melonDS at double size. Take them again if a look changes.
- Launching a game and returning to the menu still work, with the same game selected on return (tested with the hello world test app, started by A, by the PLAY button and by tapping the selected row; a game with no emulator shows "Couldn't start" after the screens fade back). Tested again with A after the splash round, and in both looks after the skin round.

## Not done

All nine steps of the spec are built. What is left is trying it for real:

- Nothing has run on a real DSi yet. The install steps in `README.md` are untested too.
- The sounds have only been heard in melonDS. How they sound through the DSi's own speakers is untested. (To hear a changed sound on the computer: `python3 tools/make_sounds.py --wav some-folder` writes one .wav file per sound, or run the menu in melonDS in a window.)

## Where the code is

- `source/skin.cpp`: the colors of the two looks. Everything flat (text, bottom screen, settings, popups) asks `skin()` for its colors.
- `source/scene.cpp`: everything the 3D chip draws on the top screen, for both looks. The list position, the tile pop, the launch and return moves and the splash are shared. Only the scenery and where a tile is placed differ (`placeOnWheel`, `placeInRow`).
- `source/bottom.cpp`: everything on the bottom screen. Its header comment explains the layers.
- `source/gfx.cpp`: screen setup and 2D drawing onto "canvases" (top text layer, bottom screen, a 32x32 scratch canvas for icons, a 256x32 one for list rows).
- `source/main.cpp`: game list, tabs, buttons and touch, top screen text, the splash, hand off, launch, return and skin switch timelines, the v1 settings screen and popups.
- The splash is split three ways: main.cpp counts its frames and says when things start ("boot splash" and "hand off from the splash" sections), scene.cpp draws the logo, veil, bulbs and dropping tiles (`sceneSplash...`, `sceneDropTiles`), bottom.cpp draws the dots and fades the menu in (`bottomSplash...`).
- `source/sound.cpp`: starts and stops the sounds (`menuSoundPlay`, `menuSoundStop`). main.cpp says when. The sounds themselves are the lists of numbers in `source/sound_data.h`, which `tools/make_sounds.py` writes. To change a sound, change the script and run it again. Never edit `sound_data.h` by hand.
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
- **The middle button is LOOK**, like the prototype. It switches looks. The settings screen opens with START only.
- **The RECENT tab stays** (v1 had it, the prototype does not). With every system there can be 11 tabs, more than fit, so the tab row slides sideways to keep the current tab in the middle.
- **Fonts are v1's here too**, so the list text is bigger and rounder than the prototype's. Titles are in capitals like the prototype. The system name under the title uses the same colors as the pill on the top screen.
- **Games without a DS icon** show the system badge shrunk to 24x24. The letters on it get a bit rough at that size.
- **The bar covers the dim panel it slides over.** In the prototype the panel shows through for those few frames. Not noticeable.
- **Only one list row is repainted per frame**, and the bar and tabs wait a frame when a row is being repainted. After a tab change the rows pop in over about 4 frames. This is what keeps every frame under 100%.
- **The pill, list and bar start in place** when the menu opens, instead of gliding in from the top-left corner like the prototype. It looks better when coming back from a game.

Boot splash:

- **It does not look like the prototype's splash, on purpose.** The prototype drops the letters one by one on a flat dark screen. The splash brief asked for the logo popping in with the wheel's bulbs behind it, so that is what was built. The dots and "STARTING UP" on the bottom screen are the prototype's.
- **The park shows through behind the logo.** A dark see-through sheet (the "veil") dims the park instead of a flat dark screen, so the hand off is just the veil lifting. The bottom screen keeps its stripes.
- **The logo uses v1's big font, not the prototype's pixel font**, and it is drawn at its natural size so it stays sharp. The pop from 0.8 to full size is a real 3D scale.
- **Fades use the DSi's layer blending.** The top text layer fades in as a whole over the scene, and the bottom screen's tabs and buttons fade in as a whole over the stripes. The list rows fade through their sprites' see-through setting.
- **Looking for games cannot run in the background.** The splash gets one turn per folder the scan opens. In melonDS the whole scan takes about 3 frames. On a real, slow SD card the splash may skip frames while the card is read, but it keeps its speed because it counts screen refreshes.
- **The wheel no longer turns in when the menu opens.** It stands still and the tiles drop onto it.
- **The splash has one set of colors.** v1's themes no longer color it.

Skins (step 7):

- **v1's six color themes are gone.** The settings screen, the popups and the "finding games" screen use the colors of the look in use. The "Theme" row in settings became "Look".
- **Switching fades through white, not black** (the spec said black). Everything else in the menu fades through white, and the brief for this round asked for it.
- **Picking "Look" in settings closes the settings screen.** It fades to white and the menu fades in with the other look.
- **The row shows a sliver of a ninth cover at each screen edge**, like the prototype's screenshot. With exactly 8 games that can be the same game at both edges.
- **The veil of the Big Picture splash sits behind the covers**, so they drop in at full brightness, like the gondolas do.
- **The splash in Big Picture lights up the floor line**, since there is no wheel with bulbs. See `docs/feel.md`.
- **Loading the other look takes about 6 frames in one go** (saving to the SD card, repainting the stripes). It happens while both screens are white. The speed check shows it as one very long frame.

Sounds (step 8):

- **More sounds than the spec lists, and different ones.** The spec has five beeps (launch as four rising notes, "back" as one low note). The brief for this round asked for seven: a tick, tabs, favorite, unfavorite, a whoosh for the launch, a chime for the return and a chime for the splash. There is no "back" sound.
- **The settings screen has 9 rows now** ("Sound" is new), so each row is 2 pixels shorter.
- **The program grew from 382 KB to 451 KB.** 67 KB of that is the sounds.

The feel round changed more of the spec's motion (the glide, the launch length, the fade from black on return). Those changes and their reasons are in `docs/feel.md`, under "Choices the rules leave open" and "Changes after testing".

## Frame rate

Measured in melonDS in DS mode, not on a real DSi. Hold SELECT in the menu to see the numbers live. Both screens are running in all of these.

| What is happening | FPS | Average frame | Worst frame |
| --- | --- | --- | --- |
| Night Park: sitting still | 60 | 16% | 52% |
| Night Park: tapping the D-pad fast | 60 | 49% | 76% |
| Night Park: holding the D-pad | 60 | 56% | 82% |
| Night Park: changing tabs | 60 | 32% | 76% |
| Night Park: starting a launch and calling it off, over and over | 60 | 17% | 55% |
| Night Park: the hand off after the splash | 60 | 24% | 53% |
| Big Picture: sitting still | 60 | 9% | 50% |
| Big Picture: holding the D-pad | 60 | 46% | 90% |
| Big Picture: changing tabs | 60 | 23% | 76% |
| Switching looks (either way) | 57 for one second | 22% | about 600%, under white |

- Percent means "of the time one frame has". Anything under 100% means no dropped frame.
- Sitting still, holding the D-pad and changing tabs were measured again in both looks with the sounds on (the numbers in the table). Starting a sound costs a little: the worst frame while holding the D-pad went from 76% to 82% in Night Park and from 73% to 90% in Big Picture, and while changing tabs from 72% to 76% and from 63% to 76%. Still no dropped frame. The tapping, launch and hand off rows are from before the sounds.
- Before the sounds, sitting still, holding the D-pad and changing tabs were measured in both looks after the skin round. Night Park did not get slower. Big Picture's scene is cheaper to draw than the park (8% against 16% sitting still).
- Switching looks has one frame that takes as long as 6: the new look is saved and the bottom screen repainted while both screens are white. Three frames get skipped in that second, and nobody can see it. Everything the player can see stays at 60.
- The launch and hand off rows are from before the skin round. Moving costs more than before it (holding was 44% with a worst frame of 55%), because a held D-pad now moves 10 games a second and each move restarts the title's slide-in and repaints a list row. The launch and the return add almost nothing.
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
python3 tools/emu.py hover             # same, but without a tap (a tap skips the splash)
python3 tools/emu.py key Down          # tap a key
python3 tools/emu.py key BackSpace 3   # hold a key for 3 seconds
python3 tools/emu.py shot out.png      # 256x384 picture of both screens
python3 tools/emu.py film out 1.5      # every frame for 1.5 seconds, into the folder out/
```

Checking motion: `film` saves one picture per frame (60 a second) plus `top.png` and `bottom.png` with all frames side by side. Start the button press in the background first, so it lands while filming:

```
(sleep 0.3; python3 tools/emu.py key Down) & python3 tools/emu.py film out 1.5
```

Checking sounds when nobody is there to listen (record and measure): `tools/sound_test.py` sends melonDS's sound to a private output that goes nowhere, so nothing plays on the computer's speakers, and `emu.py film ... sound` records it together with the film.

```
(start melonDS on the hidden display as above, then right away:)
python3 tools/sound_test.py quiet               # melonDS now plays into the private output
python3 tools/emu.py hover
(sleep 0.3; python3 tools/emu.py key Right) & python3 tools/emu.py film out 1.5 sound
python3 tools/sound_test.py list out            # every sound: start and end frame, length, loudness
python3 tools/sound_test.py done                # when finished: take the private output away
```

`python3 tools/make_sounds.py` prints each sound's length and loudness as it is made, and refuses to write the file if one is out of its range.

Checking launch and return: pick "hello built with devkitARM", press A (the X key), wait for the app, then press START (Enter) inside it. The app exits and the menu comes back.

## Gotchas

Emulator:

- Key presses only reach melonDS when the mouse is over its window. `emu.py tap` moves the mouse there, so tap once before sending keys. `tap 252 100` hits a spot on the bottom screen that does nothing.
- melonDS ignores a normal `kill`. Use `kill -9` on the `melonDS` process, and only one copy should run at a time.
- Copy the new `zachjake.nds` into `test-sd/zachjake/` before each run, or returning from a game loads the old menu.
- melonDS settings are in `~/.var/app/net.kuribo64.melonDS/config/melonDS/melonDS.toml`. The SD folder goes in a top-level `[DLDI]` table. If you add `[Instance0.Something]`, add an empty `[Instance0]` line first or melonDS crashes when saving.
- `sudo` cannot ask for a password from a background command. `xdotool` is not installed and not needed.
- `test-sd/zachjake/settings.ini` can look like junk on the computer after melonDS is killed. That is melonDS's copy of the folder, not the menu: inside one run the menu saves and reads it fine. To start clean, delete `zachjake-test-sd.bin` and `zachjake-test-sd.bin.idx` next to `melonDS.toml` and run `tools/make_test_sd.sh` again.
- **If the menu does not come back from a game in melonDS (both screens stay white), suspect melonDS's SD card file first.** melonDS keeps its own copy of `test-sd/` in `zachjake-test-sd.bin`, and killing melonDS over and over damages it. This cost a long hunt in the sounds round: the bigger `zachjake.nds` was stored scrambled in that file, so the return loaded junk, while a menu that was 68 KB smaller still worked. Delete `zachjake-test-sd.bin` and `zachjake-test-sd.bin.idx` next to `melonDS.toml` and start melonDS again: it makes a fresh copy from `test-sd/`.
- melonDS plays the menu's sounds on the computer's speakers unless its sound is sent somewhere else. Run `python3 tools/sound_test.py quiet` right after starting it (see "Checking sounds"). Passing `PULSE_SINK` to flatpak does not work.
- The sound recording of `emu.py film ... sound` starts about 14 frames after the film's first picture. A sound that starts earlier than that (the splash chime, if the film starts right at boot) is cut off at the front. Start a second, longer recording before melonDS (`ffmpeg -f pulse -i zachjake-test.monitor -t 9 early.wav`) and line the two up by the sound they share.
- Sounds in a recording start 1 to 2 frames after the picture shows the same thing. That is melonDS and the recorder, and it is the same for every sound. Compare sounds with each other, not with zero.
- Screenshots are over 0.1 seconds late, so short things (a button shrinking) need the tap started in the background and the shot taken at once: `(python3 tools/emu.py tap 40 165 &); python3 tools/emu.py shot out.png`.
- Check small details by zooming in or counting pixels, not by looking at a row of small screenshots. For motion, read numbers off the filmed frames (where the yellow tile frame is, how bright the screen is) instead of judging by eye.
- Starting melonDS straight into the menu skips the part where a real DSi loads the menu. So a normal start in the emulator shows a few white frames before the splash, and a return from a game shows white the whole way.
- Filming the splash: start filming only when the melonDS window has reached its full size (`emu.py win` ends in `256, 405)`), or the film comes out empty. The film starts a few frames before the splash does, so count frames from the first one that is less than fully white. The recorder repeats a frame now and then, so film timings are good to about 1 frame.
- Holding SELECT for the speed numbers also skips the splash. To measure the hand off, press SELECT during the splash and read the numbers one second later.
- melonDS forgets what the menu saved (settings, last game) when it is killed, so a saved look cannot be checked by killing and restarting it. Either check it across a game (launch the hello app and quit it: the menu starts again from the saved settings), or write `skin=1` into `test-sd/zachjake/settings.ini` by hand before starting melonDS.
- `tools/emu.py` only sends keys when the mouse is over the window. After a restart, call `hover` (or `tap`) before the first key, or nothing arrives.
- To test a slow SD card, put a short wait (a few `swiWaitForVBlank()`) in `showSplashDuringScan` in main.cpp for one test build. To test "No SD card", make the `libraryInit()` check in `main()` fail for one test build. Take both out again.

Build and git:

- Keep the `-u "$(id -u):$(id -g)"` flag on docker, or the build files end up owned by root.
- This repo's git author is set to "Pouya" with GitHub's no-reply address (in `.git/config`), so the school email stays out of the public history. Do not change it without asking.

Sounds:

- `soundPlaySample` waits for the sound chip's side to answer with a channel number, so starting a sound costs a few percent of a frame. Do not start sounds every frame.
- A sound's samples must start on a 4-byte boundary and its size must be a whole number of 4 bytes. `make_sounds.py` takes care of both.
- The DS has 16 sound channels and a finished sound frees its channel by itself. `sound.cpp` remembers which sound used each channel last, so stopping one sound can never cut off another.
- Nothing has to be stopped before a game starts: the loader switches every sound channel off itself.

Launch and return:

- `launchGame` only runs after the 48-frame launch animation, from `finishLaunch()` in main.cpp. Nothing else may change the selected game while `launchFrame` is 0 or more.
- The menu leaves `zachjake/playing.txt` on the SD card right before a game starts and deletes it at startup. That file is the only way it knows a game just exited. Delete it by hand to see the splash again after a killed emulator run.
- The loader sets the screen brightness back to normal before the game starts, so the white fade does not leak into the game.
- A power-on (no `playing.txt`) runs `runSplash()` and then `startHandOff()`. A return from a game runs neither. Keep it that way: the two paths only share the scan.
- The hand off runs inside the main loop, so buttons work during it. The settings screen and the sorting message wait until `handOffRunning` is false.
- A popup or the settings screen stops the main loop. If one opens during a fade, the screens stay part-faded until it closes. The "couldn't start" message waits for the fade to finish for this reason.

DSi 3D:

- Vertex numbers only reach 8 units. `scene.cpp` sends every position at quarter size and scales the world by 4. Use its `vertex()` and `moveOrigin()` helpers, never raw positions.
- A see-through amount of 0 means "draw outlines only" to the 3D chip. Skip the shape instead.
- See-through shapes that overlap each other need different polygon IDs, or one will not blend over the other.
- Calling `glTexImage2D` again on a texture of the same size reuses its memory. That is how icon slots get new pictures.
- Only one new icon texture is made per frame, so a slow SD card read cannot stall the animation for long.
- The top text layer is blended over the scene as a whole (`setTopTextSolid`, 0 to 16). The main loop sets it every frame from `sceneTextPanelsShown()`, so the text fades together with the dark panels behind it. It starts at 16 (`gfxInit`), and only the splash sets it to 0.
- The splash logo and the veil are see-through shapes with their own polygon IDs (4 and 5). The bulbs are drawn after the veil, in front of it.
- `sceneInit` only reserves the two logo word textures. `sceneSkinChanged` paints them, so it has to run before the splash. main.cpp's `showSkin()` calls it and `bottomSkinChanged()` right after the settings are read, and again at every switch.
- Colors that are baked into pictures do not change by themselves when the look changes: the icon textures and row icons (the dark color where an icon is see-through), the logo words, the stripes, the panel and bar sprites, the tabs and buttons on the canvas. The two `...SkinChanged` functions redo or mark all of them. A new baked-in color has to be added there.
- Big Picture's see-through shapes use polygon IDs 6 to 10 (bars, squares, floor line, and two for the reflections so neighbours blend over each other).
- The top text layer is two strips (header rows 0 to 14, title area rows 146 to 191). Redraw and copy only the strip that changed. After anything draws over the whole top screen (settings, splash), call `clearTopText()`.

DSi 2D (bottom screen):

- After anything paints over the whole BOTTOM canvas (settings, a popup, the scan screen), call `bottomRedraw()`. `showMenuAgain()` in main.cpp does both screens.
- Never call `videoSetModeSub` after `bottomInit()`. It switches the sprites, the stripe layer and the window off.
- The BOTTOM canvas only owns rows 0 to 191 of its video memory. Row 192 and below is past the end of the memory bank. Never write there.
- A tiled layer's map has to sit in the first 62 KB of the bank. That is why the stripe layer is at the start of bank C and the canvas picture after it.
- Sprite memory (bank D, 128 KB) is nearly full: 122 KB used. A new sprite picture needs an old one to go.
- A 16-bit sprite's "alpha" must be 1 to 15. 0 hides the sprite. Blending inside a window only works if bit 5 of `SUB_WIN_IN` is set.
- Each screen line can only show so many sprite pixels (about 2,100). The list uses about 1,350 at worst. melonDS does not check this, a real DSi does.
- During the splash the window hides the canvas everywhere except the list area (`SUB_WIN_OUT` without bit 3), so the dots show and the tabs and buttons do not. `bottomSplashEnd()` puts it back.
- The canvas is blended over the stripes (`REG_BLDALPHA_SUB`). `bottomInit()` sets it to "all canvas". If it is ever left at 0 the whole bottom canvas comes out black (this happened on the "No SD card" screen).
- `bottomDraw()` must be the first thing after `swiWaitForVBlank()`, so sprites move while the screen is between pictures.

Working with helpers (subagents):

- A helper's private copy of the repo starts from the last pushed commit, not from local commits. Push first, or tell the helper to merge the local commit.
- Helpers cannot run the emulator. Give them the exact design (names, numbers, which files they may touch), have them build with no warnings and commit in their copy, then bring the commit over with `git cherry-pick -n` and test it here.
- Two helpers can work at once only if they touch different files (the feel round split `bottom.cpp` from `scene.cpp` and `main.cpp`; the splash round gave one helper `bottom.cpp`, one `scene.cpp`, and kept `main.cpp` and `gfx.cpp` here).
