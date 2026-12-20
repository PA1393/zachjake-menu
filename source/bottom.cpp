// Zach Jake Menu - the touch screen (bottom screen): tabs, the game list and three buttons.
//
// Drawing the whole bottom screen pixel by pixel takes longer than one frame,
// so it is built from three hardware layers instead. The DSi's 2D chip stacks
// them on top of each other for free, and moving something is just a matter
// of changing a position.
//
// From back to front:
//
// 1. The striped layer (background layer 0). A tiled layer: the picture is cut
//    into 8x8 pieces called tiles, and a map says which tile goes where. It
//    holds the skin's background gradient with the faint diagonal stripes
//    already painted in. Sliding the layer sideways makes the stripes move.
//
// 2. Sprites. A sprite is a small picture (here 64x32 or 32x32 pixels) that
//    the 2D chip can show anywhere on the screen. The list rows, the selection
//    bar, the dim panels behind the rows and the game icons are all sprites,
//    so scrolling the list only changes their positions. A wide row is shown
//    by four 64x32 sprites side by side, called a "strip" in this file.
//    A window (a rectangle the 2D chip checks every pixel against) hides the
//    sprites outside the list area, so rows scrolling out get cut off cleanly.
//
// 3. The BOTTOM canvas (background layer 3), in front of everything. It is
//    mostly see-through and holds the tabs, the three buttons and the
//    "no games" message. Only the rows of it that change get repainted.
//
// The boot splash uses the same layers. The loading dots and "STARTING UP"
// are painted on the BOTTOM canvas, inside the list area, and the window
// switches the canvas off outside the list area, which hides the tabs and the
// buttons. Everything else keeps getting painted as usual, unseen, so it is
// all ready when the splash hands off. Fading is done by the 2D chip: it can
// mix the whole canvas layer with the striped layer behind it, from fully
// see-through to solid, and the list's sprites are made less solid to match.
//
// The sizes and positions come from drawBottomScreen in prototype/index.html,
// so the two can be compared side by side. The colors come from the skin in
// use (skin.h). Some of them get baked into pictures (the striped layer, the
// sprite pictures, the canvas), so when the skin changes, bottomSkinChanged
// repaints those pictures or marks them to be repainted.
//
// How numbers work in this file (the DSi has no hardware for decimal math):
// - Things that move smoothly (the tab pill, the list scroll, the selection
//   bar) keep their position in 1/16 pixel steps, so they can move by less
//   than a pixel per frame. pixels() turns such a value back into whole pixels.
// - The list scroll and the selection bar move with the shared tween from
//   ease.h. The tab pill still glides (see glide() below).
// - Angles are whole numbers where 32768 means one full turn.
// - Time is counted in frames. There are 60 frames in a second.
#include "bottom.h"
#include <nds.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include "ease.h"
#include "gfx.h"
#include "library.h"
#include "skin.h"

#define FULL_TURN 32768
// The prototype writes its wobbles as sin(time * speed), with speed in radians
// per second. This turns that speed into "angle added per frame".
#define ANGLE_PER_FRAME(speed) ((int)((speed) * FULL_TURN / (2 * 3.14159265) / 60 + 0.5))

// ---------------------------------------------------------------- colors

// All colors come from the skin in use, skin() in skin.h, except white,
// which the selection bar pulses toward in both skins.
static const u16 WHITE = col(255, 255, 255);   // #ffffff

// ---------------------------------------------------------------- sizes and places

// Moving positions are kept in 1/16 pixel steps.
static const int SUBPIXELS = 16;

// The striped background: stripes 20 pixels wide, one every 48 pixels, leaning
// 110 pixels to the right from the bottom of the screen to the top.
static const int STRIPE_WIDTH = 20;
static const int STRIPE_REPEAT = 48;
static const int STRIPE_LEAN = 110;
static const int STRIPE_WHITE_PERCENT = 6;    // how much white is mixed in to make a stripe
static const int STRIPE_FRAMES_PER_PIXEL = 5; // the stripes slide 1 pixel every 5 frames (12 per second)
// The pattern repeats every 48 pixels = 6 tiles across, so only 6 tiles per
// row of tiles are needed: 24 rows of 6 tiles covers the whole screen.
static const int STRIPE_TILES_ACROSS = STRIPE_REPEAT / 8;
static const int STRIPE_TILE_ROWS = SCREEN_H / 8;
// Where the striped layer lives in video memory bank C (see the plan in gfx.cpp).
// The map base counts in steps of 2 KB, the tile base in steps of 16 KB.
static const int STRIPE_MAP_BASE = 0;    // 0 KB
static const int STRIPE_TILE_BASE = 1;   // 16 KB

// Tabs
static const int MAX_TABS = 16;
static const int TAB_STRIP_HEIGHT = 24;  // the tabs live in rows 0 to 23
static const int TAB_FIRST_X = 5;
static const int TAB_GAP = 3;            // space between two tabs
static const int TAB_PADDING = 12;       // a tab is this much wider than its name
static const int TAB_LABEL_INSET = 6;    // the name starts this far in from the tab's left edge
static const int TAB_LABEL_Y = 6;
static const int PILL_Y = 5;
static const int PILL_HEIGHT = 15;
static const int PILL_RADIUS = 7;

// The list
static const int LIST_TOP = 27;
static const int ROW_HEIGHT = 30;
static const int LIST_ROWS = 4;                          // rows that fit at once
static const int LIST_HEIGHT = ROW_HEIGHT * LIST_ROWS;   // 120, so the list ends above row 147

// A strip is a 256x32 picture shown by four 64x32 sprites side by side.
static const int STRIP_PIECES = 4;
static const int PIECE_WIDTH = ROW_CANVAS_WIDTH / STRIP_PIECES;

// Inside a strip (positions relative to the strip's top-left corner):
static const int PANEL_X = 5;            // the rounded panel behind a row, and the selection bar
static const int PANEL_Y = 1;
static const int PANEL_WIDTH = 246;
static const int PANEL_HEIGHT = 28;
static const int PANEL_RADIUS = 6;
static const int ROW_TITLE_X = 40;
static const int ROW_TITLE_Y = 2;
static const int ROW_TITLE_MAX_WIDTH = 190;   // longer titles are cut off with "..."
static const int ROW_SYSTEM_Y = 14;
static const int ROW_STAR_X = 236;
static const int ROW_STAR_Y = 11;

// The game icon in each row: 24x24 pixels, shrunk from the 32x32 picture.
static const int ROW_ICON_X = 9;
static const int ROW_ICON_Y = 3;
static const int ROW_ICON_SIZE = 24;
static const int ICON_HOP_PIXELS = 2;    // the selected icon hops up to 2 pixels

