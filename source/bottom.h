// Zach Jake Menu - the touch screen: tabs, the game list and three buttons.
//
// The picture is made of hardware layers and sprites (see bottom.cpp), so the
// parts that slide around do not have to be redrawn while they move.
// The colors come from the skin in use (skin.h).
#pragma once
#include <string>
#include <vector>

// Sets up the bottom screen's layers and sprites. Call once, after gfxInit.
void bottomInit(void);

// Tells the bottom screen which tabs exist, from left to right.
// Call this whenever the list of tabs changes.
void bottomSetTabs(const std::vector<std::string>& tabNames);

// Moves the animation forward by one 60th of a second: the tab pill, the
// selection bar and the list glide toward where they belong.
// 'currentTab' is the chosen tab, 'selectedIndex' is the chosen entry of the
// current tab's list, and 'gameCount' is how many games that list has.
void bottomStep(int currentTab, int selectedIndex, int gameCount);

// Shows one frame. Call it right after waiting for the screen refresh, so the
// moving parts change while the screen is between two pictures.
// 'visibleGames' holds the game numbers shown in the current tab.
void bottomDraw(int currentTab, const std::vector<int>& visibleGames, int selectedIndex);

// What a tap on the touch screen landed on.
enum Tap { TAP_NOTHING, TAP_TAB, TAP_ROW, TAP_FAVE, TAP_LOOK, TAP_PLAY };

// Works out what a tap at pixel (x, y) hit. For TAP_TAB, 'index' is set to the
// tab's number. For TAP_ROW, 'index' is set to the entry of the current list.
Tap bottomTap(int x, int y, int* index);

// Makes one of the three buttons shrink for a moment, as if it was pressed.
// 'button' is TAP_FAVE, TAP_LOOK or TAP_PLAY.
void bottomPressButton(Tap button);

// Call this after something else painted over the whole BOTTOM canvas
// (the settings screen, a popup, the "finding games" screen).
// It clears the canvas and puts the tabs and buttons back.
void bottomRedraw(void);

// Call this after useSkin (skin.h): once at startup, after bottomInit and before
// the splash, and every time the player picks another look. It repaints the
// striped background, the panels and the selection bar in the new colors right
// away. Everything on the BOTTOM canvas (tabs, buttons, messages) and the list
// rows get repainted by the next bottomDraw calls (the rows one per frame), or
// by bottomRedraw. So only call it while the screen is hidden: both screens
// white, or the settings screen covering this one.
void bottomSkinChanged(void);

// The boot splash (main.cpp runs it; docs/feel.md, "4. Boot splash").
// Keep calling bottomStep and bottomDraw every frame while it runs, as usual.

// Starts the splash: the bottom screen shows only the striped background, a row
// of 7 loading dots (all off) and the words "STARTING UP". The tabs, the list
// and the buttons are hidden. Call it once, after bottomInit.
void bottomSplashStart(void);
// Says how many of the 7 loading dots are lit, counted from the left.
void bottomSplashDots(int litCount);
// The hand off to the menu: the dots and the words fade out over 8 frames, then
// the tabs, the list and the buttons fade in over 18 frames.
void bottomSplashEnd(void);
