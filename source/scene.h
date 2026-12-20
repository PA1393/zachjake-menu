// Zach Jake Menu - the 3D picture on the top screen, in both looks (Night Park and Big Picture).
#pragma once
#include <vector>

// Sets up the 3D hardware. Call once, after gfxInit.
void sceneInit(void);

// Forgets which game icons are loaded as 3D textures, and which tiles are
// growing or shrinking (both are kept by game number).
// Call this whenever the game list itself is rebuilt (after a rescan).
void sceneForgetIcons(void);

// Makes the scene match the look in use (skin() in skin.h): paints the logo
// in the new colors, makes the game icons again (one per frame, as usual),
// and puts Big Picture's light bars and rising squares at their starting
// places. Which game is selected stays as it is.
// Call it once at startup, after the settings are read and before the
// splash or the return from a game starts, and again every time the player
// switches looks (while both screens are white).
void sceneSkinChanged(void);

// Moves the animation forward by one 60th of a second: the wheel turns (or the
// row of covers glides) toward the selected game, the selected tile grows, the
// gondolas swing, the scenery moves, and the selected tile makes its launch and
// return moves.
// 'visibleGames' holds the game numbers shown in the current tab, and
// 'selectedIndex' says which entry of it is selected. With enough games the list
// goes round the wheel, and when the selection jumps from the last game to the
// first (or back) the wheel takes the short way.
// 'heldRepeat' is true when this move came from holding the D-pad down. Those
// turns are quicker, so the wheel keeps up with the repeats.
// 'dpadHeld' is true while a D-pad direction is down. Another move may be about
// to come then, so the wheel waits before it swings back onto its slot.
void sceneStep(const std::vector<int>& visibleGames, int selectedIndex, bool heldRepeat, bool dpadHeld);

// Puts the wheel 'halfStepsAway' half-steps to the side of the selected game
// right away, then turns it onto the selected game over 'frames' frames, with
// the same overshoot and swing as a normal move.
void sceneSpinIn(int selectedIndex, int halfStepsAway, int frames);

// The selected tile's moves when a game is started (main.cpp runs the launch).
// Launch frames 0 to 6: the selected tile dips away from the camera and shrinks a little.
void sceneTileDip(void);
// Launch frames 6 to 36: it flies at the camera.
void sceneTileFly(void);
// The launch was called off: it goes back to its normal place and size.
void sceneTileHome(void);

// Coming back from a game (main.cpp runs the return): the wheel stands on the
// selected game with nothing moving, and that game's tile is already the
// selected one, but a little small and a little further away (0.9 of its size).
// 'visibleGames' and 'selectedIndex' are the same as for sceneStep.
void sceneArrive(const std::vector<int>& visibleGames, int selectedIndex);
// Return frames 8 to 20: the tile grows from 0.9 to full size, shooting a
// little past and coming back.
void sceneTilePop(void);
// Gives the gondolas a gentle swing that dies down by itself. (Big Picture's
// covers do not swing, so there it shows nothing.)
void sceneSwingGondolas(void);

// The boot splash (main.cpp runs it; docs/feel.md, "4. Boot splash").
// Starts the splash: a dark veil hangs over the scenery, there are no game tiles,
// the 13 splash lights are all off, the dark panels behind the text are gone, and
// the "ZACH JAKE" logo pops in over 24 frames (from 0.8 of its size to full size,
// with ease-out back).
// Call it once, before the first sceneStep.
void sceneSplashStart(void);
// Splash frame 16: the word "MENU" fades in under the logo over 8 frames.
void sceneSplashShowMenuWord(void);
// Says how many of the 13 splash lights are lit. In Night Park they are the
// wheel's bulbs, counted from the left end of the rim, down round the bottom, to
// the right end. In Big Picture they are dashes along the floor line, counted
// from the left.
void sceneSplashBulbs(int litCount);
// The games have been found: the wheel stands on the selected game with nothing
// moving (like sceneArrive, but the selected tile is at its full size). The tiles
// stay hidden, and their icons load unseen, until sceneDropTiles.
// Call it right after the game list is rebuilt (after sceneForgetIcons).
void sceneSplashGamesFound(const std::vector<int>& visibleGames, int selectedIndex);
// Hand off frame 0: the logo and "MENU" fade out over 8 frames, the veil lifts
// over 18 frames, and the bulbs go back to their normal blinking (in Big
// Picture, the dashes become one line that thins to the floor line as the veil lifts).
void sceneSplashEnd(void);
// Hand off frame 4: the tiles drop into place from above the screen, each
// with a small bounce, 2 frames apart. The selected game's tile goes first, then
// the ones next to it, left and right in turns. 'selectedIndex' is the same as
// for sceneStep.
void sceneDropTiles(int selectedIndex);
// Hand off frame 10: the dark panels behind the text fade in over 18 frames.
void sceneShowTextPanels(void);
// How far the panels behind the text have faded in: 0 = gone, 4096 = fully there.
// main.cpp fades the text layer by the same amount.
int sceneTextPanelsShown(void);

// Draws one frame of the scene.
// 'visibleGames' holds the game numbers shown in the current tab.
void sceneDraw(const std::vector<int>& visibleGames);
