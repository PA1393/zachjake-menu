# Feel: how things move

The timing rules for the menu's animations. Follow these in every session.
Read this after `CLAUDE.md`, `REDESIGN-SPEC.md` and `PROGRESS.md`.

- All timings are frames at 60 fps (6 frames = a tenth of a second).
- These numbers are starting points. If something looks wrong in the emulator, change it, and write what changed and why in "Changes after testing" at the bottom.
- If the game-feel skill is installed, use it for guidance. Where it disagrees with this file, this file wins.
- Where this file disagrees with the motion numbers in `REDESIGN-SPEC.md` (the 14 percent glide, the 0.75 second launch, the fade in from black), this file wins.

## Shared building blocks

- One file of easing curves in fixed-point (`source/ease.cpp`): linear, ease-out cubic, ease-in cubic, ease-in-out cubic, and ease-out back (overshoot 1.70158).
- One small tween (from, to, frames, elapsed, curve) that can be re-aimed mid-move from its current value. It lives in the same file.
- Input is never blocked by an animation. A new press re-aims the tween from where it is.

## 1. Selection move

This is the most important one. Spend the most time here.

- The wheel turns one slot over 12 frames, ease-out cubic.
- Holding the D-pad repeats after 18 frames, then every 6 frames. During held repeats the turn takes 6 frames.
- On the last step only, the wheel overshoots by 2 to 3 degrees and settles over 8 more frames.
- The selected tile grows over 10 frames with ease-out back. The old one shrinks over 6 frames, ease-out. Keep the selected size from the spec (1.7 times a normal tile).
- After the wheel stops, the gondolas swing like a pendulum that dies down: start angle based on how fast the wheel was turning (8 degrees at most), about 3 swings over 24 to 30 frames.
- Bottom screen: the highlight slides to the new row over 6 to 8 frames, ease-out. Text swaps at once.

## 2. Launch (about 48 frames)

- Frames 0 to 6: the selected tile dips away from the camera and shrinks to 0.95.
- Frames 6 to 36: the tile flies at the camera, ease-in cubic.
- Frames 18 to 42: both screens fade to white with the master brightness register, ease-in.
- Frames 42 to 48: hold white, then start the game. Save the selected game and tab first, as v1 does.

## 3. Return from a game (about 30 frames)

- Skip the splash. Start with both screens white and the wheel already on the saved game.
- Fade from white over 24 frames, ease-out.
- The tile grows from 0.9 to full size with ease-out back over frames 8 to 20, and the gondolas get a gentle swing.

## Choices the rules leave open

The rules above do not say these, so they were picked while building. Change them freely.

Selection move:

- The wheel goes 2.5 degrees past its slot. The settle back uses ease-in-out cubic.
- The highlight on the bottom screen takes 7 frames. The list scrolls with the same 7 frames and the same curve, so the bar does not wobble while the list moves under it.
- The dark panel behind a row stays there when the row gets selected. The bar covers it when it arrives.
- After a tab change the wheel starts 1.5 slots to the side and turns in over 18 frames. When the menu opens it starts 3 slots to the side and turns in over 36 frames. (The splash round may change the second one.)
- The gondolas swing about the top of their hanger bar, not about their middle.
- The glow sits behind the selected game's tile and grows in with it.

Launch:

- The dip uses ease-out cubic (it answers the press at once) and moves the tile 0.4 units back.
- At the end of the fly the tile is about 3 times its selected size and 4.5 units closer (the prototype's numbers), and it has drifted to the middle of the screen. The glow is gone halfway through the fly.
- B calls the launch off until the screens are fully white (frame 42). The tile goes home and the screens fade back in 8 frames. Every other button and tap is ignored during the launch, so the game that was picked is the one that starts.
- If the game cannot be started, the screens fade back from white in 12 frames and then the "Couldn't start" message shows.
- The top screen's text and its dark panels stay in front of the flying tile, like in the prototype.

Return from a game:

- How the menu knows a game just exited: right before it starts a game it leaves a small file on the SD card (`zachjake/playing.txt`), and when it starts up it looks for that file and deletes it. One limit: if the DSi is switched off in the middle of a game, the next power-on also skips the splash and fades in from white, once.
- The tile starts at 0.9 of its size and 0.8 units further back, so it also comes toward the camera as it grows.
- The gentle swing is 3 degrees and starts together with the fade.
- A button still held from quitting the game (START, A) does not count as a new press in the menu.
- If A or PLAY is pressed before the return animation is over, the return ends at once and the launch starts as normal.

## Changes after testing

Numbers above that were changed after looking at the result in the emulator, and why.

Selection move:

- **Held repeats spin at a steady speed (linear), not ease-out.** With ease-out, every 6-frame turn slowed to a stop before the next one began, so the wheel stood still for about 3 of every 6 frames and looked like it was stuttering. Now it turns one slot every 6 frames without a pause. When the D-pad comes up, the wheel finishes its slot, runs 2.5 degrees past it in 3 frames, and settles over 8 frames. A single press is unchanged: 12 frames, ease-out cubic.
- **A finished turn waits while the D-pad is still down.** The first repeat comes 18 frames after the press, but the first turn is over after 12. Without the wait, the wheel started to settle back and was then yanked forward again.
- **The swing is a small pendulum, not a fixed "start angle, then 3 swings".** Each frame the gondolas get pushed by how much the wheel sped up or slowed down, pulled back toward hanging straight, and braked a little. So they trail behind when the wheel starts, swing on forward when it stops, and nothing jumps when a new press comes mid-swing. The numbers still match the rule: one swing there and back takes 18 frames, it dies down about 24 to 30 frames after the wheel stops, and it never goes past 8 degrees. A single press gives about 4.5 degrees.
- **The text swap on the bottom screen takes 2 frames, not 1.** Painting one row's text costs about 30 percent of a frame, so two rows in the same frame could drop a frame. The newly selected row is painted first, the old row one frame later.

Return from a game:

- **The menu waits 10 frames under full white before the fade starts**, so the whole return is about 34 frames, not 30. The top screen loads one game icon per frame and the bottom screen paints one list row per frame. Without the wait, icons and rows popped in during the fade.
- **Both screens are white from the menu's very first instruction**, before it knows whether a game just exited (it has to read the SD card to find out). The first version only went white after reading the card, and the film showed about 8 black frames between the white the DSi shows while loading and the menu's own white. The price: on a normal power-on in the emulator, the screens are white for a few frames before the splash goes to black. On a real DSi the screens should already be white while the menu loads, but that is not tested. The splash round should make the new splash start from white.
- **The tile's overshoot is small.** Ease-out back shoots about 10 percent past the end of a move, and this move is only from 0.9 to 1.0, so the tile goes about 1 percent over its size. It reads as a soft pop. For a bigger pop, start the tile smaller.
