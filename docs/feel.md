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

## 4. Boot splash (about 120 frames)

Only when the DSi is switched on. Coming back from a game never shows it (see part 3).

- It starts from white, because the screens are already white while the DSi loads the menu. Both screens fade in from white over 20 frames, ease-out.
- Frames 0 to 24: the "ZACH JAKE" logo pops in on the top screen, growing from 0.8 to full size with ease-out back. "MENU" appears under it.
- Frames 24 to 84: hold. The Ferris wheel's bulbs light up one by one behind the logo, and the loading dots on the bottom screen light up one by one.
- Frames 84 to 120: hand off to the menu. The logo fades out and the game tiles drop onto the wheel with a small bounce, 2 frames apart.
- Any button skips it after frame 30.
- The menu looks for games on the SD card during the splash. If that takes longer than the splash, the bulbs and dots keep going until it is done, then the hand off starts.

## 5. Switching looks (about 46 frames)

The menu has two looks, Night Park and Big Picture. The LOOK button on the touch screen switches between them, and so does "Look" in the settings screen.

- Both screens fade to white over 14 frames, ease-in.
- The new look is loaded while the screens are white.
- Both screens fade back in from white over 20 frames, ease-out.
- The same game stays selected.

Parts 1 to 4 apply to both looks. In Big Picture the row of covers glides the way the wheel turns, the selected cover pops, and the launch and the return are the same.

## 6. Sounds

Seven short sounds, all from notes of C major, all made by `tools/make_sounds.py`. "Sound" in the settings screen switches them off.

- Selection move: a tiny quiet tick, 35 ms, on the frame of the press. Each tick plays a little higher or lower than the last, anywhere up to 4 percent either way. Two ticks never play on top of each other: a new tick stops the last one first.
- Changing tabs: two quick rising notes, 110 ms, on the press.
- Favorite: two rising notes, 180 ms. Unfavorite: one lower note, 120 ms.
- Launch: a rising whoosh, 800 ms, which is the whole launch (48 frames). It starts on launch frame 0 and is loudest at frame 42, when both screens have turned white. If B calls the launch off, the whoosh stops at once.
- Return from a game: a soft chime, 300 ms, on the frame the fade from white starts.
- Boot splash: a chime, 560 ms, on the first frame of the splash, as the logo starts to pop.

## Choices the rules leave open

The rules above do not say these, so they were picked while building. Change them freely.

Selection move:

- The wheel goes 2.5 degrees past its slot. The settle back uses ease-in-out cubic.
- The highlight on the bottom screen takes 7 frames. The list scrolls with the same 7 frames and the same curve, so the bar does not wobble while the list moves under it.
- The dark panel behind a row stays there when the row gets selected. The bar covers it when it arrives.
- After a tab change the wheel starts 1.5 slots to the side and turns in over 18 frames. (When the menu opens after the splash, the wheel stands still and the tiles drop onto it, see the boot splash below.)
- The gondolas swing about the top of their hanger bar, not about their middle.
- The glow sits behind the selected game's tile and grows in with it.

Launch:

