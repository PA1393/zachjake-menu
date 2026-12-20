// Zach Jake Menu - screen setup and 2D drawing.
//
// Top screen:    the 3D scene (see scene.cpp) with a see-through text layer over it.
// Bottom screen: a 2D picture in front of a striped layer and sprites (see bottom.cpp).
//
// All 2D drawing goes into a "canvas" in normal memory first. gfxFlush and
// gfxFlushRows then copy a canvas to its screen.
#pragma once
#include <nds.h>
#include "library.h"

#define SCREEN_W 256
#define SCREEN_H 192
#define ICON_SIZE 32
#define ROW_CANVAS_WIDTH 256
#define ROW_CANVAS_HEIGHT 32

enum Canvas {
	TOP = 0,     // the text layer over the 3D scene on the top screen
	BOTTOM = 1,  // the touch screen
	ICON = 2,    // a 32x32 scratch picture, used to make the 3D icon textures and list icons
	ROW = 3      // a 256x32 scratch picture, used to make the bottom screen's sprites
};

enum FontSize { SMALL = 0, BIG = 1 };

static inline u16 col(int r, int g, int b) {  // 0..255 per channel
	return RGB15(r >> 3, g >> 3, b >> 3) | BIT(15);
}

// The top screen has two strips with text on them: a header bar across the top
// and the title area at the bottom. scene.cpp darkens the 3D picture behind
// them, and main.cpp writes the text.
#define HEADER_HEIGHT 15                              // the header is rows 0 to 14
#define TITLE_AREA_Y 146                              // the title area starts at this row...
#define TITLE_AREA_HEIGHT (SCREEN_H - TITLE_AREA_Y)   // ...and runs to the bottom of the screen

// Pixels with this value are see-through: whatever is behind the canvas shows.
// (The DSi treats a 16-bit pixel as see-through when its top bit is 0.)
#define SEE_THROUGH 0
// The dark color the 3D scene puts behind the text on the top screen.
#define TEXT_BACKDROP col(6, 6, 20)

void gfxInit(void);
void gfxFlush(void);                                    // copy the TOP and BOTTOM canvases to the screens
void gfxFlushRows(Canvas c, int firstRow, int rowCount); // copy only some rows of one canvas
u16* gfxBuffer(Canvas c);

void fillRect(Canvas c, int x, int y, int w, int h, u16 color);
void fillRoundRect(Canvas c, int x, int y, int w, int h, int r, u16 color);
void gradientV(Canvas c, int x, int y, int w, int h, u16 top, u16 bottom);
void blendRect(Canvas c, int x, int y, int w, int h, u16 color, int alpha256);
u16 mixColor(u16 a, u16 b, int alpha256);  // alpha256 = amount of b

int textWidth(const char* str, FontSize f);
// Draws text, cut off with "..." if wider than maxW (0 = no limit). Returns width drawn.
int drawText(Canvas c, int x, int y, const char* str, FontSize f, u16 color, int maxW = 0);
void drawTextCentered(Canvas c, int cx, int y, const char* str, FontSize f, u16 color);
int fontHeight(FontSize f);
// A smooth text edge that lands on a see-through pixel has nothing to mix with,
// so it is mixed toward this color instead: whatever will show behind the
// canvas there. Every canvas starts with TEXT_BACKDROP.
void setTextBackdrop(Canvas c, u16 color);

// Draws the 9x9 star that marks a favorite game, top-left corner at (x, y).
void drawStar(Canvas c, int x, int y, u16 color);

// Draws a game's picture: its real DS icon if it has one, or a colored badge
// with the system's name. 'scale' 1 gives 32x32 pixels, 2 gives 64x64.
void drawGameArt(Canvas c, int x, int y, Game& g, int scale);

// Fades both screens with the master brightness.
void setScreenFade(int level);  // -16 = black, 0 = normal, 16 = white
// Fades the top screen's text layer over the 3D scene behind it.
void setTopTextSolid(int level);  // 0 = invisible, 16 = solid
