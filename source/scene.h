// Zach Jake Menu - the 3D picture on the top screen (the Night Park skin).
#pragma once
#include <vector>

// Sets up the 3D hardware. Call once, after gfxInit.
void sceneInit(void);

// Forgets which game icons are loaded as 3D textures, and which tiles are
// growing or shrinking (both are kept by game number).
// Call this whenever the game list itself is rebuilt (after a rescan).
void sceneForgetIcons(void);

// Moves the animation forward by one 60th of a second: the wheel turns toward
// the selected game, the selected tile grows, the gondolas swing, the fireworks fly,
// and the selected tile makes its launch and return moves.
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
// Gives the gondolas a gentle swing that dies down by itself.
void sceneSwingGondolas(void);

// Draws one frame of the scene.
// 'visibleGames' holds the game numbers shown in the current tab.
void sceneDraw(const std::vector<int>& visibleGames);