- The dip uses ease-out cubic (it answers the press at once) and moves the tile 0.4 units back.
- At the end of the fly the tile is about 3 times its selected size and 4.5 units closer (the prototype's numbers), and it has drifted to the middle of the screen. The glow is gone halfway through the fly.
- B calls the launch off until the screens are fully white (frame 42). The tile goes home and the screens fade back in 8 frames. Every other button and tap is ignored during the launch, so the game that was picked is the one that starts.
- If the game cannot be started, the screens fade back from white in 12 frames and then the "Couldn't start" message shows.
- The top screen's text and its dark panels stay in front of the flying tile, like in the prototype.

Boot splash:

- What is behind the logo: the park itself, under a dark veil (the prototype's splash color, about 68 percent solid). The wheel is empty. Its bulbs sit in front of the veil, so they shine at full brightness. The bottom screen keeps its striped background.
- The logo is the big font at its natural size with 2 extra pixels between letters, so it stays sharp. It sits inside the wheel (rows 48 to 79), with "MENU" in the small font under it. "MENU" fades in over frames 16 to 24.
- 13 bulbs are on screen. They light from the left end of the rim round the bottom to the right end, one every 4 frames. The 7 dots light one every 8 frames. Both start at frame 28 and finish at frame 76, then stay lit for 8 frames.
- If the menu is still looking for games at frame 84, the bulbs and dots go dark and start over, every 60 frames. The hand off starts 10 frames after the games are found, wherever the round is. Those 10 frames are for loading the game icons and painting the list rows unseen, so nothing pops in.
- Looking for games starts at frame 12, when the logo has reached its size. Reading the SD card cannot be paused to draw a frame, so the splash only gets a turn between two folders. On a slow card it may skip frames then. The timing stays right, because the splash counts screen refreshes.
- Skipping: a press or a tap at any time during the splash is remembered, and the hand off starts at frame 30 at the earliest. The press does nothing else (A does not start a game). A button already held when the menu starts does not count.
- The hand off, counted from its own start (frame 84, or the skip):
  - Frame 0: the logo fades out over 8 frames, the veil lifts over 18, and the bulbs go back to blinking. On the bottom screen the dots fade out over 8 frames, then the tabs, the list and the buttons fade in over 18.
  - Frame 4: the tiles drop from above the screen (5.5 units up), 14 frames each. The selected game's tile goes first, then the ones next to it, left and right in turns. The glow comes in with the selected tile.
  - Frame 10: the top screen's text and the dark panels behind it fade in over 18 frames, and the title slides in.
  - Frame 12: the selected tile has landed, and the gondolas get the same gentle 3 degree swing as on a return from a game.
  - Frame 36: done.
- The wheel stands still during the hand off. Before the splash round it started 3 slots to the side and turned in.
- Buttons work during the hand off. Only the settings screen and the sorting message wait until it is over, because they paint over both screens.
- With no SD card there is no splash: the screens go straight from white to the empty park and the "No SD card" message.

Switching looks:

- The timeline, counted from the tap on LOOK: frames 0 to 14 fade to white, frame 16 load the other look (the screens have been white for a moment by then), frames 16 to 26 run the menu under white, frames 26 to 46 fade in.
- The 10 frames under white are for the same reason as on a return from a game: the top screen loads its game icons one per frame and the bottom screen repaints its list rows one per frame. Without the wait they would pop in during the fade.
- Loading the other look (saving the choice to the SD card, repainting the bottom screen's stripes) takes about 6 frames in one go. It happens under white, so nobody sees the menu stand still.
- Every button and tap is ignored during the switch. LOOK itself waits until the hand off from the splash is over.
- From the settings screen: "Look" fades the settings screen to white over the same 14 frames, closes it, and the menu fades in with the other look. So the settings screen is left behind, which also shows the result right away.
- The chosen look is saved in `settings.ini` at the switch, so it is still picked after a restart and after a game.

Big Picture:

- The row of covers uses the same position, the same turn timings and the same "a touch past, then settle" as the wheel. Only where a cover is placed differs (the prototype's numbers: the selected cover in the middle, the others 2.3 units out and then 1.15 apart, turned 54 degrees and 2 units further back).
- "A touch past" is the same share of one step as on the wheel (2.5 of 30 degrees there). In the row that comes to 6 pixels for the selected cover.
- The selected cover grows by 110 percent (the wheel's tile grows by 70 percent), with the same pop.
- Covers do not swing or bob. The gondola swing has no meaning in a row.
- Each cover's reflection is tied to it: it turns and grows with the cover, fades out during the launch fly (gone halfway, like the glow) and fades in as a cover lands at the end of the splash.
- The launch and the return use the same moves and frames as in Night Park. During the dip the cover shrinks about its middle, so its bottom edge lifts 2 pixels off the floor line for those 6 frames.
- The splash in Big Picture: the floor line takes the place of the wheel's bulbs. It shows as 13 dashes that light up one by one from the left. At the hand off the dashes join into one line that thins to the normal floor line while the veil lifts, and the covers drop onto it.

Return from a game:

- How the menu knows a game just exited: right before it starts a game it leaves a small file on the SD card (`zachjake/playing.txt`), and when it starts up it looks for that file and deletes it. One limit: if the DSi is switched off in the middle of a game, the next power-on also skips the splash and fades in from white, once.
- The tile starts at 0.9 of its size and 0.8 units further back, so it also comes toward the camera as it grows.
- The gentle swing is 3 degrees and starts together with the fade.
- A button still held from quitting the game (START, A) does not count as a new press in the menu.
- If A or PLAY is pressed before the return animation is over, the return ends at once and the launch starts as normal.

Sounds:

- The notes: the tick is one short E6. Tabs are E5 then G5. Favorite is C6 then G6, unfavorite is one G4. The return chime is C5, E5 and G5 with a soft start. The splash chime is C5, E5, G5, C6, one after the other. The whoosh is a hiss that gets brighter plus a tone gliding up from C4 to C6.
- The tick is much quieter than the rest (volume 36 of 127, the others 90 to 110), because it plays far more often than anything else.
- "Stop the last one first" is done for every sound, not only the tick. The same sound never plays twice at once.
- Tapping another row on the touch screen ticks too. With only one game in the list the D-pad moves nothing, so there is no tick.
- The whoosh's loudest moment is 700 ms in, which is launch frame 42. Its last 100 ms fade out while the screens hold white.
- Skipping the splash does not cut the chime off. The earliest skip is at frame 30 and the chime is over by frame 34.
- A return from a game plays only the return chime, never the splash chime.
- Switching looks, opening the settings screen and moving inside it are silent. Nobody asked for sounds there. Switching "Sound" on answers with the tab sound, so the player hears what they get.
- The "No SD card" screen is silent.
- The setting is saved as `sound=` in `settings.ini`, like the look. It starts as on.
- The sounds are 16,000 samples a second, one channel, and sit inside the program (67 KB). They are played with libnds's plain `soundPlaySample`. No music library is needed.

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

Boot splash:

- **The logo sits 20 pixels higher than in the prototype.** At the prototype's height it sat on the wheel's bottom rim, and "MENU" was on top of the bulbs. Now both words are inside the wheel and the bulbs light up around them.
- **The tiles' bounce is smaller than plain ease-out back.** Ease-out back goes 10 percent past the end, and 10 percent of a 5.5 unit drop put the selected tile 14 pixels below its place, into the title. The drop now mixes 3 parts ease-out back with 1 part plain ease-out. Measured: the selected tile goes 7 pixels below its place and is back 6 frames later.
- **The logo fades out in 8 frames, not 12.** At 12 it was still half there when the first tile fell through it.
- **Looking for games starts at frame 12, not at frame 24.** Starting with the hold, the earliest skip came out at frame 37 (3 frames of looking plus the 10 frames to get ready). Now a skip lands on frame 30.
- **The unlit dots are lighter than the prototype's** (#483a7c, not #2a2350). The prototype's color could not be seen on the striped purple background.
- Measured on film in melonDS, counted from the first frame of the fade: logo at full width by frame 12, first bulb and dot at 28, last at 76, hand off at 84, the selected tile reaches its place at 94, is at the bottom of its bounce at 96 and back in place at 102. Both screens' text is fully faded in by 112. The fade from white looks finished at frame 14, because ease-out does most of its work early. With a skip, the hand off starts on frame 30. With looking for games slowed down to about 2 seconds as a test, the bulbs and dots went round twice, started a third round, and the hand off came 10 frames after the games were found.

Switching looks and Big Picture:

- Measured on film in melonDS, switching with LOOK: the fade to white takes 14 frames, the screens stay white for 15 frames (12 by the timeline plus about 3 for the frames skipped while the look loads), and the fade in takes 20. From the settings screen: 14 frames to white, 14 white, 20 in. On the first frame of the fade in, every icon, list row, tab and button is already there in the new colors.
- Measured, one move in Big Picture: the selected cover is 6 pixels past its place 11 frames after the press and back in place at frame 18. Same as the wheel.
- Measured, launch in Big Picture: both screens are white 42 frames after the press, the same as in Night Park.
- Nothing had to be changed after testing.

Sounds:

- **Pouya listened to the sounds in melonDS and approved them.** They have not been heard on a real DSi yet. Everything below is measured, in melonDS, by recording the sound together with the film (`tools/sound_test.py`).
- From the script, before the DSi plays them: tick 35 ms, tabs 110 ms, favorite 180 ms, unfavorite 120 ms, whoosh 800 ms (loudest 10 ms at 702 ms), return 300 ms, splash 560 ms. Every sound peaks at 90 percent of full scale and starts and ends on silence.
- Recorded from melonDS: tick 30 to 34 ms with a peak of -18 dB, tabs 108 to 110 ms at -9.5 dB, favorite 176 ms at -9.2 dB, unfavorite 116 ms at -8.9 dB, whoosh 748 to 754 ms at -8.3 dB, return 288 to 292 ms at -10 dB, splash 543 to 546 ms at -9.1 dB. The recorded lengths are a few ms short because the last quiet bit of each sound is too quiet to count.
- On the right frame: every sound starts 1 to 2 film frames after the first frame that shows its action (tick 1.6 to 1.7, tabs 1.6 to 1.7, favorite 1.9 to 2.0, unfavorite 1.6 to 1.8, return 1.1 to 1.6, splash 1.3 to 1.6). The delay is the same for all of them, so it is how long melonDS and the recorder take to pass sound on, not the menu being late.
- The whoosh is at its loudest 42.5 to 42.9 film frames after the first frame that shows the press. Take off the same 1 to 2 frames and that is launch frame 41 to 42. The same in both looks.
- Calling a launch off with B: the whoosh stops within one frame of the frame the screens start fading back.
- Holding the D-pad: one tick every 6 frames, each about 32 ms long, so there are about 4 silent frames between two ticks. 14 ticks in a row had pitches from 1270 to 1374 Hz, which is 3.6 percent below to 4.2 percent above E6.
- With sound off, a move, two tab changes, a favorite, an unfavorite, a launch and a return recorded nothing at all. The setting was still off after coming back from a game.
- Nothing had to be changed after testing.
