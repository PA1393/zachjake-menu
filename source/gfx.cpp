// Zach Jake Menu - screen setup and 2D drawing.
#include "gfx.h"
#include <string.h>
#include "font_data.h"

// Each canvas is a block of 16-bit pixels in normal memory.
struct CanvasInfo {
	u16* pixels;
	int width;
	int height;
};

static u16 topPixels[SCREEN_W * SCREEN_H] ALIGN(32);
static u16 bottomPixels[SCREEN_W * SCREEN_H] ALIGN(32);
static u16 iconPixels[ICON_SIZE * ICON_SIZE] ALIGN(32);
static u16 rowPixels[ROW_CANVAS_WIDTH * ROW_CANVAS_HEIGHT] ALIGN(32);

static const CanvasInfo canvases[4] = {
	{topPixels, SCREEN_W, SCREEN_H},
	{bottomPixels, SCREEN_W, SCREEN_H},
	{iconPixels, ICON_SIZE, ICON_SIZE},
	{rowPixels, ROW_CANVAS_WIDTH, ROW_CANVAS_HEIGHT},
};

// The color smooth text edges are mixed toward on see-through pixels, one per canvas.
static u16 textBackdrops[4] = {TEXT_BACKDROP, TEXT_BACKDROP, TEXT_BACKDROP, TEXT_BACKDROP};

// Where the TOP and BOTTOM canvases get copied to (video memory).
static u16* screenMemory[2];