// How solid a sprite is, from 1 (barely) to 15 (solid). 8 is 9/16 solid:
// close to the prototype's 55 percent, so the stripes show through the panels.
static const int PANEL_ALPHA = 8;
static const int SOLID_ALPHA = 15;
// Sprites have a layer order too (0 = front, 3 = back). The BOTTOM canvas is
// at 0 and the striped layer at 3, so 1 puts the sprites between them.
static const int SPRITE_PRIORITY = 1;

// The "nothing here" message
static const int EMPTY_MESSAGE_Y = 77;

// The three buttons along the bottom
static const int BUTTON_Y = 154;
static const int BUTTON_HEIGHT = 30;
static const int BUTTON_RADIUS = 8;
static const int BUTTON_LABEL_Y = 162;
static const int BUTTON_SQUISH = 3;      // a pressed button shrinks by up to 3 pixels on every side
static const int BUTTON_COUNT = 3;

struct Button {
	const char* label;
	int x;
	int width;
	Tap tap;          // what tapping it means
	bool isAccent;    // drawn in the accent color, like PLAY
};
static const Button BUTTONS[BUTTON_COUNT] = {
	{"FAVE", 6, 72, TAP_FAVE, false},
	{"LOOK", 84, 72, TAP_LOOK, false},
	{"PLAY", 162, 88, TAP_PLAY, true},
};

// Each frame the tab pill closes this share of the distance left, out of 256.
static const int PILL_GLIDE = 77;          // 30 percent
// The selection bar slides to a new row in 7 frames, fast at first and slowing
// to a stop (docs/feel.md says 6 to 8). The list scroll uses the same 7 frames.
static const int HIGHLIGHT_FRAMES = 7;
// A pressed button goes from 256 (fully pressed) back to 0, 20 per frame (8 percent).
static const int BUTTON_PRESS_FULL = 256;
static const int BUTTON_PRESS_DROP = 20;

// The boot splash: a row of 7 loading dots, 7x7 pixels each, one every 13
// pixels, with "STARTING UP" under them (the prototype's numbers).
static const int SPLASH_DOT_COUNT = 7;
static const int SPLASH_DOT_SIZE = 7;
static const int SPLASH_FIRST_DOT_X = 86;
static const int SPLASH_DOT_SPACING = 13;
static const int SPLASH_DOT_Y = 92;
static const int SPLASH_WORDS_Y = 105;   // the top of the words
// At the hand off the dots and words fade out in 8 frames, then the menu fades in over 18.
static const int SPLASH_FADE_OUT_FRAMES = 8;
static const int MENU_FADE_IN_FRAMES = 18;
// How solid the canvas layer is, as a tween value: 4096 = solid, 0 = invisible.
static const int FULLY_SOLID = 4096;

// The selection bar is the accent color mixed with white, pulsing:
// 18 percent white on average, give or take 12 (46 and 31 out of 256).
static const int BAR_WHITE_AVERAGE = 46;
static const int BAR_WHITE_SWING = 31;
static const int BAR_PULSE_SPEED = ANGLE_PER_FRAME(4);
static const int ICON_HOP_SPEED = ANGLE_PER_FRAME(5);

// At most 5 rows can be in the list area at once (4 whole ones, or parts of 5
// while scrolling). Each of the 5 "row slots" holds the pictures for one row,
// and row number 'r' always uses slot r % 5.
static const int ROW_SLOTS = 5;
// Painting a slot is slow (it can mean reading a game's icon from the SD card),
// so only one slot is painted per frame. A slot that is still waiting keeps
// its old pictures or stays hidden for a frame or two, which nobody can see.

// Sprite numbers. The 2D chip has 128 sprites per screen. When sprites
// overlap, the one with the lower number is in front.
static const int FIRST_ICON_SPRITE = 0;                                          // 5 icons
static const int FIRST_ROW_SPRITE = FIRST_ICON_SPRITE + ROW_SLOTS;               // 5 strips of 4
static const int FIRST_BAR_SPRITE = FIRST_ROW_SPRITE + ROW_SLOTS * STRIP_PIECES; // 1 strip of 4
static const int FIRST_PANEL_SPRITE = FIRST_BAR_SPRITE + STRIP_PIECES;           // 5 strips of 4
static const int SPRITES_USED = FIRST_PANEL_SPRITE + ROW_SLOTS * STRIP_PIECES;   // 49

// ---------------------------------------------------------------- state

// Frames since the menu started. The pulses and hops are worked out from this.
static u32 clockFrames = 0;
// The striped layer's number, from bgInitSub. Repainting it needs this.
static int stripedLayer = 0;
// How far the stripes have slid to the right, 0 to 47 pixels.
static int stripeShift = 0;

struct TabBox {
	int x;
	int width;
};
static int tabCount = 0;
static char tabNames[MAX_TABS][16];
static TabBox tabBoxes[MAX_TABS];

// Moving positions, in 1/16 pixels. The first bottomStep (once there are tabs)
// puts them straight where they belong.
static bool firstStep = true;
static int pillX = 0;
static int pillWidth = 0;
static int tabScroll = 0;      // how far the tabs are slid to the left
// These two are tweens (see ease.h); tweenValue gives where they are right now.
// Like every global, they start out as all zeros: parked at 0.
static Tween listScroll;       // how far the list is scrolled down
static Tween barPosition;      // the selection bar's top, measured from the top of the whole list

// How pressed each button is: 256 = just pressed, 0 = not pressed.
static int buttonPress[BUTTON_COUNT] = {0, 0, 0};

// How many games the current list has, remembered for bottomTap.
static int listCount = 0;

// What is on the BOTTOM canvas right now, so it is repainted only when it changes.
static bool tabStripNeedsPaint = true;
static int paintedPillX = -1;
static int paintedPillWidth = -1;
static int paintedTabScroll = -1;
static int paintedCurrentTab = 0;
static int paintedSquish[BUTTON_COUNT] = {-1, -1, -1};
static bool emptyMessageShown = false;
static bool emptyMessageNeedsPaint = false;   // set when the skin changes while the message shows

// A strip's four sprite pictures, in sprite video memory.
struct Strip {
	u16* pieces[STRIP_PIECES];
};
static Strip panelStrip;
static Strip barStrip;
static u16 paintedBarColor = 0;

// One row slot: the pictures for one row of the list, and what they show.
struct RowSlot {
	Strip text;           // title, system name and star
	u16* icon;            // a 32x32 sprite picture; the icon fills its top-left 24x24
	int row;              // which row of the list this slot was painted for (-1 = none)
	int gameNumber;       // which game it shows (-1 = none)
	bool selected;        // painted with the colors for the selected row
	bool favorite;        // painted with a star
};
static RowSlot rowSlots[ROW_SLOTS];

