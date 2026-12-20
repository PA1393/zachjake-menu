// Zach Jake Menu - simple software drawing on both DS screens.
#pragma once
#include <nds.h>

#define SCREEN_W 256
#define SCREEN_H 192

// Two screens. TOP is the upper screen, BOTTOM is the touch screen.
enum Screen { TOP = 0, BOTTOM = 1 };

enum FontSize { SMALL = 0, BIG = 1 };

static inline u16 col(int r, int g, int b) {  // 0..255 per channel
	return RGB15(r >> 3, g >> 3, b >> 3) | BIT(15);
}

void gfxInit(void);
void gfxFlush(void);          // copy both back buffers to the screens
u16* gfxBuffer(Screen s);

void fillRect(Screen s, int x, int y, int w, int h, u16 color);
void fillRoundRect(Screen s, int x, int y, int w, int h, int r, u16 color);
void gradientV(Screen s, int x, int y, int w, int h, u16 top, u16 bottom);
void blendRect(Screen s, int x, int y, int w, int h, u16 color, int alpha256);
u16 mixColor(u16 a, u16 b, int alpha256);  // alpha256 = amount of b

int textWidth(const char* str, FontSize f);
// Draws text, cut off with "..." if wider than maxW (0 = no limit). Returns width drawn.
int drawText(Screen s, int x, int y, const char* str, FontSize f, u16 color, int maxW = 0);
void drawTextCentered(Screen s, int cx, int y, const char* str, FontSize f, u16 color);
int fontHeight(FontSize f);

// Draws a 32x32 DS banner icon (4bpp tiles + 16 colour palette), scaled by 'scale'.
void drawNdsIcon(Screen s, int x, int y, const u8* tiles, const u16* palette, int scale);

// Fade both screens: level 0 = normal, 16 = black.
void setFade(int level);
