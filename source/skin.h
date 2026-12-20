// Zach Jake Menu - the two looks ("skins") and their colors.
//
// A skin is a set of colors plus its own 3D scenery on the top screen.
// This file only holds the colors that more than one file needs: the text,
// the bottom screen, the settings screen and the popups. The scenery itself
// (sky, wheel, covers) is in scene.cpp.
//
// The colors come from the two entries of LOOKS in prototype/index.html.
#pragma once
#include <nds.h>

enum SkinNumber {
	NIGHT_PARK = 0,    // a Ferris wheel in a park at night (the default)
	BIG_PICTURE = 1,   // a row of covers on a shiny blue floor
	SKIN_COUNT = 2
};

struct Skin {
	const char* name;        // shown in the settings screen
	u16 accent;              // selected things: the tab pill, the selection bar, PLAY
	u16 onAccent;            // text drawn on the accent color
	u16 panel;               // cards, list rows and buttons
	u16 text;                // main text
	u16 dimText;             // faded text
	u16 backgroundTop;       // the bottom screen's background runs from this color...
	u16 backgroundBottom;    // ...down to this one
	u16 iconBack;            // shows where a game icon is see-through
	u16 dimFrame;            // the frame around a game picture that is not selected
	u16 dotOff;              // a loading dot on the splash that is not lit yet
	u16 veil;                // the dark sheet over the top screen during the splash
};

// The skin in use right now.
const Skin& skin(void);
// Which one that is: NIGHT_PARK or BIG_PICTURE.
int skinNumber(void);
// Picks a skin. This only changes what skin() and skinNumber() return. The
// screens pick the new colors up when sceneSkinChanged and bottomSkinChanged
// are called (main.cpp does both).
void useSkin(int number);