// Where the boot splash is.
enum SplashPhase {
	NO_SPLASH,           // the menu shows as normal (also when coming back from a game)
	SPLASH_SHOWING,      // only the dots and the words show
	SPLASH_FADING_OUT    // the dots and the words are fading out, the menu comes next
};
static SplashPhase splashPhase = NO_SPLASH;
static int litDots = 0;            // how many loading dots should be lit
static int paintedLitDots = 0;     // how many are lit on the canvas right now
static bool splashNeedsPaint = false;   // set when the skin changes during the splash
// How solid the canvas layer is, from 0 (invisible) to FULLY_SOLID. The list's
// sprites follow it too once the splash is over. bottomInit parks it at
// FULLY_SOLID, so without a splash everything is simply solid.
static Tween canvasSolidness;

// ---------------------------------------------------------------- small helpers

// A gliding value turned back into whole pixels, rounded to the nearest one.
static int pixels(int subpixelValue) {
	return (subpixelValue + SUBPIXELS / 2) / SUBPIXELS;
}

// Moves 'value' closer to 'target' by 'share' 256ths of the distance left.
// When it is nearly there the step rounds down to nothing, so finish the move.
static int glide(int value, int target, int share) {
	int step = (target - value) * share / 256;
	if (step == 0) {
		return target;
	}
	return value + step;
}

// sin(time * speed) from the prototype, as a number from -4096 to 4096.
static int wave(int anglePerFrame) {
	return sinLerp((s16)(clockFrames * anglePerFrame));
}

// The background gradient's color at one row of the screen. Text drawn on the
// see-through BOTTOM canvas uses it for its smooth edges.
static u16 backgroundColorAt(int row) {
	return mixColor(skin().backgroundTop, skin().backgroundBottom, row * 256 / (SCREEN_H - 1));
}

// Where a row of the list sits on the screen.
static int rowTop(int row, int scrollPixels) {
	return LIST_TOP + row * ROW_HEIGHT - scrollPixels;
}

// True if any part of a row is inside the list area.
static bool rowIsInList(int row, int scrollPixels) {
	int top = rowTop(row, scrollPixels);
	return top + ROW_HEIGHT > LIST_TOP && top < LIST_TOP + LIST_HEIGHT;
}

// ---------------------------------------------------------------- the striped layer

