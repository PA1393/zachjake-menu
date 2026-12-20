// Zach Jake Menu - the 3D picture on the top screen (the Night Park skin).
#pragma once
#include <vector>

// Sets up the 3D hardware. Call once, after gfxInit.
void sceneInit(void);

// Forgets which game icons are loaded as 3D textures.
// Call this whenever the game list itself is rebuilt (after a rescan).
void sceneForgetIcons(void);

// Draws one frame of the scene.
// 'visibleGames' holds the game numbers shown in the current tab,
// 'selectedIndex' says which entry of that list is selected.
void sceneDraw(const std::vector<int>& visibleGames, int selectedIndex);
