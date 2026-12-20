// Zach Jake Menu - the two looks ("skins") and their colors. See skin.h.
#include "skin.h"
#include "gfx.h"

static const Skin SKINS[SKIN_COUNT] = {
	{
		"Night Park",
		col(255, 201, 74),    // accent            #ffc94a
		col(42, 21, 0),       // onAccent          #2a1500
		col(42, 31, 79),      // panel             #2a1f4f
		col(255, 246, 224),   // text              #fff6e0
		col(179, 166, 217),   // dimText           #b3a6d9
		col(43, 26, 85),      // backgroundTop     #2b1a55
		col(16, 10, 36),      // backgroundBottom  #100a24
		col(20, 14, 43),      // iconBack          #140e2b
		col(74, 58, 143),     // dimFrame          #4a3a8f
		col(72, 58, 124),     // dotOff            #483a7c
		col(7, 6, 26),        // veil              #07061a
	},
	{
		"Big Picture",
		col(92, 200, 255),    // accent            #5cc8ff
		col(3, 23, 38),       // onAccent          #031726
		col(28, 51, 80),      // panel             #1c3350
		col(238, 247, 255),   // text              #eef7ff
		col(143, 169, 196),   // dimText           #8fa9c4
		col(18, 48, 77),      // backgroundTop     #12304d
		col(6, 13, 24),       // backgroundBottom  #060d18
		col(10, 22, 38),      // iconBack          #0a1626
		col(40, 80, 110),     // dimFrame          #28506e
		col(44, 78, 114),     // dotOff            #2c4e72
		col(4, 10, 22),       // veil              #040a16
	},
};

static int currentSkin = NIGHT_PARK;

const Skin& skin(void) {
	return SKINS[currentSkin];
}

int skinNumber(void) {
	return currentSkin;
}

void useSkin(int number) {
	// a number from a damaged settings file falls back to the default
	if (number < 0 || number >= SKIN_COUNT) {
		number = NIGHT_PARK;
	}
	currentSkin = number;
}