// The color of one pixel of the striped background, worked out the same way
// gradientV in gfx.cpp does it: each color channel in 1/16 steps, then a
// small pattern of offsets (dithering) so the 32 shades per channel blend
// smoothly instead of showing bands.
static u16 stripeColorAt(int x, int y) {
	static const int dither[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
	u16 topColor = skin().backgroundTop;
	u16 bottomColor = skin().backgroundBottom;
	int topChannels[3] = {topColor & 31, (topColor >> 5) & 31, (topColor >> 10) & 31};
	int bottomChannels[3] = {bottomColor & 31, (bottomColor >> 5) & 31, (bottomColor >> 10) & 31};

	// Is this pixel inside a stripe? A stripe's left edge leans to the right
	// by 'lean' pixels at this row. Adding 3 repeats (144 pixels, more than
	// the 110 pixel lean) keeps the number positive before taking the remainder.
	int lean = STRIPE_LEAN * (SCREEN_H - y) / SCREEN_H;
	int placeInRepeat = (x - lean + STRIPE_REPEAT * 3) % STRIPE_REPEAT;
	bool inStripe = placeInRepeat < STRIPE_WIDTH;

	int gradientShare = y * 256 / (SCREEN_H - 1);   // 0 at the top row, 256 at the bottom row
	int finalChannels[3];
	for (int channel = 0; channel < 3; channel++) {
		// the gradient's value for this channel, in 1/16 steps
		int value = topChannels[channel] * 16 + ((bottomChannels[channel] - topChannels[channel]) * 16 * gradientShare) / 256;
		// stripes mix in 6 percent white (white is 31 * 16 in 1/16 steps)
		if (inStripe) {
			value = value + (31 * 16 - value) * STRIPE_WHITE_PERCENT / 100;
		}
		// dither, then drop the 1/16 steps
		int shade = (value + dither[y & 3][x & 3]) >> 4;
		if (shade > 31) {
			shade = 31;
		}
		finalChannels[channel] = shade;
	}
	return RGB15(finalChannels[0], finalChannels[1], finalChannels[2]) | BIT(15);
}

// Sets up the striped layer, behind everything (priority 3), and fills in its
// map. The map does not depend on the colors, so this is done only once.
static void setUpStripedLayer(void) {
	stripedLayer = bgInitSub(0, BgType_Text8bpp, BgSize_T_512x256, STRIPE_MAP_BASE, STRIPE_TILE_BASE);
	bgSetPriority(stripedLayer, 3);

	// The map. The layer is 512 pixels (64 tiles) wide so it can slide up to
	// 47 pixels without running out. The 2D chip stores a 512 wide map as two
	// 32x32 blocks side by side: the left half, then the right half.
	// Map rows 24 to 31 are below the screen and never shown, so they are left alone.
	u16* map = bgGetMapPtr(stripedLayer);
	for (int row = 0; row < STRIPE_TILE_ROWS; row++) {
		for (int column = 0; column < 64; column++) {
			int block = column / 32;
			int place = block * 32 * 32 + row * 32 + column % 32;
			map[place] = row * STRIPE_TILES_ACROSS + column % STRIPE_TILES_ACROSS;
		}
	}
}

// Paints the striped layer's tiles and colors in the skin's background colors.
// Safe to call again: it only rewrites the tiles and the palette.
// A tiled layer with 256 colors stores each pixel as a color number (one
// byte), and the 256 colors themselves are kept in the layer's palette.
static void paintStripedLayer(void) {
	static u8 tilePixels[STRIPE_TILE_ROWS * STRIPE_TILES_ACROSS * 64];
	static u16 colors[256];
	// Color number 0 means "see-through" in a tiled layer, so start at 1.
	int colorCount = 1;

	// Step 1: paint every tile, collecting the colors used along the way.
	// The background has only about 30 different colors, far below 256.
	for (int tileRow = 0; tileRow < STRIPE_TILE_ROWS; tileRow++) {
		for (int tileColumn = 0; tileColumn < STRIPE_TILES_ACROSS; tileColumn++) {
			int tileNumber = tileRow * STRIPE_TILES_ACROSS + tileColumn;
			for (int yInTile = 0; yInTile < 8; yInTile++) {
				for (int xInTile = 0; xInTile < 8; xInTile++) {
					u16 color = stripeColorAt(tileColumn * 8 + xInTile, tileRow * 8 + yInTile);
					// find the color's number, or give it a new one
					int colorNumber = 1;
					while (colorNumber < colorCount && colors[colorNumber] != color) {
						colorNumber++;
					}
					if (colorNumber == colorCount) {
						colors[colorNumber] = color;
						colorCount++;
					}
					tilePixels[tileNumber * 64 + yInTile * 8 + xInTile] = colorNumber;
				}
			}
		}
	}

	// Step 2: copy the tiles and colors into video memory.
	// (Video memory cannot be written one byte at a time, so the tiles were
	// built in normal memory first and are copied over in one go.)
	DC_FlushRange(tilePixels, sizeof(tilePixels));
	dmaCopy(tilePixels, bgGetGfxPtr(stripedLayer), sizeof(tilePixels));
	for (int colorNumber = 1; colorNumber < colorCount; colorNumber++) {
		BG_PALETTE_SUB[colorNumber] = colors[colorNumber];
	}
}

// ---------------------------------------------------------------- sprite pictures

// Reserves sprite video memory for the four pieces of a strip.
static void reserveStrip(Strip& strip) {
	for (int piece = 0; piece < STRIP_PIECES; piece++) {
		strip.pieces[piece] = oamAllocateGfx(&oamSub, SpriteSize_64x32, SpriteColorFormat_Bmp);
	}
}

// Copies the ROW canvas into a strip's four sprite pictures, 64 pixels
// across each. A 16-bit sprite picture is simply its pixels row by row, in the
// same format as the canvases.
static void copyRowCanvasToStrip(const Strip& strip) {
	u16* canvas = gfxBuffer(ROW);
	DC_FlushRange(canvas, ROW_CANVAS_WIDTH * ROW_CANVAS_HEIGHT * 2);
	for (int piece = 0; piece < STRIP_PIECES; piece++) {
		for (int line = 0; line < ROW_CANVAS_HEIGHT; line++) {
			u16* from = canvas + line * ROW_CANVAS_WIDTH + piece * PIECE_WIDTH;
			u16* to = strip.pieces[piece] + line * PIECE_WIDTH;
			dmaCopyWords(3, from, to, PIECE_WIDTH * 2);
		}
	}
}

// The rounded rectangle behind a row (or the selection bar), alone on a strip.
static void paintPanelStrip(const Strip& strip, u16 color) {
	fillRect(ROW, 0, 0, ROW_CANVAS_WIDTH, ROW_CANVAS_HEIGHT, SEE_THROUGH);
	fillRoundRect(ROW, PANEL_X, PANEL_Y, PANEL_WIDTH, PANEL_HEIGHT, PANEL_RADIUS, color);
	copyRowCanvasToStrip(strip);
}

// The text of one row: the title in capitals, the system's short name under
// it, and a star for a favorite. The rest of the strip stays see-through.
static void paintRowText(const Strip& strip, Game& game, bool selected) {
	loadGameInfo(game);

	// the selected row sits on the accent-colored bar, the others on a dim panel
	u16 titleColor = skin().text;
	u16 systemColor = systemInfo(game.system).color;
	u16 starColor = skin().accent;
	u16 behindText = skin().panel;
	if (selected) {
		titleColor = skin().onAccent;
		systemColor = skin().onAccent;
		starColor = skin().onAccent;
		behindText = skin().accent;
	}

	std::string title = game.title;
	for (size_t i = 0; i < title.size(); i++) {
		title[i] = toupper((unsigned char)title[i]);
	}

	fillRect(ROW, 0, 0, ROW_CANVAS_WIDTH, ROW_CANVAS_HEIGHT, SEE_THROUGH);
	setTextBackdrop(ROW, behindText);
	drawText(ROW, ROW_TITLE_X, ROW_TITLE_Y, title.c_str(), SMALL, titleColor, ROW_TITLE_MAX_WIDTH);
	drawText(ROW, ROW_TITLE_X, ROW_SYSTEM_Y, systemInfo(game.system).tab, SMALL, systemColor);
	if (game.favorite) {
		drawStar(ROW, ROW_STAR_X, ROW_STAR_Y, starColor);
	}
	copyRowCanvasToStrip(strip);
}

// A game's icon, shrunk from 32x32 to 24x24 pixels into the top-left corner
// of a 32x32 sprite picture. The rest of the picture is see-through.
static void paintRowIcon(u16* picture, Game& game) {
	// Step 1: paint the full-size icon on the ICON canvas, over a dark square,
	// the same way the top screen does it.
	fillRect(ICON, 0, 0, ICON_SIZE, ICON_SIZE, skin().iconBack);
	drawGameArt(ICON, 0, 0, game, 1);
	u16* art = gfxBuffer(ICON);

	// Step 2: shrink it. Each pixel of the small icon takes the color of the
	// nearest pixel of the big one (big = small * 4 / 3), so edges stay sharp.
	for (int y = 0; y < ICON_SIZE; y++) {
		for (int x = 0; x < ICON_SIZE; x++) {
			u16 color = SEE_THROUGH;
			if (x < ROW_ICON_SIZE && y < ROW_ICON_SIZE) {
				color = art[(y * 4 / 3) * ICON_SIZE + x * 4 / 3];
			}
			picture[y * ICON_SIZE + x] = color;
		}
	}
}

// ---------------------------------------------------------------- setup

void bottomInit(void) {
	// Step 1: the striped layer, behind everything, in the skin in use.
	setUpStripedLayer();
	paintStripedLayer();

	// Step 2: sprites. Bank D becomes the bottom screen's sprite memory, and
	// the sprites use 16-bit pictures stored one after another ("1D").
	vramSetBankD(VRAM_D_SUB_SPRITE);
	oamInit(&oamSub, SpriteMapping_Bmp_1D_128, false);
	// 7 strips of 4 pictures (4 KB each) and 5 icons (2 KB each): 122 of the 128 KB.
	reserveStrip(panelStrip);
	reserveStrip(barStrip);
	for (int slot = 0; slot < ROW_SLOTS; slot++) {
		reserveStrip(rowSlots[slot].text);
		rowSlots[slot].icon = oamAllocateGfx(&oamSub, SpriteSize_32x32, SpriteColorFormat_Bmp);
		rowSlots[slot].row = -1;
		rowSlots[slot].gameNumber = -1;
	}
	paintPanelStrip(panelStrip, skin().panel);
	oamClear(&oamSub, 0, 0);   // hide all sprites
	oamUpdate(&oamSub);

	// Step 3: window 0 covers the list area. Each window has a set of switches
	// saying which layers show inside it: bits 0 to 3 are background layers
	// 0 to 3, bit 4 is the sprites, and bit 5 lets things that are not fully
	// solid blend with what is behind them. Outside the window only layers 0
	// and 3 show, and blending is on there too, so the tabs and the buttons
	// can fade. (The boot splash switches layer 3 off outside the window for a while.)
	// The window's right and bottom edges are the first column and row NOT
	// covered. Its right edge can only go up to 255, so the last column of the
	// screen is left out (nothing is drawn there anyway).
	SUB_WIN0_X0 = 0;
	SUB_WIN0_X1 = 255;
	SUB_WIN0_Y0 = LIST_TOP;
	SUB_WIN0_Y1 = LIST_TOP + LIST_HEIGHT;
	SUB_WIN_IN = BIT(0) | BIT(3) | BIT(4) | BIT(5);
	SUB_WIN_OUT = BIT(0) | BIT(3) | BIT(5);
	windowEnableSub(WINDOW_0);

	// Step 4: blending. Two things can mix with the striped layer behind them:
	// - Sprites that are not fully solid. A 16-bit sprite's own "alpha" number
	//   says how solid it is.
	// - The whole canvas layer (layer 3). How solid it is comes from the
	//   REG_BLDALPHA_SUB register, which bottomDraw sets every frame. It is
	//   fully solid except while the boot splash fades.
	// The canvas only mixes where the layer right behind it is the striped
	// layer, so over a sprite it stays as it is.
	REG_BLDCNT_SUB = BLEND_ALPHA | BLEND_SRC_BG3 | BLEND_DST_BG0;
	tweenSet(canvasSolidness, FULLY_SOLID);
	// Start the register out on "all canvas (16 of 16), no striped layer", for
	// anything that shows on the canvas before the first bottomDraw (the "No SD
	// card" message). Left at zero, the canvas would come out black.
	REG_BLDALPHA_SUB = 16;
}

void bottomSetTabs(const std::vector<std::string>& names) {
	tabCount = names.size();
	if (tabCount > MAX_TABS) {
		tabCount = MAX_TABS;
	}
	// Each tab is as wide as its name plus 12 pixels, with 3 pixels between tabs.
	int x = TAB_FIRST_X;
	for (int tab = 0; tab < tabCount; tab++) {
		snprintf(tabNames[tab], sizeof(tabNames[tab]), "%s", names[tab].c_str());
		tabBoxes[tab].x = x;
		tabBoxes[tab].width = textWidth(tabNames[tab], SMALL) + TAB_PADDING;
		x = x + tabBoxes[tab].width + TAB_GAP;
	}
	tabStripNeedsPaint = true;
}

// ---------------------------------------------------------------- animation

void bottomStep(int currentTab, int selectedIndex, int gameCount) {
	clockFrames = clockFrames + 1;
	listCount = gameCount;
	if (gameCount == 0) {
		selectedIndex = 0;
	}

	// The stripes slide 1 pixel to the right every 5 frames.
	if (clockFrames % STRIPE_FRAMES_PER_PIXEL == 0) {
		stripeShift = (stripeShift + 1) % STRIPE_REPEAT;
	}

	// The list scrolls so the selected row sits in the 2nd row when possible.
	int mostListScroll = gameCount * ROW_HEIGHT - LIST_HEIGHT;
	int listScrollTarget = (selectedIndex - 1) * ROW_HEIGHT;
	if (listScrollTarget > mostListScroll) {
		listScrollTarget = mostListScroll;
	}
	if (listScrollTarget < 0) {
		listScrollTarget = 0;   // also covers "the whole list fits"
	}
	int barTarget = selectedIndex * ROW_HEIGHT;

	// The list scroll and the selection bar slide to their targets.
	// They use the same number of frames and the same curve on purpose: the
	// bar's place on the screen is its position minus the scroll, so when the
	// list scrolls under the bar the two must move in step, or the bar wobbles.
	// On the very first step they are put where they belong right away.
	// After that, a new target starts a new slide from wherever they are right
	// now, so a quick second press never has to wait for the first slide.
	if (firstStep) {
		tweenSet(listScroll, listScrollTarget * SUBPIXELS);
		tweenSet(barPosition, barTarget * SUBPIXELS);
	}
	if (listScroll.to != listScrollTarget * SUBPIXELS) {
		tweenAim(listScroll, listScrollTarget * SUBPIXELS, HIGHLIGHT_FRAMES, EASE_OUT_CUBIC);
	}
	if (barPosition.to != barTarget * SUBPIXELS) {
		tweenAim(barPosition, barTarget * SUBPIXELS, HIGHLIGHT_FRAMES, EASE_OUT_CUBIC);
	}
	tweenStep(listScroll);
	tweenStep(barPosition);

	// How much of the distance left the pill closes this frame. On the very
	// first step a share of 256 (all of it) puts it where it belongs right
	// away, instead of gliding in from the top-left corner.
	int pillShare = PILL_GLIDE;
	if (firstStep) {
		pillShare = 256;
	}

	// The pill glides to the current tab. If the tabs are too wide for the
	// screen, they slide sideways so the current tab sits in the middle when possible.
	if (currentTab >= 0 && currentTab < tabCount) {
		TabBox box = tabBoxes[currentTab];
		int lastTabRight = tabBoxes[tabCount - 1].x + tabBoxes[tabCount - 1].width;
		int mostScroll = lastTabRight + TAB_FIRST_X - SCREEN_W;   // shows the last tab with a small gap after it
		int scrollTarget = box.x + box.width / 2 - SCREEN_W / 2;
		if (scrollTarget > mostScroll) {
			scrollTarget = mostScroll;
		}
		if (scrollTarget < 0) {
			scrollTarget = 0;   // also covers "everything fits", when mostScroll is below 0
		}
		pillX = glide(pillX, box.x * SUBPIXELS, pillShare);
		pillWidth = glide(pillWidth, box.width * SUBPIXELS, pillShare);
		tabScroll = glide(tabScroll, scrollTarget * SUBPIXELS, pillShare);
		firstStep = false;
	}

	// Pressed buttons spring back.
	for (int button = 0; button < BUTTON_COUNT; button++) {
		buttonPress[button] = buttonPress[button] - BUTTON_PRESS_DROP;
		if (buttonPress[button] < 0) {
			buttonPress[button] = 0;
		}
	}

	// The boot splash's fades (nothing moves here when there is no splash).
	tweenStep(canvasSolidness);
}

// ---------------------------------------------------------------- one frame: sprite positions

// Shows a strip's four sprites side by side, with their top at 'y'.
static void showStrip(int firstSprite, const Strip& strip, int y, int alpha) {
	for (int piece = 0; piece < STRIP_PIECES; piece++) {
		oamSet(&oamSub, firstSprite + piece, piece * PIECE_WIDTH, y, SPRITE_PRIORITY, alpha,
		       SpriteSize_64x32, SpriteColorFormat_Bmp, strip.pieces[piece], -1, false, false, false, false, false);
	}
}

// A sprite's solidness (1 to 15) made weaker while the list fades in.
// 'listShown' goes from 0 (not shown) to FULLY_SOLID (shown as normal).
// It never goes below 1, because an alpha of 0 would hide the sprite.
static int fadedAlpha(int alpha, int listShown) {
	int faded = (alpha * listShown + FULLY_SOLID / 2) / FULLY_SOLID;
	if (faded < 1) {
		faded = 1;
	}
	return faded;
}

// Puts every sprite where it belongs this frame. This only writes a copy of
// the sprite table in normal memory; oamUpdate sends it to the 2D chip.
// 'listShown' says how much of the list shows, from 0 (none) to FULLY_SOLID (all).
static void placeSprites(const std::vector<int>& visibleGames, int selectedIndex, int scrollPixels, int listShown) {
	int gameCount = visibleGames.size();

	// Step 1: hide them all, then show only the ones needed.
	oamClear(&oamSub, 0, SPRITES_USED);
	if (gameCount == 0 || listShown == 0) {
		return;
	}
	int solidAlpha = fadedAlpha(SOLID_ALPHA, listShown);
	int panelAlpha = fadedAlpha(PANEL_ALPHA, listShown);

	// Step 2: the selection bar.
	int barTop = LIST_TOP + pixels(tweenValue(barPosition)) - scrollPixels;
	if (barTop > -ROW_CANVAS_HEIGHT && barTop < SCREEN_H) {
		showStrip(FIRST_BAR_SPRITE, barStrip, barTop, solidAlpha);
	}

	// Step 3: the rows in the list area (at most 5).
	int iconHop = (abs(wave(ICON_HOP_SPEED)) * ICON_HOP_PIXELS + 2048) / 4096;
	int firstRow = scrollPixels / ROW_HEIGHT;
	for (int row = firstRow; row < firstRow + ROW_SLOTS && row < gameCount; row++) {
		if (!rowIsInList(row, scrollPixels)) {
			continue;
		}
		int slot = row % ROW_SLOTS;
		int top = rowTop(row, scrollPixels);
		bool selected = (row == selectedIndex);

		// The dim panel behind the row. The selected row has one too: the bar
		// is in front of it and has the same shape, so it hides the panel once
		// it gets there, and until then the row does not sit on bare stripes.
		showStrip(FIRST_PANEL_SPRITE + slot * STRIP_PIECES, panelStrip, top, panelAlpha);

		// The text and icon, if the slot holds this row's game. Otherwise the
		// slot is still waiting for its new pictures, and stays hidden this frame.
		// (If only the colors or the star are out of date, the old pictures
		// stay up for the one frame until they are repainted.)
		RowSlot& rowSlot = rowSlots[slot];
		if (rowSlot.row == row && rowSlot.gameNumber == visibleGames[row]) {
			showStrip(FIRST_ROW_SPRITE + slot * STRIP_PIECES, rowSlot.text, top, solidAlpha);
			int iconY = top + ROW_ICON_Y;
			if (selected) {
				iconY = iconY - iconHop;
			}
			oamSet(&oamSub, FIRST_ICON_SPRITE + slot, ROW_ICON_X, iconY, SPRITE_PRIORITY, solidAlpha,
			       SpriteSize_32x32, SpriteColorFormat_Bmp, rowSlot.icon, -1, false, false, false, false, false);
		}
	}
}

// ---------------------------------------------------------------- one frame: repainting

// Repaints the slot of one row of the list if it shows the wrong thing.
// Returns true if it painted, false if the slot was already up to date.
static bool repaintRowIfOutOfDate(const std::vector<int>& visibleGames, int row, int selectedIndex) {
	RowSlot& rowSlot = rowSlots[row % ROW_SLOTS];
	int gameNumber = visibleGames[row];
	Game& game = games[gameNumber];
	bool selected = (row == selectedIndex);
	bool upToDate = rowSlot.row == row && rowSlot.gameNumber == gameNumber &&
	                rowSlot.selected == selected && rowSlot.favorite == game.favorite;
	if (upToDate) {
		return false;
	}
	// the icon only has to change when the game does
	if (rowSlot.gameNumber != gameNumber) {
		paintRowIcon(rowSlot.icon, game);
	}
	paintRowText(rowSlot.text, game, selected);
	rowSlot.row = row;
	rowSlot.gameNumber = gameNumber;
	rowSlot.selected = selected;
	rowSlot.favorite = game.favorite;
	return true;
}

// Repaints one row slot that shows the wrong thing. Only one per frame: the
// others wait their turn. Returns true if it painted one.
static bool repaintOneRowSlot(const std::vector<int>& visibleGames, int selectedIndex, int scrollPixels) {
	int gameCount = visibleGames.size();

	// Step 1: the selected row goes first, so its text turns to the selected
	// colors on the same frame the selection moves.
	bool selectedRowExists = selectedIndex >= 0 && selectedIndex < gameCount;
	if (selectedRowExists && rowIsInList(selectedIndex, scrollPixels)) {
		if (repaintRowIfOutOfDate(visibleGames, selectedIndex, selectedIndex)) {
			return true;
		}
	}

	// Step 2: the other rows in the list area, from the top down.
	int firstRow = scrollPixels / ROW_HEIGHT;
	for (int row = firstRow; row < firstRow + ROW_SLOTS && row < gameCount; row++) {
		if (!rowIsInList(row, scrollPixels)) {
			continue;
		}
		if (repaintRowIfOutOfDate(visibleGames, row, selectedIndex)) {
			return true;
		}
	}
	return false;
}

// Makes every row slot forget what it shows, icon included. They stay hidden
// until they are repainted, one per frame, over the next few frames.
static void forgetRowSlots(void) {
	for (int slot = 0; slot < ROW_SLOTS; slot++) {
		rowSlots[slot].row = -1;
		rowSlots[slot].gameNumber = -1;
	}
}

// The selection bar pulses toward white. Its picture is repainted only when
// the mixed color actually changes, which is a few times a second.
static void repaintBar(void) {
	int whiteShare = BAR_WHITE_AVERAGE + wave(BAR_PULSE_SPEED) * BAR_WHITE_SWING / 4096;
	u16 color = mixColor(skin().accent, WHITE, whiteShare);
	if (color != paintedBarColor) {
		paintPanelStrip(barStrip, color);
		paintedBarColor = color;
	}
}

// Paints the tabs (rows 0 to 23 of the BOTTOM canvas): the pill and every tab's name.
static void paintTabStrip(int currentTab) {
	int scroll = pixels(tabScroll);
	fillRect(BOTTOM, 0, 0, SCREEN_W, TAB_STRIP_HEIGHT, SEE_THROUGH);
	fillRoundRect(BOTTOM, pixels(pillX) - scroll, PILL_Y, pixels(pillWidth), PILL_HEIGHT, PILL_RADIUS, skin().accent);
	setTextBackdrop(BOTTOM, backgroundColorAt(PILL_Y + PILL_HEIGHT / 2));
	for (int tab = 0; tab < tabCount; tab++) {
		// tabs that are slid off the screen do not need their name drawn
		int left = tabBoxes[tab].x - scroll;
		if (left + tabBoxes[tab].width < 0 || left >= SCREEN_W) {
			continue;
		}
		u16 color = skin().dimText;
		if (tab == currentTab) {
			color = skin().onAccent;
		}
		drawText(BOTTOM, left + TAB_LABEL_INSET, TAB_LABEL_Y, tabNames[tab], SMALL, color);
	}
	paintedPillX = pixels(pillX);
	paintedPillWidth = pixels(pillWidth);
	paintedTabScroll = scroll;
	paintedCurrentTab = currentTab;
	tabStripNeedsPaint = false;
}

// How many pixels a button is shrunk on each side right now.
static int buttonSquish(int button) {
	return (buttonPress[button] * BUTTON_SQUISH + BUTTON_PRESS_FULL / 2) / BUTTON_PRESS_FULL;
}

// Paints one button, shrunk by its squish, with its label in the middle.
static void paintButton(int button) {
	const Button& b = BUTTONS[button];
	int squish = buttonSquish(button);
	u16 fillColor = skin().panel;
	u16 labelColor = skin().text;
	if (b.isAccent) {
		fillColor = skin().accent;
		labelColor = skin().onAccent;
	}
	fillRect(BOTTOM, b.x, BUTTON_Y, b.width, BUTTON_HEIGHT, SEE_THROUGH);
	fillRoundRect(BOTTOM, b.x + squish, BUTTON_Y + squish, b.width - squish * 2, BUTTON_HEIGHT - squish * 2, BUTTON_RADIUS, fillColor);
	drawTextCentered(BOTTOM, b.x + b.width / 2, BUTTON_LABEL_Y, b.label, SMALL, labelColor);
	paintedSquish[button] = squish;
}

// Paints or wipes the "NO GAMES IN THIS TAB" message.
static void paintEmptyMessage(bool show) {
	fillRect(BOTTOM, 0, EMPTY_MESSAGE_Y, SCREEN_W, fontHeight(SMALL), SEE_THROUGH);
	if (show) {
		setTextBackdrop(BOTTOM, backgroundColorAt(EMPTY_MESSAGE_Y + fontHeight(SMALL) / 2));
		drawTextCentered(BOTTOM, SCREEN_W / 2, EMPTY_MESSAGE_Y, "NO GAMES IN THIS TAB", SMALL, skin().dimText);
	}
	emptyMessageShown = show;
	emptyMessageNeedsPaint = false;
}

// How many rows of the canvas the splash's dots and words cover, counted from SPLASH_DOT_Y.
static int splashHeight(void) {
	return SPLASH_WORDS_Y + fontHeight(SMALL) - SPLASH_DOT_Y;
}

// Paints the splash's 7 loading dots, the first 'litCount' of them lit.
static void paintSplashDots(int litCount) {
	for (int dot = 0; dot < SPLASH_DOT_COUNT; dot++) {
		u16 color = skin().dotOff;
		if (dot < litCount) {
			color = skin().accent;
		}
		fillRect(BOTTOM, SPLASH_FIRST_DOT_X + dot * SPLASH_DOT_SPACING, SPLASH_DOT_Y, SPLASH_DOT_SIZE, SPLASH_DOT_SIZE, color);
	}
	paintedLitDots = litCount;
}

// Paints the whole splash: wipes its rows, then paints the dots (the first
// 'litCount' of them lit) and the words "STARTING UP" under them.
static void paintSplash(int litCount) {
	fillRect(BOTTOM, 0, SPLASH_DOT_Y, SCREEN_W, splashHeight(), SEE_THROUGH);
	paintSplashDots(litCount);
	setTextBackdrop(BOTTOM, backgroundColorAt(SPLASH_WORDS_Y + fontHeight(SMALL) / 2));
	drawTextCentered(BOTTOM, SCREEN_W / 2, SPLASH_WORDS_Y, "STARTING UP", SMALL, skin().dimText);
	splashNeedsPaint = false;
}

// ---------------------------------------------------------------- one frame

void bottomDraw(int currentTab, const std::vector<int>& visibleGames, int selectedIndex) {
	int scrollPixels = pixels(tweenValue(listScroll));

	// How much of the list shows: none while the boot splash is up or its dots
	// are fading out, then it fades in together with the canvas.
	int listShown = tweenValue(canvasSolidness);
	if (splashPhase != NO_SPLASH) {
		listShown = 0;
	}
	// How solid the canvas layer is, out of 16 (the 2D chip counts in 16ths).
	int canvasSixteenths = (tweenValue(canvasSolidness) * 16 + FULLY_SOLID / 2) / FULLY_SOLID;

	// Part 1: the quick changes, done first so they land while the screen is
	// between two pictures: slide the striped layer, set how solid the canvas
	// is, and move the sprites. The blend register takes two amounts out of 16:
	// how much of the canvas shows (low bits), and how much of the striped
	// layer behind it (bits 8 and up).
	REG_BG0HOFS_SUB = (STRIPE_REPEAT - stripeShift) % STRIPE_REPEAT;
	REG_BLDALPHA_SUB = canvasSixteenths | ((16 - canvasSixteenths) << 8);
	placeSprites(visibleGames, selectedIndex, scrollPixels, listShown);
	oamUpdate(&oamSub);

	// Part 2: repaint whatever changed. Most frames this is little or nothing.
	// The three big jobs (a row slot, the selection bar, the tab strip) each
	// take a good part of a frame, so a frame that paints a row slot leaves the
	// other two for the next frame. That keeps every frame short enough for
	// the top screen to stay smooth.
	bool paintedARow = repaintOneRowSlot(visibleGames, selectedIndex, scrollPixels);
	if (!paintedARow) {
		repaintBar();

		bool tabsMoved = pixels(pillX) != paintedPillX || pixels(pillWidth) != paintedPillWidth ||
		                 pixels(tabScroll) != paintedTabScroll || currentTab != paintedCurrentTab;
		if (tabStripNeedsPaint || tabsMoved) {
			paintTabStrip(currentTab);
			gfxFlushRows(BOTTOM, 0, TAB_STRIP_HEIGHT);
		}
	}

	bool buttonChanged = false;
	for (int button = 0; button < BUTTON_COUNT; button++) {
		if (buttonSquish(button) != paintedSquish[button]) {
			paintButton(button);
			buttonChanged = true;
		}
	}
	if (buttonChanged) {
		gfxFlushRows(BOTTOM, BUTTON_Y, BUTTON_HEIGHT);
	}

	// The boot splash: light the loading dots that main.cpp asked for. This is
	// only 7 small squares, so it can happen on any frame. After a skin change
	// the dots and the words are painted again in the new colors.
	if (splashPhase != NO_SPLASH && splashNeedsPaint) {
		paintSplash(litDots);
		gfxFlushRows(BOTTOM, SPLASH_DOT_Y, splashHeight());
	} else if (splashPhase != NO_SPLASH && litDots != paintedLitDots) {
		paintSplashDots(litDots);
		gfxFlushRows(BOTTOM, SPLASH_DOT_Y, SPLASH_DOT_SIZE);
	}

	// When the dots and words have faded out, hand the screen to the menu.
	if (splashPhase == SPLASH_FADING_OUT && tweenDone(canvasSolidness)) {
		// Step 1: wipe the dots and the words off the canvas.
		fillRect(BOTTOM, 0, SPLASH_DOT_Y, SCREEN_W, splashHeight(), SEE_THROUGH);
		gfxFlushRows(BOTTOM, SPLASH_DOT_Y, splashHeight());
		// Step 2: show the canvas outside the list area again, with blending
		// on, so the tabs and the buttons fade in. (The canvas is invisible
		// right now, so switching it back on does not show anything yet.)
		SUB_WIN_OUT = BIT(0) | BIT(3) | BIT(5);
		// Step 3: the splash is over. The tabs, the list and the buttons were
		// painted unseen all along, so they all fade in together now.
		splashPhase = NO_SPLASH;
		tweenStart(canvasSolidness, 0, FULLY_SOLID, MENU_FADE_IN_FRAMES, EASE_OUT_CUBIC);
	}

	// The "no games" message waits until the splash is over: before the SD
	// card has been scanned the list is empty, but that does not mean there
	// are no games.
	bool listIsEmpty = visibleGames.empty() && splashPhase == NO_SPLASH;
	if (emptyMessageNeedsPaint || listIsEmpty != emptyMessageShown) {
		paintEmptyMessage(listIsEmpty);
		gfxFlushRows(BOTTOM, EMPTY_MESSAGE_Y, fontHeight(SMALL));
	}
}

// ---------------------------------------------------------------- touch

Tap bottomTap(int x, int y, int* index) {
	// The tabs: a tab's box, slid by the tab scroll, with 1 pixel to spare on each side.
	if (y < TAB_STRIP_HEIGHT) {
		int scroll = pixels(tabScroll);
		for (int tab = 0; tab < tabCount; tab++) {
			int left = tabBoxes[tab].x - scroll;
			int right = left + tabBoxes[tab].width;
			if (x >= left - 1 && x <= right + 1) {
				*index = tab;
				return TAP_TAB;
			}
		}
		return TAP_NOTHING;
	}

	// The list: work out which row is under the finger, if that row exists.
	if (y >= LIST_TOP && y < LIST_TOP + LIST_HEIGHT) {
		int row = (y - LIST_TOP + pixels(tweenValue(listScroll))) / ROW_HEIGHT;
		if (row < listCount) {
			*index = row;
			return TAP_ROW;
		}
		return TAP_NOTHING;
	}

	// The buttons.
	if (y >= BUTTON_Y && y <= BUTTON_Y + BUTTON_HEIGHT) {
		for (int button = 0; button < BUTTON_COUNT; button++) {
			if (x >= BUTTONS[button].x && x <= BUTTONS[button].x + BUTTONS[button].width) {
				return BUTTONS[button].tap;
			}
		}
	}
	return TAP_NOTHING;
}

void bottomPressButton(Tap tap) {
	for (int button = 0; button < BUTTON_COUNT; button++) {
		if (BUTTONS[button].tap == tap) {
			buttonPress[button] = BUTTON_PRESS_FULL;
		}
	}
}

void bottomRedraw(void) {
	// Step 1: make the whole canvas see-through again, then put back the tabs,
	// the buttons and (if the list is empty) the message.
	fillRect(BOTTOM, 0, 0, SCREEN_W, SCREEN_H, SEE_THROUGH);
	paintTabStrip(paintedCurrentTab);
	for (int button = 0; button < BUTTON_COUNT; button++) {
		paintButton(button);
	}
	paintEmptyMessage(listCount == 0);
	gfxFlushRows(BOTTOM, 0, SCREEN_H);

	// Step 2: forget what the row slots show. Whatever covered the screen may
	// have been the "finding games" screen, after which game numbers can mean
	// different games.
	forgetRowSlots();
}

void bottomSkinChanged(void) {
	// Step 1: repaint the pictures that never get repainted on their own: the
	// striped layer and the dim panel behind the rows. Both screens are white
	// (or the settings screen covers this one), so nobody sees this happen.
	// Painting the stripes is slow, which is fine for a one-off like this.
	paintStripedLayer();
	paintPanelStrip(panelStrip, skin().panel);

	// Step 2: the selection bar, in the new accent color. It is only repainted
	// when its color changes, so make it forget its color first.
	// (0 is see-through, which the bar never is.)
	paintedBarColor = 0;
	repaintBar();

	// Step 3: the row slots have the old colors in their text and icon
	// pictures. Forgetting what they show makes them repaint, one per frame.
	forgetRowSlots();

	// Step 4: mark what is on the BOTTOM canvas as out of date. Nothing is
	// painted on the canvas here, because the settings screen may be covering
	// it right now. The next bottomDraw (or bottomRedraw) paints it all again.
	tabStripNeedsPaint = true;
	for (int button = 0; button < BUTTON_COUNT; button++) {
		paintedSquish[button] = -1;
	}
	if (emptyMessageShown) {
		emptyMessageNeedsPaint = true;
	}
	if (splashPhase != NO_SPLASH) {
		splashNeedsPaint = true;
	}
}

// ---------------------------------------------------------------- the boot splash

void bottomSplashStart(void) {
	// Step 1: during the splash only the list area of the canvas shows, so
	// make it see-through, then paint the dots (all off) and the words in it,
	// and copy it to the screen.
	fillRect(BOTTOM, 0, LIST_TOP, SCREEN_W, LIST_HEIGHT, SEE_THROUGH);
	emptyMessageShown = false;
	litDots = 0;
	paintSplash(0);
	gfxFlushRows(BOTTOM, LIST_TOP, LIST_HEIGHT);

	// Step 2: outside the list area, show only the striped layer. That hides
	// the tabs and the buttons, so they can be painted at any time, unseen.
	SUB_WIN_OUT = BIT(0);

	// Step 3: the dots and the words start fully solid.
	tweenSet(canvasSolidness, FULLY_SOLID);
	splashPhase = SPLASH_SHOWING;
}

void bottomSplashDots(int litCount) {
	// Only remember the number. bottomDraw paints the dots when it changes.
	if (litCount < 0) {
		litCount = 0;
	}
	if (litCount > SPLASH_DOT_COUNT) {
		litCount = SPLASH_DOT_COUNT;
	}
	litDots = litCount;
}

void bottomSplashEnd(void) {
	// Without a running splash there is nothing to hand off.
	if (splashPhase != SPLASH_SHOWING) {
		return;
	}
	// The dots and the words fade out. When they are gone, bottomDraw
	// wipes them and fades the menu in.
	splashPhase = SPLASH_FADING_OUT;
	tweenStart(canvasSolidness, FULLY_SOLID, 0, SPLASH_FADE_OUT_FRAMES, LINEAR);
}