// Video memory plan:
//   bank A  top screen text layer (16-bit picture)
//   bank B  3D textures (game icons, glow)
//   bank C  bottom screen layers, 128 KB:
//             0 KB    map of the striped layer (4 KB, see bottom.cpp)
//            16 KB    tiles of the striped layer (9 KB, see bottom.cpp)
//            32 KB    the BOTTOM canvas picture: 192 rows of 512 bytes fill the
//                     last 96 KB exactly. (The layer is set up as 256x256, but
//                     rows 192 and below are never shown or written.)
//   bank D  bottom screen sprites (see bottom.cpp)
//   bank F  colors for 3D textures that use a palette
void gfxInit(void) {
	// Top screen: layer 0 is the 3D scene, layer 3 is the text drawn over it.
	videoSetMode(MODE_5_3D);
	vramSetBankA(VRAM_A_MAIN_BG);
	int textLayer = bgInit(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
	bgSetPriority(textLayer, 0);  // 0 = in front
	bgSetPriority(0, 1);          // the 3D scene sits behind the text
	screenMemory[TOP] = bgGetGfxPtr(textLayer);
	// The 2D chip can mix a whole layer with the layer behind it. Tell it which
	// two: the text layer (3) in front, the 3D scene (0) behind. The text starts
	// out solid. setTopTextSolid changes how solid it is.
	REG_BLDCNT = BLEND_ALPHA | BLEND_SRC_BG3 | BLEND_DST_BG0;
	setTopTextSolid(16);
	vramSetBankB(VRAM_B_TEXTURE);
	vramSetBankF(VRAM_F_TEX_PALETTE);

	// Bottom screen: layer 3 is a 16-bit picture, in front of everything else.
	// For picture layers the 4th number counts in steps of 16 KB, so 2 puts the
	// picture 32 KB into bank C. That keeps the first 32 KB free for bottom.cpp's
	// striped layer, whose map has to sit in the first 62 KB.
	videoSetModeSub(MODE_5_2D);
	vramSetBankC(VRAM_C_SUB_BG);
	int bottomLayer = bgInitSub(3, BgType_Bmp16, BgSize_B16_256x256, 2, 0);
	bgSetPriority(bottomLayer, 0);  // 0 = in front
	screenMemory[BOTTOM] = bgGetGfxPtr(bottomLayer);

	lcdMainOnTop();
	memset(topPixels, 0, sizeof(topPixels));
	memset(bottomPixels, 0, sizeof(bottomPixels));
	gfxFlush();
}

u16* gfxBuffer(Canvas c) { return canvases[c].pixels; }

void gfxFlushRows(Canvas c, int firstRow, int rowCount) {
	u16* from = canvases[c].pixels + firstRow * SCREEN_W;
	u16* to = screenMemory[c] + firstRow * SCREEN_W;
	int bytes = rowCount * SCREEN_W * 2;
	DC_FlushRange(from, bytes);
	dmaCopyWords(3, from, to, bytes);
}

void gfxFlush(void) {
	gfxFlushRows(TOP, 0, SCREEN_H);
	gfxFlushRows(BOTTOM, 0, SCREEN_H);
}

// Cuts a rectangle down to the part that is inside the canvas.
// Returns false if nothing is left.
static inline bool clip(Canvas c, int& x, int& y, int& w, int& h) {
	if (x < 0) { w += x; x = 0; }
	if (y < 0) { h += y; y = 0; }
	if (x + w > canvases[c].width) w = canvases[c].width - x;
	if (y + h > canvases[c].height) h = canvases[c].height - y;
	return w > 0 && h > 0;
}

void fillRect(Canvas s, int x, int y, int w, int h, u16 color) {
	if (!clip(s, x, y, w, h)) return;
	u16* b = canvases[s].pixels;
	int stride = canvases[s].width;
	for (int j = 0; j < h; j++) {
		u16* row = b + (y + j) * stride + x;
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

void blendRect(Canvas s, int x, int y, int w, int h, u16 color, int alpha) {
	if (!clip(s, x, y, w, h)) return;
	u16* b = canvases[s].pixels;
	int stride = canvases[s].width;
	for (int j = 0; j < h; j++) {
		u16* row = b + (y + j) * stride + x;
		for (int i = 0; i < w; i++) row[i] = mixColor(row[i], color, alpha);
	}
}

void fillRoundRect(Canvas s, int x, int y, int w, int h, int r, u16 color) {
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
void gradientV(Canvas s, int x, int y, int w, int h, u16 top, u16 bottom) {
	static const int bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
	int y0 = y, h0 = h;
	if (!clip(s, x, y, w, h)) return;
	int tc[3] = {top & 31, (top >> 5) & 31, (top >> 10) & 31};
	int bc[3] = {bottom & 31, (bottom >> 5) & 31, (bottom >> 10) & 31};
	u16* b = canvases[s].pixels;
	int stride = canvases[s].width;
	for (int j = 0; j < h; j++) {
		int py = y + j;
		int t = h0 > 1 ? ((py - y0) * 256) / (h0 - 1) : 0;
		int v[3];  // channel value in 1/16 steps
		for (int c = 0; c < 3; c++) v[c] = tc[c] * 16 + ((bc[c] - tc[c]) * 16 * t) / 256;
		u16* row = b + py * stride;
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

void setTextBackdrop(Canvas c, u16 color) { textBackdrops[c] = color; }

static int charWidth(char c, FontSize f) {
	if (c < 32 || c > 126) c = '?';
	return fonts[f].w[c - 32];
}

int textWidth(const char* str, FontSize f) {
	int w = 0;
	for (; *str; str++) w += charWidth(*str, f);
	return w;
}

static int drawChar(Canvas s, int x, int y, char c, FontSize f, u16 color) {
	if (c < 32 || c > 126) c = '?';
	const FontInfo& fi = fonts[f];
	int idx = c - 32;
	int w = fi.w[idx];
	int glyphStride = (w + 3) / 4;  // bytes per row of this letter (4 pixels per byte)
	const unsigned char* p = fi.px + fi.off[idx];
	u16* b = canvases[s].pixels;
	int canvasWidth = canvases[s].width;
	int canvasHeight = canvases[s].height;
	static const int alpha[4] = {0, 96, 180, 256};
	for (int j = 0; j < fi.height; j++) {
		int py = y + j;
		if (py < 0 || py >= canvasHeight) continue;
		for (int i = 0; i < w; i++) {
			int v = (p[j * glyphStride + i / 4] >> ((i & 3) * 2)) & 3;
			if (!v) continue;
			int px = x + i;
			if (px < 0 || px >= canvasWidth) continue;
			u16& dst = b[py * canvasWidth + px];
			// A see-through pixel has no color of its own to mix with,
			// so mix with the color that will show behind it (see setTextBackdrop).
			u16 under = dst;
			if (!(under & BIT(15))) under = textBackdrops[s];
			dst = mixColor(under, color, alpha[v]);
		}
	}
	return w;
}

int drawText(Canvas s, int x, int y, const char* str, FontSize f, u16 color, int maxW) {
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

void drawTextCentered(Canvas s, int cx, int y, const char* str, FontSize f, u16 color) {
	drawText(s, cx - textWidth(str, f) / 2, y, str, f, color);
}

// ---------- small pictures ----------

// The star that marks a favorite game. 9x9 pixels, top-left corner at (x, y).
void drawStar(Canvas s, int x, int y, u16 color) {
	static const char* star[9] = {
		"....#....", "....#....", "...###...", "#########", ".#######.",
		"..#####..", "..##.##..", ".##...##.", ".#.....#.",
	};
	for (int row = 0; row < 9; row++) {
		for (int column = 0; column < 9; column++) {
			if (star[row][column] == '#') {
				fillRect(s, x + column, y + row, 1, 1, color);
			}
		}
	}
}

// ---------- game pictures ----------

// Draws a 32x32 DS banner icon (4-bit tiles + 16 color palette), scaled by 'scale'.
static void drawNdsIcon(Canvas s, int x, int y, const u8* tiles, const u16* pal, int scale) {
	u16* b = canvases[s].pixels;
	int canvasWidth = canvases[s].width;
	int canvasHeight = canvases[s].height;
	for (int py = 0; py < 32; py++) {
		for (int px = 0; px < 32; px++) {
			int tile = (py / 8) * 4 + (px / 8);
			int inTile = (py % 8) * 8 + (px % 8);
			u8 byte = tiles[tile * 32 + inTile / 2];
			int idx = (inTile & 1) ? (byte >> 4) : (byte & 15);
			if (idx == 0) continue;  // color 0 is see-through
			u16 color = pal[idx] | BIT(15);
			for (int sy = 0; sy < scale; sy++) {
				int dy = y + py * scale + sy;
				if (dy < 0 || dy >= canvasHeight) continue;
				for (int sx = 0; sx < scale; sx++) {
					int dx = x + px * scale + sx;
					if (dx < 0 || dx >= canvasWidth) continue;
					b[dy * canvasWidth + dx] = color;
				}
			}
		}
	}
}

// Badge used for games without a DS icon (GBA, SNES, ...)
static void drawBadge(Canvas s, int x, int y, int size, int sys) {
	const SystemInfo& si = systemInfo(sys);
	fillRoundRect(s, x, y, size, size, size / 5, si.color);
	blendRect(s, x + 2, y + size / 2, size - 4, size / 2 - 2, col(0, 0, 0), 50);
	FontSize f = size >= 48 ? BIG : SMALL;
	drawTextCentered(s, x + size / 2, y + (size - fontHeight(f)) / 2, si.tab, f, col(255, 255, 255));
}

void drawGameArt(Canvas s, int x, int y, Game& g, int scale) {
	loadGameInfo(g);
	if (g.hasIcon) drawNdsIcon(s, x, y, g.iconTiles, g.iconPal, scale);
	else drawBadge(s, x, y, 32 * scale, g.system);
}

void setScreenFade(int level) {
	// libnds's setBrightness: screen 3 means both screens.
	setBrightness(3, level);
}

void setTopTextSolid(int level) {
	// Two shares out of 16: how much of the text layer shows, and how much of
	// the 3D scene behind it shows through. Only the text layer's own pixels
	// are mixed. Its see-through pixels show the scene as always.
	int textShare = level;
	int sceneShare = 16 - level;
	REG_BLDALPHA = textShare | (sceneShare << 8);
}
