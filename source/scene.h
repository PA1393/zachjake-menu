// Zach Jake Menu - the 3D picture on the top screen (the Night Park skin).
#pragma once
#include <vector>

// Sets up the 3D hardware. Call once, after gfxInit.
void sceneInit(void);

// Forgets which game icons are loaded as 3D textures.
// Call this whenever the game list itself is rebuilt (after a rescan).
void sceneForgetIcons(void);

// Moves the animation forward by one 60th of a second: the wheel glides toward
// the selected game, the fireworks fly. 'selectedIndex' says which entry of the
// current tab's list is selected.
void sceneStep(int selectedIndex);

// Puts the wheel 'halfStepsAway' half-steps to the side of the selected game
// right away (no gliding). The wheel then glides into place from there.
void sceneSetCarousel(int selectedIndex, int halfStepsAway);

// Draws one frame of the scene.
// 'visibleGames' holds the game numbers shown in the current tab.
void sceneDraw(const std::vector<int>& visibleGames);
