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

(filled in as each part is built)

## Changes after testing

Numbers above that were changed after looking at the result in the emulator, and why.

(none yet)
