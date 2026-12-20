// Zach Jake Menu - simple software drawing on both DS screens.
#include "gfx.h"
#include <string.h>
#include "font_data.h"

static u16 backBuf[2][SCREEN_W * SCREEN_H] ALIGN(32);
static u16* vram[2];

void gfxInit(void) {
	// Top screen: main engine, 16-bit bitmap in VRAM A
	videoSetMode(MODE_5_2D);
	vramSetBankA(VRAM_A_MAIN_BG);
	int bgTop = bgInit(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
	vram[TOP] = bgGetGfxPtr(bgTop);

	// Bottom screen: sub engine, 16-bit bitmap in VRAM C
	videoSetModeSub(MODE_5_2D);
	vramSetBankC(VRAM_C_SUB_BG);
	int bgBot = bgInitSub(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
	vram[BOTTOM] = bgGetGfxPtr(bgBot);

	lcdMainOnTop();
	memset(backBuf, 0, sizeof(backBuf));
	gfxFlush();
}

u16* gfxBuffer(Screen s) { return backBuf[s]; }

void gfxFlush(void) {
	DC_FlushRange(backBuf, sizeof(backBuf));
	for (int s = 0; s < 2; s++)
		dmaCopyWords(3, backBuf[s], vram[s], SCREEN_W * SCREEN_H * 2);
}

static inline bool clip(int& x, int& y, int& w, int& h) {
	if (x < 0) { w += x; x = 0; }
	if (y < 0) { h += y; y = 0; }
	if (x + w > SCREEN_W) w = SCREEN_W - x;
	if (y + h > SCREEN_H) h = SCREEN_H - y;
	return w > 0 && h > 0;
}

void fillRect(Screen s, int x, int y, int w, int h, u16 color) {
	if (!clip(x, y, w, h)) return;
	u16* b = backBuf[s];
	for (int j = 0; j < h; j++) {
		u16* row = b + (y + j) * SCREEN_W + x;
		for (int i = 0; i < w; i++) row[i] = color;
	}
}

u16 mixColor(u16 a, u16 b, int t) {
	if (t <= 0) return a | BIT(15);
	if (t >= 256) return b | BIT(15);
	int ar = a & 31, ag = (a >> 5) & 31, ab = (a >> 10) & 31;
	int br = b & 31, bg = (b >> 5) & 31, bb = (b >> 10) & 31;
	int r = ar + (((br - ar) * t) >> 8);
	int g = ag + (((bg - ag) * t) >> 8);
	int bl = ab + (((bb - ab) * t) >> 8);
	return RGB15(r, g, bl) | BIT(15);
}

void blendRect(Screen s, int x, int y, int w, int h, u16 color, int alpha) {
	if (!clip(x, y, w, h)) return;
	u16* b = backBuf[s];
	for (int j = 0; j < h; j++) {
		u16* row = b + (y + j) * SCREEN_W + x;
		for (int i = 0; i < w; i++) row[i] = mixColor(row[i], color, alpha);
	}
}

void fillRoundRect(Screen s, int x, int y, int w, int h, int r, u16 color) {
	if (r * 2 > h) r = h / 2;
	if (r * 2 > w) r = w / 2;
	for (int j = 0; j < h; j++) {
		int inset = 0;
		int dy = -1;
		if (j < r) dy = r - j;
		else if (j >= h - r) dy = j - (h - r - 1);
		if (dy > 0) {
			// find how far in the rounded corner starts on this line
			while (inset < r) {
				int dx = r - inset;
				if (dx * dx + dy * dy <= r * r + r) break;
				inset++;
			}
		}
		fillRect(s, x + inset, y + j, w - inset * 2, 1, color);
	}
}

// Vertical gradient with ordered dithering, so there are no visible stripes
// even though the DS only has 32 shades per colour channel.
void gradientV(Screen s, int x, int y, int w, int h, u16 top, u16 bottom) {
	static const int bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
	int y0 = y, h0 = h;
	if (!clip(x, y, w, h)) return;
	int tc[3] = {top & 31, (top >> 5) & 31, (top >> 10) & 31};
	int bc[3] = {bottom & 31, (bottom >> 5) & 31, (bottom >> 10) & 31};
	u16* b = backBuf[s];
	for (int j = 0; j < h; j++) {
		int py = y + j;
		int t = h0 > 1 ? ((py - y0) * 256) / (h0 - 1) : 0;
		int v[3];  // channel value in 1/16 steps
		for (int c = 0; c < 3; c++) v[c] = tc[c] * 16 + ((bc[c] - tc[c]) * 16 * t) / 256;
		u16* row = b + py * SCREEN_W;
		for (int i = 0; i < w; i++) {
			int px = x + i;
			int th = bayer[py & 3][px & 3];
			int r = (v[0] + th) >> 4, g = (v[1] + th) >> 4, bl = (v[2] + th) >> 4;
			if (r > 31) r = 31;
			if (g > 31) g = 31;
			if (bl > 31) bl = 31;
			row[px] = RGB15(r, g, bl) | BIT(15);
		}
	}
}

// ---------- text ----------

struct FontInfo {
	const unsigned char* w;
	const unsigned short* off;
	const unsigned char* px;
	int height;
};

static const FontInfo fonts[2] = {
	{font_small_w, font_small_off, font_small_px, FONT_SMALL_HEIGHT},
	{font_big_w, font_big_off, font_big_px, FONT_BIG_HEIGHT},
};

int fontHeight(FontSize f) { return fonts[f].height; }

static int charWidth(char c, FontSize f) {
	if (c < 32 || c > 126) c = '?';
	return fonts[f].w[c - 32];
}

int textWidth(const char* str, FontSize f) {
	int w = 0;
	for (; *str; str++) w += charWidth(*str, f);
	return w;
}

static int drawChar(Screen s, int x, int y, char c, FontSize f, u16 color) {
	if (c < 32 || c > 126) c = '?';
	const FontInfo& fi = fonts[f];
	int idx = c - 32;
	int w = fi.w[idx];
	int stride = (w + 3) / 4;
	const unsigned char* p = fi.px + fi.off[idx];
	u16* b = backBuf[s];
	static const int alpha[4] = {0, 96, 180, 256};
	for (int j = 0; j < fi.height; j++) {
		int py = y + j;
		if (py < 0 || py >= SCREEN_H) continue;
		for (int i = 0; i < w; i++) {
			int v = (p[j * stride + i / 4] >> ((i & 3) * 2)) & 3;
			if (!v) continue;
			int px = x + i;
			if (px < 0 || px >= SCREEN_W) continue;
			u16& dst = b[py * SCREEN_W + px];
			dst = mixColor(dst, color, alpha[v]);
		}
	}
	return w;
}

int drawText(Screen s, int x, int y, const char* str, FontSize f, u16 color, int maxW) {
	int full = textWidth(str, f);
	if (maxW <= 0 || full <= maxW) {
		int cx = x;
		for (; *str; str++) cx += drawChar(s, cx, y, *str, f, color);
		return cx - x;
	}
	int dots = textWidth("...", f);
	int cx = x;
	for (; *str; str++) {
		int cw = charWidth(*str, f);
		if (cx - x + cw + dots > maxW) break;
		cx += drawChar(s, cx, y, *str, f, color);
	}
	cx += drawText(s, cx, y, "...", f, color);
	return cx - x;
}

void drawTextCentered(Screen s, int cx, int y, const char* str, FontSize f, u16 color) {
	drawText(s, cx - textWidth(str, f) / 2, y, str, f, color);
}

// ---------- icons ----------

void drawNdsIcon(Screen s, int x, int y, const u8* tiles, const u16* pal, int scale) {
	u16* b = backBuf[s];
	for (int py = 0; py < 32; py++) {
		for (int px = 0; px < 32; px++) {
			int tile = (py / 8) * 4 + (px / 8);
			int inTile = (py % 8) * 8 + (px % 8);
			u8 byte = tiles[tile * 32 + inTile / 2];
			int idx = (inTile & 1) ? (byte >> 4) : (byte & 15);
			if (idx == 0) continue;  // colour 0 is see-through
			u16 c = pal[idx] | BIT(15);
			for (int sy = 0; sy < scale; sy++) {
				int dy = y + py * scale + sy;
				if (dy < 0 || dy >= SCREEN_H) continue;
				for (int sx = 0; sx < scale; sx++) {
					int dx = x + px * scale + sx;
					if (dx < 0 || dx >= SCREEN_W) continue;
					b[dy * SCREEN_W + dx] = c;
				}
			}
		}
	}
}

void setFade(int level) {
	setBrightness(3, -level);
}
