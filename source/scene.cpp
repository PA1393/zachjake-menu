// Zach Jake Menu - the 3D picture on the top screen (the Night Park skin).
//
// A night sky, tents, fireworks, and a Ferris wheel whose gondolas are the game icons.
// The sizes, positions and colors come from prototype/index.html, so the two
// can be compared side by side.
//
// How numbers work in this file (the DSi has no hardware for decimal math):
// - Sizes and positions are whole numbers where 4096 means 1 unit.
//   UNITS(1.5) writes "1.5 units". At the wheel's distance, 1 unit is about
//   26 pixels on screen.
// - Angles are whole numbers where 32768 means one full turn.
//   DEGREES(30) writes "30 degrees".
// - To multiply two such numbers, use mulf32(a, b).
// - Time is counted in frames. There are 60 frames in a second.
//
// The wheel's turn, the tiles growing and shrinking, and the selected tile's
// launch and return moves are tweens from ease.h.
// Their timings come from docs/feel.md.
#include "scene.h"
#include <nds.h>
#include <stdlib.h>
#include "ease.h"
#include "gfx.h"
#include "library.h"

#define UNITS(x) floattof32(x)
#define DEGREES(x) degreesToAngle(x)
#define FULL_TURN 32768
// An angle written in radians, the way the prototype writes its small swings.
#define RADIANS(x) ((int)((x) * FULL_TURN / (2 * 3.14159265)))
// The prototype writes its wobbles as sin(time * speed), with speed in radians
// per second. This turns that speed into "angle added per frame".
#define ANGLE_PER_FRAME(speed) ((int)((speed) * FULL_TURN / (2 * 3.14159265) / 60 + 0.5))

// ---------------------------------------------------------------- colors

static const u16 SKY_TOP_COLOR = col(10, 10, 46);        // #0a0a2e
static const u16 SKY_BOTTOM_COLOR = col(122, 42, 122);   // #7a2a7a
static const u16 STAR_COLOR = col(255, 244, 194);        // #fff4c2
static const u16 GROUND_COLOR = col(18, 10, 38);         // #120a26
static const u16 TENT_BODY_COLOR = col(29, 17, 64);      // #1d1140
static const u16 TENT_ROOF_COLOR = col(43, 24, 89);      // #2b1859
static const u16 TENT_FLAG_COLOR = col(255, 93, 143);    // #ff5d8f
static const u16 OUTER_RIM_COLOR = col(143, 123, 255);   // #8f7bff
static const u16 INNER_RIM_COLOR = col(90, 72, 199);     // #5a48c7
static const u16 BULB_LIT_COLOR = col(255, 241, 184);    // #fff1b8
static const u16 BULB_DARK_COLOR = col(179, 84, 30);     // #b3541e
static const u16 HANGER_COLOR = col(201, 184, 255);      // #c9b8ff
static const u16 ACCENT_COLOR = col(255, 201, 74);       // #ffc94a
static const u16 DIM_FRAME_COLOR = col(74, 58, 143);     // #4a3a8f
static const u16 ICON_BACK_COLOR = col(20, 14, 43);      // #140e2b, shows where an icon is see-through
static const u16 FIREWORK_COLORS[4] = {
	col(255, 93, 143),   // pink   #ff5d8f
	col(255, 201, 74),   // yellow #ffc94a
	col(110, 231, 255),  // cyan   #6ee7ff
	col(182, 255, 110),  // green  #b6ff6e
};

// ---------------------------------------------------------------- sizes

// The camera sits 10 units back from the middle of the scene and looks straight at it.
static const int CAMERA_DISTANCE = UNITS(10);
static const int CAMERA_VIEW_ANGLE = DEGREES(40);

// The Ferris wheel
static const int WHEEL_CENTER_Y = UNITS(3.15);
static const int WHEEL_Z = UNITS(-0.6);
static const int WHEEL_RADIUS = UNITS(3.9);
static const int WHEEL_SLOTS = 12;
static const int WHEEL_STEP = FULL_TURN / WHEEL_SLOTS;  // angle between two gondolas (30 degrees)
static const int RIM_SEGMENTS = 24;                     // each rim is drawn as 24 short straight pieces

// Game tiles (the gondolas)
static const int TILE_SIZE = UNITS(1.3);       // the colored frame
static const int TILE_ICON_SIZE = UNITS(1.14); // the game icon on top of the frame
static const int HANGER_LENGTH = UNITS(0.5);   // the bar a gondola hangs from, above the frame
// Only tiles less than 4 steps from the selected spot can be on screen.
static const int TILES_EACH_SIDE = 4;
// With at least this many games in a tab, the list wraps around the wheel
// (the last games show to the left of the first one), like in the prototype.
static const int WRAP_MIN_GAMES = 8;

// The wheel's turn. One press turns the wheel with an ease-out (fast start,
// slow stop), aimed a little past the game's slot. Then it settles back onto
// the slot. While the D-pad is held the wheel spins at a steady speed instead,
// one slot for every repeat, and makes the same little stop-and-settle at the end.
static const int TURN_FRAMES = 12;       // one press: 0.2 seconds
static const int HELD_TURN_FRAMES = 6;   // while the D-pad is held, it repeats every 6 frames
static const int HELD_STOP_FRAMES = 3;   // after a held run, the wheel runs past the slot this quickly
static const int SETTLE_FRAMES = 8;      // the swing back from past the slot
// How far past the slot a turn aims: 2.5 degrees of wheel turn. One slot is
// 30 degrees, so that is 2.5 / 30 of a slot in list positions.
static const int WHEEL_OVERSHOOT = UNITS(2.5 / 30);

// The selected tile. It grows to 1.7 times a normal tile (the spec's size)
// and comes 1 unit toward the camera.
static const int SELECTED_GROWTH = UNITS(0.7);    // added to the normal size of 1
static const int SELECTED_FORWARD = UNITS(1);     // how far it comes toward the camera
static const int GROW_FRAMES = 10;     // the new selected tile grows, and overshoots a little
static const int SHRINK_FRAMES = 6;    // the old one shrinks back
// How many tiles can be growing, shrinking or selected at once. With 4, it
// takes 4 moves within 6 frames to run out, which fingers cannot do.
static const int TILE_POP_COUNT = 4;

// The gondolas' swing. They hang from the wheel like pendulums: when the wheel
// speeds up they trail behind, when it stops they swing on forward, and then
// they swing back and forth a few times until they hang still again.
// Each frame three things change how fast they swing:
// - a pull back toward hanging straight. 0.122 of the tilt per frame makes
//   one swing there and back take 18 frames.
static const int SWING_PULL = UNITS(0.122);
// - a brake that takes away 22 percent of the swinging speed, so the swing
//   dies down after about 3 swings (24 to 30 frames).
static const int SWING_BRAKE = UNITS(0.22);
// - a push from the wheel: 0.45 degrees per frame of swing for every degree
//   per frame the wheel speeds up or slows down. A faster turn swings them more
//   (one press gives about 4.5 degrees after the wheel stops).
static const int SWING_PUSH = UNITS(0.45);
// They never tilt more than 8 degrees.
static const int SWING_MOST = DEGREES(8);
// Once the wheel rests and the swing is smaller than this, it stops for good.
static const int SWING_STILL = DEGREES(0.2);

// The selected tile's launch moves (docs/feel.md, "2. Launch"). main.cpp says
// when each one starts.
// Launch frames 0 to 6: the tile dips away from the camera and shrinks to 0.95.
// The dip is quick and eases out, so the press shows at once.
static const int DIP_FRAMES = 6;
// For each 4096 of dip (one "launch dip"):
static const int DIP_SHRINK = UNITS(0.05);   // taken off the size: 1.7 becomes about 1.6
static const int DIP_DEPTH = UNITS(0.4);     // how far it moves away from the camera
// Launch frames 6 to 36: the tile flies at the camera, slow at first, then fast.
static const int FLY_FRAMES = 30;
// At the end of the fly it is 3.2 times its selected size (added to the size of 1),
// like the prototype's 1.7 to 5.2...
static const int FLY_GROWTH = UNITS(2.2);
// ...and 4.5 units closer to the camera, also from the prototype.
static const int FLY_FORWARD = UNITS(4.5);
// A launch that is called off: the tile goes back to its place and size this quickly.
static const int HOME_FRAMES = 8;

// The selected tile's moves when coming back from a game (docs/feel.md,
// "3. Return from a game"). main.cpp says when each one starts.
// The tile starts at 0.9 of its size and 0.8 units further away: two launch
// dips deep (2 x 0.05 off the size, 2 x 0.4 units back).
static const int ARRIVE_DIP = UNITS(2);
// Return frames 8 to 20: it grows to full size with ease-out back.
static const int ARRIVE_POP_FRAMES = 12;
// The gondolas get a gentle swing: they start tilted 3 degrees and swing
// out and die down by themselves.
static const int ARRIVE_SWING = DEGREES(3);

// Stars and fireworks
static const int STAR_COUNT = 36;
static const int SPARK_COUNT = 28;       // enough for two bursts at once
static const int SPARKS_PER_BURST = 14;

// The glow picture is 64x64 pixels. The 3D chip cannot smooth a stretched
// picture, so a bigger one keeps the glow from looking blocky.
static const int GLOW_TEXTURE_SIZE = 64;

// See-through shapes need their own ID numbers, or the 3D chip will not blend
// one over another.
static const int GLOW_POLYGON_ID = 1;
static const int HEADER_POLYGON_ID = 2;
static const int FADE_POLYGON_ID = 3;

// The dark fade behind the title area uses a picture that is 8 pixels wide and
// 64 tall (texture sizes must be powers of two). Only its first 46 rows are used.
static const int FADE_TEXTURE_WIDTH = 8;
static const int FADE_TEXTURE_HEIGHT = 64;

// ---------------------------------------------------------------- state

// The wheel. Its value is the list position that sits at the bottom of the
// wheel, 4096 per game (2.5 games = halfway between the third and fourth game).
static Tween wheelTween;
// The list position the wheel will come to rest on: the selected game's.
static int wheelTarget = 0;
// What the wheel is doing right now.
enum WheelPhase {
	WHEEL_RESTING,    // standing still on wheelTarget
	WHEEL_TURNING,    // slowing down toward a spot a little past wheelTarget
	WHEEL_SPINNING,   // D-pad held: turning toward wheelTarget at a steady speed
	WHEEL_SETTLING    // coming back from that little bit past, onto wheelTarget
};
static WheelPhase wheelPhase = WHEEL_RESTING;
// Which way the last turn went: +1 = up the list, -1 = down the list.
static int wheelDirection = 1;
// How far the wheel turned during the last frame (an angle).
static int wheelTurnLastFrame = 0;

// How far every gondola is tilted right now (an angle, positive = counterclockwise),
// and how fast that tilt is changing (angle per frame).
static int gondolaSwing = 0;
static int gondolaSwingSpeed = 0;

// The selected tile grows and the one before it shrinks. Each tile has a
// "selected amount": 0 = a normal tile, 4096 = fully selected (a little more
// for a moment while it grows, because the grow shoots past the end).
// Only tiles that are growing, shrinking or selected need an entry here.
struct TilePop {
	int gameNumber;   // which game (an entry of games[]), or -1 when the entry is free
	Tween amount;     // the selected amount
};
static TilePop tilePops[TILE_POP_COUNT];
// The game number of the selected game, or -1 when the tab is empty.
static int selectedGame = -1;

// How far the selected tile is dipped away from the camera:
// 0 = not at all (its normal place and size),
// 4096 = the launch dip (0.95 of its size, 0.4 units back),
// 8192 = the start of the return from a game (0.9 of its size, 0.8 units back).
// It goes a little below 0 for a moment while the tile grows back from the
// return start, because that grow shoots past the end.
static Tween tileDip;
// How far along the selected tile's fly at the camera is: 0 = not at all,
// 4096 = all the way. It sits on 0 when no game is being started.
static Tween launchFly;

// Frames since the menu started. Every animation is worked out from this.
static u32 clockFrames = 0;

struct Star {
	int x;
	int y;
	int blinkPhase;   // a random angle, so the stars do not all blink together
};
static Star stars[STAR_COUNT];

struct Spark {
	int x;
	int y;
	int speedX;       // units per second
	int speedY;
	int life;         // 4096 = just born, 0 or less = not in use
	u16 color;
};
static Spark sparks[SPARK_COUNT];
static u32 nextFireworkFrame = 90;   // the first burst comes after 1.5 seconds

static int fadeTexture;
static int glowTexture;
// Where the glow goes this frame. drawTiles fills these in.
static int glowX;
static int glowY;
static int glowZ;
static int glowStrength;   // 0 = no glow, 4096 = full

// The newest icons are kept as 3D textures. Each slot holds one 32x32 picture.
static const int ICON_SLOT_COUNT = 12;
struct IconSlot {
	int texture;      // the 3D texture number
	int gameNumber;   // which game's icon is in it, or -1 for none
	u32 lastUsed;     // value of clockFrames when it was last drawn
};
static IconSlot iconSlots[ICON_SLOT_COUNT];
static bool iconMadeThisFrame = false;

// ---------------------------------------------------------------- small helpers

// A random position from 0 up to (not including) 'range'.
static int randomUnits(int range) {
	return mulf32(rand() % 4096, range);
}

// sin(time * speed + phase) from the prototype, as a number from -4096 to 4096.
// The angle only matters within one full turn, so it is fine that the
// multiplication wraps around after a long time.
static int wave(int anglePerFrame, int phase) {
	return sinLerp((s16)(clockFrames * anglePerFrame + phase));
}

// The 3D chip stores each position in 16 bits, which only reaches 8 units,
// and the sky is 30 units wide. So every position is sent at a quarter of its
// real size, and the camera setup in sceneDraw scales the whole world back up by 4.
static void vertex(int x, int y, int z) {
	glVertex3v16(x / 4, y / 4, z / 4);
}

// Moves the drawing origin, so the shapes that follow are placed relative to (x, y, z).
static void moveOrigin(int x, int y, int z) {
	glTranslatef32(x / 4, y / 4, z / 4);
}

// A flat rectangle with one solid color, centered on (centerX, centerY).
static void drawQuad(int centerX, int centerY, int z, int width, int height, u16 color) {
	int left = centerX - width / 2;
	int right = centerX + width / 2;
	int bottom = centerY - height / 2;
	int top = centerY + height / 2;
	glColor(color);
	glBegin(GL_QUADS);
	vertex(left, top, z);
	vertex(left, bottom, z);
	vertex(right, bottom, z);
	vertex(right, top, z);
	glEnd();
}

// A single flat triangle.
static void drawTriangle(int x1, int y1, int x2, int y2, int x3, int y3, int z, u16 color) {
	glColor(color);
	glBegin(GL_TRIANGLES);
	vertex(x1, y1, z);
	vertex(x2, y2, z);
	vertex(x3, y3, z);
	glEnd();
}

// A ring (circle outline) centered on the drawing origin, made of short straight pieces.
static void drawRing(int radius, int halfThickness, int z, u16 color) {
	int inner = radius - halfThickness;
	int outer = radius + halfThickness;
	glColor(color);
	glBegin(GL_QUADS);
	for (int piece = 0; piece < RIM_SEGMENTS; piece++) {
		int angleA = piece * FULL_TURN / RIM_SEGMENTS;
		int angleB = (piece + 1) * FULL_TURN / RIM_SEGMENTS;
		int sinA = sinLerp(angleA);
		int cosA = cosLerp(angleA);
		int sinB = sinLerp(angleB);
		int cosB = cosLerp(angleB);
		vertex(mulf32(inner, sinA), mulf32(inner, cosA), z);
		vertex(mulf32(outer, sinA), mulf32(outer, cosA), z);
		vertex(mulf32(outer, sinB), mulf32(outer, cosB), z);
		vertex(mulf32(inner, sinB), mulf32(inner, cosB), z);
	}
	glEnd();
}

// ---------------------------------------------------------------- setup

// The glow is a soft round spot: solid in the middle, fading to nothing at the
// edge. It is a 64x64 texture where every pixel is white and only the
// see-through amount changes (0 = invisible, 31 = solid).
static void makeGlowTexture(void) {
	static u8 pixels[GLOW_TEXTURE_SIZE * GLOW_TEXTURE_SIZE];
	for (int y = 0; y < GLOW_TEXTURE_SIZE; y++) {
		for (int x = 0; x < GLOW_TEXTURE_SIZE; x++) {
			// distance from the middle of the texture, in half pixels (64 = the edge)
			int dx = x * 2 - (GLOW_TEXTURE_SIZE - 1);
			int dy = y * 2 - (GLOW_TEXTURE_SIZE - 1);
			int radius = sqrt32(dx * dx + dy * dy);
			// Same fade as the prototype: solid in the very middle (1/8 of the way out),
			// 45 percent (14 of 31) a bit past halfway, nothing at the edge.
			int solid = 0;
			if (radius <= 8) {
				solid = 31;
			} else if (radius < 36) {
				solid = 31 - (radius - 8) * 17 / 28;
			} else if (radius < 64) {
				solid = (64 - radius) / 2;
			}
			// In this texture format the top 5 bits of each pixel are the
			// see-through amount and the low 3 bits pick the color (always color 0).
			pixels[y * GLOW_TEXTURE_SIZE + x] = solid << 3;
		}
	}
	static const u16 colors[8] = {RGB15(31, 31, 31)};

	glGenTextures(1, &glowTexture);
	glBindTexture(0, glowTexture);
	glTexImage2D(0, 0, GL_RGB8_A5, TEXTURE_SIZE_64, TEXTURE_SIZE_64, 0, TEXGEN_OFF, pixels);
	glColorTableEXT(0, 0, 8, 0, 0, colors);
}

// The dark fade behind the game title: nothing at its top row, growing to
// 80 percent dark about a third of the way down, then 92 percent at the bottom.
// Like the glow, every pixel has the same color and only the see-through
// amount changes from row to row.
static void makeFadeTexture(void) {
	static u8 pixels[FADE_TEXTURE_WIDTH * FADE_TEXTURE_HEIGHT];
	for (int row = 0; row < TITLE_AREA_HEIGHT; row++) {
		// how far down the fade this row is, counted in half rows (0 to 92)
		int position = row * 2 + 1;
		int solid;
		if (position < 32) {
			solid = 25 * position / 32;               // 0 up to 25 of 31 (80 percent)
		} else {
			solid = 25 + 4 * (position - 32) / 60;    // 25 up to 29 of 31 (92 percent)
		}
		for (int x = 0; x < FADE_TEXTURE_WIDTH; x++) {
			pixels[row * FADE_TEXTURE_WIDTH + x] = solid << 3;
		}
	}
	static const u16 colors[8] = {TEXT_BACKDROP};

	glGenTextures(1, &fadeTexture);
	glBindTexture(0, fadeTexture);
	glTexImage2D(0, 0, GL_RGB8_A5, TEXTURE_SIZE_8, TEXTURE_SIZE_64, 0, TEXGEN_OFF, pixels);
	glColorTableEXT(0, 0, 8, 0, 0, colors);
}

void sceneInit(void) {
	glInit();
	glEnable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);
	glViewport(0, 0, SCREEN_W - 1, SCREEN_H - 1);
	// What the screen shows where nothing is drawn: solid black, as far away as possible.
	glClearColor(0, 0, 0, 31);
	glClearPolyID(63);
	glClearDepth(GL_MAX_DEPTH);

	// Scatter the stars over the sky. They sit 7 units behind the middle of the scene.
	for (int i = 0; i < STAR_COUNT; i++) {
		stars[i].x = randomUnits(UNITS(16)) - UNITS(8);
		stars[i].y = randomUnits(UNITS(6)) - UNITS(0.5);
		stars[i].blinkPhase = rand() % FULL_TURN;
	}

	// Reserve video memory for the icon textures. They get their pictures later.
	for (int i = 0; i < ICON_SLOT_COUNT; i++) {
		glGenTextures(1, &iconSlots[i].texture);
		glBindTexture(0, iconSlots[i].texture);
		glTexImage2D(0, 0, GL_RGBA, TEXTURE_SIZE_32, TEXTURE_SIZE_32, 0, TEXGEN_OFF, NULL);
		iconSlots[i].gameNumber = -1;
		iconSlots[i].lastUsed = 0;
	}
	// No tile is growing or shrinking yet.
	for (int i = 0; i < TILE_POP_COUNT; i++) {
		tilePops[i].gameNumber = -1;
	}
	makeGlowTexture();
	makeFadeTexture();
	glBindTexture(0, 0);
}

void sceneForgetIcons(void) {
	for (int i = 0; i < ICON_SLOT_COUNT; i++) {
		iconSlots[i].gameNumber = -1;
	}
	// The grow and shrink entries are kept by game number too, so they go as well.
	for (int i = 0; i < TILE_POP_COUNT; i++) {
		tilePops[i].gameNumber = -1;
	}
	selectedGame = -1;
}

// ---------------------------------------------------------------- icon textures

// Returns the 3D texture that holds this game's icon, making it first if needed.
// Returns 0 if the icon is not ready yet. Only one new icon is made per frame,
// because reading an icon from the SD card is slow and would make the animation stutter.
static int iconTextureFor(int gameNumber) {
	// Step 1: is the icon already in a slot?
	for (int i = 0; i < ICON_SLOT_COUNT; i++) {
		if (iconSlots[i].gameNumber == gameNumber) {
			iconSlots[i].lastUsed = clockFrames;
			return iconSlots[i].texture;
		}
	}
	if (iconMadeThisFrame) {
		return 0;
	}

	// Step 2: pick the slot that has gone unused the longest.
	int oldest = 0;
	for (int i = 1; i < ICON_SLOT_COUNT; i++) {
		if (iconSlots[i].lastUsed < iconSlots[oldest].lastUsed) {
			oldest = i;
		}
	}

	// Step 3: paint the icon on the 32x32 scratch canvas, over a dark square.
	fillRect(ICON, 0, 0, ICON_SIZE, ICON_SIZE, ICON_BACK_COLOR);
	drawGameArt(ICON, 0, 0, games[gameNumber], 1);

	// Step 4: copy the canvas into the slot's texture.
	glBindTexture(0, iconSlots[oldest].texture);
	glTexImage2D(0, 0, GL_RGBA, TEXTURE_SIZE_32, TEXTURE_SIZE_32, 0, TEXGEN_OFF, gfxBuffer(ICON));
	glBindTexture(0, 0);

	iconSlots[oldest].gameNumber = gameNumber;
	iconSlots[oldest].lastUsed = clockFrames;
	iconMadeThisFrame = true;
	return iconSlots[oldest].texture;
}

// ---------------------------------------------------------------- scenery

static void drawSky(void) {
	// One big rectangle far in the back. Its top corners are dark navy and its
	// bottom corners are purple, and the 3D chip blends the colors in between.
	int halfWidth = UNITS(15);
	int halfHeight = UNITS(10);
	int z = UNITS(-8);
	glBegin(GL_QUADS);
	glColor(SKY_TOP_COLOR);
	vertex(-halfWidth, halfHeight, z);
	glColor(SKY_BOTTOM_COLOR);
	vertex(-halfWidth, -halfHeight, z);
	vertex(halfWidth, -halfHeight, z);
	glColor(SKY_TOP_COLOR);
	vertex(halfWidth, halfHeight, z);
	glEnd();
}

static void drawStars(void) {
	// Each star follows a slow wave and is hidden while its wave is near the bottom,
	// so it blinks off for a moment every few seconds.
	for (int i = 0; i < STAR_COUNT; i++) {
		if (wave(ANGLE_PER_FRAME(1.5), stars[i].blinkPhase) > UNITS(-0.6)) {
			drawQuad(stars[i].x, stars[i].y, UNITS(-7), UNITS(0.09), UNITS(0.09), STAR_COLOR);
		}
	}
}

// Starts one burst: 14 sparks flying outward in a circle from a random spot in the sky.
static void startFirework(void) {
	int centerX = randomUnits(UNITS(12)) - UNITS(6);
	int centerY = UNITS(1.2) + randomUnits(UNITS(2.6));
	u16 color = FIREWORK_COLORS[rand() % 4];
	int used = 0;
	for (int i = 0; i < SPARK_COUNT; i++) {
		if (sparks[i].life <= 0 && used < SPARKS_PER_BURST) {
			int angle = used * FULL_TURN / SPARKS_PER_BURST;
			sparks[i].x = centerX;
			sparks[i].y = centerY;
			sparks[i].speedX = mulf32(UNITS(2.2), cosLerp(angle));
			sparks[i].speedY = mulf32(UNITS(2.2), sinLerp(angle));
			sparks[i].life = UNITS(1);
			sparks[i].color = color;
			used = used + 1;
		}
	}
}

// Moves the fireworks forward by one frame.
static void updateFireworks(void) {
	if (clockFrames > nextFireworkFrame) {
		startFirework();
		// the next burst comes 1.8 to 4.3 seconds later
		nextFireworkFrame = clockFrames + 108 + rand() % 150;
	}
	for (int i = 0; i < SPARK_COUNT; i++) {
		if (sparks[i].life > 0) {
			sparks[i].life = sparks[i].life - UNITS(0.9) / 60;       // a spark lives a bit over a second
			sparks[i].speedY = sparks[i].speedY - UNITS(1.6) / 60;   // gravity pulls it down
			sparks[i].x = sparks[i].x + sparks[i].speedX / 60;
			sparks[i].y = sparks[i].y + sparks[i].speedY / 60;
		}
	}
}

static void drawFireworks(void) {
	for (int i = 0; i < SPARK_COUNT; i++) {
		if (sparks[i].life > 0) {
			// sparks shrink as they get older
			int size = mulf32(UNITS(0.12), sparks[i].life);
			drawQuad(sparks[i].x, sparks[i].y, UNITS(-6.5), size, size, sparks[i].color);
		}
	}
}

static void drawGroundAndTents(void) {
	drawQuad(0, UNITS(-4.6), UNITS(-6), UNITS(30), UNITS(3), GROUND_COLOR);

	static const int tentPlaces[4] = {UNITS(-6.5), UNITS(-3.6), UNITS(4.0), UNITS(6.8)};
	int z = UNITS(-5.9);
	for (int t = 0; t < 4; t++) {
		int tentX = tentPlaces[t];
		// the box
		drawQuad(tentX, UNITS(-2.7), z, UNITS(1.8), UNITS(1.0), TENT_BODY_COLOR);
		// the roof
		drawTriangle(tentX - UNITS(1.2), UNITS(-2.2), tentX + UNITS(1.2), UNITS(-2.2), tentX, UNITS(-0.9), z, TENT_ROOF_COLOR);
		// the little flag on top
		drawTriangle(tentX, UNITS(-0.9), tentX, UNITS(-0.5), tentX + UNITS(0.35), UNITS(-0.7), z, TENT_FLAG_COLOR);
	}
}

// The wheel: two rims, 12 spokes, a hub and 24 light bulbs.
// 'turnAngle' is how far the whole wheel is turned.
static void drawWheel(int turnAngle) {
	glPushMatrix();
	moveOrigin(0, WHEEL_CENTER_Y, WHEEL_Z);
	glRotateZi(turnAngle);

	// The parts sit at slightly different depths so the 3D chip always
	// knows which one is in front: spokes, then rims, then hub, then bulbs.
	int spokeZ = UNITS(-0.05);
	int rimZ = 0;
	int hubZ = UNITS(0.05);
	int bulbZ = UNITS(0.1);

	drawRing(WHEEL_RADIUS, UNITS(0.07), rimZ, OUTER_RIM_COLOR);
	drawRing(mulf32(WHEEL_RADIUS, UNITS(0.55)), UNITS(0.05), rimZ, INNER_RIM_COLOR);

	// spokes: thin bars from the center to the rim, one per gondola slot
	for (int slot = 0; slot < WHEEL_SLOTS; slot++) {
		glPushMatrix();
		glRotateZi(slot * WHEEL_STEP);
		drawQuad(0, -WHEEL_RADIUS / 2, spokeZ, UNITS(0.06), WHEEL_RADIUS, INNER_RIM_COLOR);
		glPopMatrix(1);
	}

	// hub: an 8-sided disc made of 8 triangles
	int hubRadius = UNITS(0.35);
	for (int side = 0; side < 8; side++) {
		int angleA = side * FULL_TURN / 8;
		int angleB = (side + 1) * FULL_TURN / 8;
		drawTriangle(0, 0,
		             mulf32(hubRadius, cosLerp(angleA)), mulf32(hubRadius, sinLerp(angleA)),
		             mulf32(hubRadius, cosLerp(angleB)), mulf32(hubRadius, sinLerp(angleB)),
		             hubZ, ACCENT_COLOR);
	}

	// bulbs: two per slot, sitting on the outer rim. Every other bulb is lit,
	// and the lit ones swap twice a second.
	int litOnes = (clockFrames / 30) % 2;
	for (int bulb = 0; bulb < WHEEL_SLOTS * 2; bulb++) {
		int angle = bulb * WHEEL_STEP / 2;
		int x = mulf32(WHEEL_RADIUS, sinLerp(angle));
		int y = -mulf32(WHEEL_RADIUS, cosLerp(angle));
		u16 color = BULB_DARK_COLOR;
		if (bulb % 2 == litOnes) {
			color = BULB_LIT_COLOR;
		}
		drawQuad(x, y, bulbZ, UNITS(0.16), UNITS(0.16), color);
	}

	glPopMatrix(1);
}

// ---------------------------------------------------------------- game tiles

// One gondola: a hanger bar, a colored frame, and the game icon.
// 'size' is 4096 for normal size. 'swingAngle' tilts the whole gondola like a
// pendulum, turning it about the top end of its hanger bar.
// 'brightness' is 0 (black) to 31 (full).
static void drawTile(int x, int y, int z, int size, int swingAngle, int iconTexture, u16 frameColor, int brightness) {
	glPushMatrix();
	// Step 1: move to the middle of the tile.
	moveOrigin(x, y, z);
	// Step 2: tilt it about the top of its hanger bar: move up to that point,
	// turn, and move back down. With no tilt the two moves cancel out.
	int pivotY = mulf32(TILE_SIZE / 2 + HANGER_LENGTH, size);
	moveOrigin(0, pivotY, 0);
	glRotateZi(swingAngle);
	moveOrigin(0, -pivotY, 0);
	// Step 3: grow or shrink it.
	glScalef32(size, size, UNITS(1));

	// the bar the gondola hangs from, just behind the frame
	drawQuad(0, TILE_SIZE / 2 + HANGER_LENGTH / 2, UNITS(-0.1), UNITS(0.08), HANGER_LENGTH, HANGER_COLOR);
	// the frame, just behind the icon
	drawQuad(0, 0, UNITS(-0.05), TILE_SIZE, TILE_SIZE, frameColor);

	// the icon, with the picture stretched over the rectangle.
	// If the picture is not ready yet, draw a plain dark square for now.
	int half = TILE_ICON_SIZE / 2;
	if (iconTexture == 0) {
		drawQuad(0, 0, 0, TILE_ICON_SIZE, TILE_ICON_SIZE, ICON_BACK_COLOR);
	} else {
		glBindTexture(0, iconTexture);
		glColor(RGB15(brightness, brightness, brightness));
		glBegin(GL_QUADS);
		glTexCoord2t16(inttot16(0), inttot16(0));
		vertex(-half, half, 0);
		glTexCoord2t16(inttot16(0), inttot16(ICON_SIZE));
		vertex(-half, -half, 0);
		glTexCoord2t16(inttot16(ICON_SIZE), inttot16(ICON_SIZE));
		vertex(half, -half, 0);
		glTexCoord2t16(inttot16(ICON_SIZE), inttot16(0));
		vertex(half, half, 0);
		glEnd();
		glBindTexture(0, 0);
	}

	glPopMatrix(1);
}

// Returns this game's grow-and-shrink entry, or nullptr if it has none.
// Asking for game -1 finds a free entry.
static TilePop* findPop(int gameNumber) {
	for (int i = 0; i < TILE_POP_COUNT; i++) {
		if (tilePops[i].gameNumber == gameNumber) {
			return &tilePops[i];
		}
	}
	return nullptr;
}

// Places every tile that can be on screen around the wheel, and works out
// where the glow goes.
static void drawTiles(const std::vector<int>& visibleGames) {
	glowStrength = 0;
	int gameCount = visibleGames.size();
	if (gameCount == 0) {
		return;
	}
	// the list position at the bottom of the wheel right now, and the
	// whole-number list position nearest to it
	int wheelPos = tweenValue(wheelTween);
	int nearest = (wheelPos + UNITS(0.5)) >> 12;
	// how far the selected tile is dipped back and flown forward (both 0 when
	// no game is starting and the menu is not coming back from one)
	int dip = tweenValue(tileDip);
	int fly = tweenValue(launchFly);

	for (int step = -TILES_EACH_SIDE; step <= TILES_EACH_SIDE; step++) {
		// Step 1: which game sits at this spot?
		int index = nearest + step;
		if (gameCount >= WRAP_MIN_GAMES) {
			// wrap around: one past the last game is the first game again
			index = index % gameCount;
			if (index < 0) {
				index = index + gameCount;
			}
		} else if (index < 0 || index >= gameCount) {
			continue;
		}

		// Step 2: how far is it from the bottom of the wheel? 0 = right at it.
		int offset = ((nearest + step) << 12) - wheelPos;
		if (abs(offset) >= UNITS(TILES_EACH_SIDE)) {
			continue;
		}

		// Step 3: its place on the wheel. Angle 0 is the bottom, where the selected gondola sits.
		int angle = mulf32(offset, WHEEL_STEP);
		int x = mulf32(WHEEL_RADIUS, sinLerp(angle));
		int y = WHEEL_CENTER_Y - mulf32(WHEEL_RADIUS, cosLerp(angle));

		// Step 4: how selected is it? 'amount' is 0 for a normal tile and 4096
		// for the selected one, and goes a little over 4096 while it grows.
		// 'shown' is the same but kept between 0 and 4096, for the things
		// that should not shoot past.
		int gameNumber = visibleGames[index];
		int amount = 0;
		TilePop* pop = findPop(gameNumber);
		if (pop != nullptr) {
			amount = tweenValue(pop->amount);
		}
		int shown = amount;
		if (shown < 0) {
			shown = 0;
		}
		if (shown > UNITS(1)) {
			shown = UNITS(1);
		}

		// Step 5: the selected one comes toward the camera, grows by 70 percent,
		// and bobs gently up and down
		int z = mulf32(amount, SELECTED_FORWARD);
		int size = UNITS(1) + mulf32(amount, SELECTED_GROWTH);
		int bob = mulf32(wave(ANGLE_PER_FRAME(2.4), 0), UNITS(0.06));
		y = y + mulf32(shown, bob);
		// All gondolas swing together when the wheel moves. The others also
		// sway a little all the time, each one out of step with its neighbors.
		int sway = mulf32(wave(ANGLE_PER_FRAME(1.7), index * RADIANS(1)), RADIANS(0.04));
		int swingAngle = gondolaSwing + mulf32(sway, UNITS(1) - shown);

		// Step 6: while a game is starting, the selected tile makes its launch
		// moves. Coming back from a game, it uses the dip too, to grow back from
		// a little small and a little far away.
		if (gameNumber == selectedGame && (dip != 0 || fly != 0)) {
			// the dip: a little smaller, and a little away from the camera
			size = size - mulf32(size, mulf32(dip, DIP_SHRINK));
			z = z - mulf32(dip, DIP_DEPTH);
			// the fly: much bigger, and toward the camera
			size = size + mulf32(size, mulf32(fly, FLY_GROWTH));
			z = z + mulf32(fly, FLY_FORWARD);
			// It also moves to the middle of the screen (y = 0), so it fills the
			// screen evenly. This takes the bob away along with the rest of y.
			y = y - mulf32(y, fly);
			// and it stops swinging, so it flies straight
			swingAngle = swingAngle - mulf32(swingAngle, fly);
		}

		// Step 7: far tiles are darker, and the selected frame uses the accent color.
		int brightness = 16 + ((shown * 15) >> 12);
		u16 frameColor = DIM_FRAME_COLOR;
		if (shown > UNITS(0.5)) {
			frameColor = ACCENT_COLOR;
		}

		drawTile(x, y, z, size, swingAngle, iconTextureFor(gameNumber), frameColor, brightness);

		// Step 8: the glow sits just behind the selected game's tile, and gets
		// stronger as the tile grows. When the tile flies at the camera, the glow
		// fades out twice as fast, so it is gone halfway through the fly.
		if (gameNumber == selectedGame) {
			glowX = x;
			glowY = y;
			glowZ = z - UNITS(0.2);
			int glowLeft = UNITS(1) - 2 * fly;
			if (glowLeft < 0) {
				glowLeft = 0;
			}
			glowStrength = mulf32(shown, glowLeft);
		}
	}
}

// The soft glow behind the selected tile. Its size pulses, and it grows in
// as the tile grows.
static void drawGlow(void) {
	// how solid the glow is, 0 to 31. Full strength is 75 percent (23 of 31).
	int solid = (glowStrength * 23) >> 12;
	if (solid < 1) {
		return;   // the 3D chip treats 0 as "draw outlines only", so skip it
	}
	// 3.9 units across at most, pulsing between 70 and 100 percent of that
	int pulse = UNITS(0.85) + mulf32(wave(ANGLE_PER_FRAME(4), 0), UNITS(0.15));
	int size = mulf32(mulf32(UNITS(3.9), pulse), UNITS(0.4) + mulf32(glowStrength, UNITS(0.6)));
	int half = size / 2;

	glPolyFmt(POLY_ALPHA(solid) | POLY_CULL_NONE | POLY_ID(GLOW_POLYGON_ID));
	glBindTexture(0, glowTexture);
	glColor(ACCENT_COLOR);   // the white texture takes on this color
	glBegin(GL_QUADS);
	glTexCoord2t16(inttot16(0), inttot16(0));
	vertex(glowX - half, glowY + half, glowZ);
	glTexCoord2t16(inttot16(0), inttot16(GLOW_TEXTURE_SIZE));
	vertex(glowX - half, glowY - half, glowZ);
	glTexCoord2t16(inttot16(GLOW_TEXTURE_SIZE), inttot16(GLOW_TEXTURE_SIZE));
	vertex(glowX + half, glowY - half, glowZ);
	glTexCoord2t16(inttot16(GLOW_TEXTURE_SIZE), inttot16(0));
	vertex(glowX + half, glowY + half, glowZ);
	glEnd();
	glBindTexture(0, 0);
}

// ---------------------------------------------------------------- panels behind the text

// A corner of a flat shape given in screen pixels (0..256 across, 0..192 down).
// drawTextPanels sets the camera up so that 64 steps of the 3D chip's position
// numbers are exactly one pixel.
static void pixelVertex(int x, int y) {
	glVertex3v16(x * 64, y * 64, 0);
}

// Two dark see-through panels in front of everything else, so the text that
// main.cpp draws over the scene is easy to read: a bar across the top, and a
// fade at the bottom behind the game title.
static void drawTextPanels(void) {
	// Step 1: swap the camera for a flat one that maps positions straight to
	// screen pixels: 4 units wide and 3 units tall, top-left corner at 0,0.
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glOrthof32(0, inttof32(4), inttof32(3), 0, inttof32(-1), inttof32(1));
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();

	// Step 2: the header bar, 72 percent solid (22 of 31).
	glPolyFmt(POLY_ALPHA(22) | POLY_CULL_NONE | POLY_ID(HEADER_POLYGON_ID));
	glColor(TEXT_BACKDROP);
	glBegin(GL_QUADS);
	pixelVertex(0, 0);
	pixelVertex(0, HEADER_HEIGHT);
	pixelVertex(SCREEN_W, HEADER_HEIGHT);
	pixelVertex(SCREEN_W, 0);
	glEnd();

	// Step 3: the fade. The texture decides how solid each row is.
	glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(FADE_POLYGON_ID));
	glBindTexture(0, fadeTexture);
	glColor(RGB15(31, 31, 31));
	glBegin(GL_QUADS);
	glTexCoord2t16(inttot16(0), inttot16(0));
	pixelVertex(0, TITLE_AREA_Y);
	glTexCoord2t16(inttot16(0), inttot16(TITLE_AREA_HEIGHT));
	pixelVertex(0, SCREEN_H);
	glTexCoord2t16(inttot16(FADE_TEXTURE_WIDTH), inttot16(TITLE_AREA_HEIGHT));
	pixelVertex(SCREEN_W, SCREEN_H);
	glTexCoord2t16(inttot16(FADE_TEXTURE_WIDTH), inttot16(0));
	pixelVertex(SCREEN_W, TITLE_AREA_Y);
	glEnd();
	glBindTexture(0, 0);
}

// ---------------------------------------------------------------- animation

// Starts turning the wheel from list position 'from' to 'target' over 'frames'
// frames. 'held' is true for a move that comes from holding the D-pad down.
static void startTurn(int from, int target, int frames, bool held) {
	wheelTarget = target;

	// Step 1: already there? Then just stand still on it.
	if (target == from) {
		tweenSet(wheelTween, target);
		wheelPhase = WHEEL_RESTING;
		return;
	}

	// Step 2: which way it turns: +1 = up the list, -1 = down the list.
	wheelDirection = 1;
	if (target < from) {
		wheelDirection = -1;
	}

	// Step 3: turn. A held move goes straight to the slot at a steady speed,
	// because the next move follows right behind it. A single press slows
	// down as it goes, and aims a little past the slot. sceneStep brings it
	// back from there if no other press comes first.
	if (held) {
		tweenStart(wheelTween, from, target, frames, LINEAR);
		wheelPhase = WHEEL_SPINNING;
	} else {
		tweenStart(wheelTween, from, target + wheelDirection * WHEEL_OVERSHOOT, frames, EASE_OUT_CUBIC);
		wheelPhase = WHEEL_TURNING;
	}
}

// Makes this game's tile grow to the selected size.
static void growTile(int gameNumber) {
	// Step 1: if the tile is still shrinking from before, it turns round from
	// where it is. Otherwise it takes a free entry.
	TilePop* pop = findPop(gameNumber);
	if (pop == nullptr) {
		pop = findPop(-1);
	}
	// Step 2: no free entry: take the one whose tile is smallest. That tile
	// snaps back to normal size.
	if (pop == nullptr) {
		pop = &tilePops[0];
		for (int i = 1; i < TILE_POP_COUNT; i++) {
			if (tweenValue(tilePops[i].amount) < tweenValue(pop->amount)) {
				pop = &tilePops[i];
			}
		}
	}
	// Step 3: a new entry starts from a normal tile.
	if (pop->gameNumber != gameNumber) {
		pop->gameNumber = gameNumber;
		tweenSet(pop->amount, 0);
	}
	// Step 4: grow, shooting a little past the selected size and coming back.
	tweenAim(pop->amount, UNITS(1), GROW_FRAMES, EASE_OUT_BACK);
}

void sceneSpinIn(int selectedIndex, int halfStepsAway, int frames) {
	int target = selectedIndex << 12;
	startTurn(target + halfStepsAway * UNITS(0.5), target, frames, false);
}

void sceneStep(const std::vector<int>& visibleGames, int selectedIndex, bool heldRepeat, bool dpadHeld) {
	clockFrames = clockFrames + 1;
	int gameCount = visibleGames.size();

	// Step 1: the wheel. A press turns it to a spot 2.5 degrees past the
	// selected slot, and a turn that nobody interrupts then swings back onto
	// the slot (settles). While the D-pad is held, a new move comes every 6
	// frames and a held turn takes 6 frames, so the wheel spins without a
	// pause. As long as the D-pad is still down, a finished turn waits where
	// it is instead of settling, because the next move may be a few frames
	// away (the first repeat comes 18 frames after the press, and the first
	// turn is over after 12). Only when the D-pad comes up does the wheel make
	// its little run past the slot and settle. That is how only the last
	// step of a held run swings back.
	int target = 0;
	if (gameCount > 0) {
		target = selectedIndex << 12;
	}
	if (target != wheelTarget) {
		// A new game was picked: turn toward it from where the wheel is now.
		int current = tweenValue(wheelTween);
		// When the list wraps around the wheel, the selection can jump from one end
		// of the list to the other. Then the wheel should take the short way round
		// instead of spinning back past every game. Moving the wheel's position by
		// a whole list length shows exactly the same picture (tiles are placed by
		// their number in the list, counted round and round, and the wheel looks
		// the same every 30 degrees), so move it until the selected game is at
		// most half the list away.
		if (gameCount >= WRAP_MIN_GAMES) {
			int listLength = gameCount << 12;
			while (target - current > listLength / 2) {
				current = current + listLength;
			}
			while (current - target > listLength / 2) {
				current = current - listLength;
			}
		}
		int frames = TURN_FRAMES;
		if (heldRepeat) {
			frames = HELD_TURN_FRAMES;
		}
		startTurn(current, target, frames, heldRepeat);
	} else if (wheelPhase == WHEEL_SPINNING && tweenDone(wheelTween) && !dpadHeld) {
		// The held run is over: stop quickly, a little past the slot.
		tweenStart(wheelTween, wheelTarget, wheelTarget + wheelDirection * WHEEL_OVERSHOOT, HELD_STOP_FRAMES, EASE_OUT_CUBIC);
		wheelPhase = WHEEL_TURNING;
	} else if (wheelPhase == WHEEL_TURNING && tweenDone(wheelTween) && !dpadHeld) {
		// The turn is over and the D-pad is up: settle back onto the slot.
		tweenAim(wheelTween, wheelTarget, SETTLE_FRAMES, EASE_IN_OUT_CUBIC);
		wheelPhase = WHEEL_SETTLING;
	} else if (wheelPhase == WHEEL_SETTLING && tweenDone(wheelTween)) {
		wheelPhase = WHEEL_RESTING;
	}
	int wheelBefore = tweenValue(wheelTween);
	tweenStep(wheelTween);
	int wheelTurnThisFrame = mulf32(tweenValue(wheelTween) - wheelBefore, WHEEL_STEP);

	// Step 2: the gondolas swing like pendulums hanging from the wheel.
	// The wheel pushes them whenever it speeds up or slows down: they trail
	// behind when it starts, and swing on forward when it stops.
	int wheelSpeedChange = wheelTurnThisFrame - wheelTurnLastFrame;
	wheelTurnLastFrame = wheelTurnThisFrame;
	gondolaSwingSpeed = gondolaSwingSpeed + mulf32(wheelSpeedChange, SWING_PUSH);
	// the pull back toward hanging straight, and the brake
	gondolaSwingSpeed = gondolaSwingSpeed - mulf32(gondolaSwing, SWING_PULL);
	gondolaSwingSpeed = gondolaSwingSpeed - mulf32(gondolaSwingSpeed, SWING_BRAKE);
	gondolaSwing = gondolaSwing + gondolaSwingSpeed;
	// never past 8 degrees: there the swing stops and turns round
	if (gondolaSwing > SWING_MOST) {
		gondolaSwing = SWING_MOST;
		gondolaSwingSpeed = 0;
	}
	if (gondolaSwing < -SWING_MOST) {
		gondolaSwing = -SWING_MOST;
		gondolaSwingSpeed = 0;
	}
	// once the wheel rests and the swing has nearly died, hang exactly straight
	if (wheelPhase == WHEEL_RESTING && abs(gondolaSwing) < SWING_STILL && abs(gondolaSwingSpeed) < SWING_STILL) {
		gondolaSwing = 0;
		gondolaSwingSpeed = 0;
	}

	// Step 3: a different game got selected (or the tab became empty): the old
	// tiles shrink back and the new one grows.
	int newSelectedGame = -1;
	if (gameCount > 0) {
		newSelectedGame = visibleGames[selectedIndex];
	}
	if (newSelectedGame != selectedGame) {
		for (int i = 0; i < TILE_POP_COUNT; i++) {
			if (tilePops[i].gameNumber != -1 && tilePops[i].amount.to > 0) {
				tweenAim(tilePops[i].amount, 0, SHRINK_FRAMES, EASE_OUT_CUBIC);
			}
		}
		if (newSelectedGame != -1) {
			growTile(newSelectedGame);
		}
		selectedGame = newSelectedGame;
	}
	// Move every grow and shrink forward. A tile that has shrunk all the way
	// is a normal tile again, so its entry is freed.
	for (int i = 0; i < TILE_POP_COUNT; i++) {
		if (tilePops[i].gameNumber == -1) {
			continue;
		}
		tweenStep(tilePops[i].amount);
		if (tweenDone(tilePops[i].amount) && tweenValue(tilePops[i].amount) == 0) {
			tilePops[i].gameNumber = -1;
		}
	}

	// Step 4: the selected tile's launch and return moves.
	tweenStep(tileDip);
	tweenStep(launchFly);

	// Step 5: the fireworks.
	updateFireworks();
}

// The launch moves start from wherever the tile is right now, so nothing jumps
// when a launch starts while the tile is still going home from one called off.
void sceneTileDip(void) {
	tweenAim(tileDip, UNITS(1), DIP_FRAMES, EASE_OUT_CUBIC);
}

void sceneTileFly(void) {
	tweenAim(launchFly, UNITS(1), FLY_FRAMES, EASE_IN_CUBIC);
}

void sceneTileHome(void) {
	tweenAim(tileDip, 0, HOME_FRAMES, EASE_OUT_CUBIC);
	tweenAim(launchFly, 0, HOME_FRAMES, EASE_OUT_CUBIC);
}

void sceneArrive(const std::vector<int>& visibleGames, int selectedIndex) {
	int gameCount = visibleGames.size();

	// Step 1: the wheel stands still on the selected game (the same spot
	// sceneStep aims for), and nothing is swinging.
	int target = 0;
	if (gameCount > 0) {
		target = selectedIndex << 12;
	}
	wheelTarget = target;
	tweenSet(wheelTween, target);
	wheelPhase = WHEEL_RESTING;
	wheelTurnLastFrame = 0;
	gondolaSwing = 0;
	gondolaSwingSpeed = 0;

	// Step 2: no tile is growing or shrinking. The selected game's tile is
	// already fully selected, and selectedGame says so, so sceneStep does not
	// see a new selection and grow it again.
	for (int i = 0; i < TILE_POP_COUNT; i++) {
		tilePops[i].gameNumber = -1;
	}
	selectedGame = -1;
	if (gameCount > 0) {
		selectedGame = visibleGames[selectedIndex];
		tilePops[0].gameNumber = selectedGame;
		tweenSet(tilePops[0].amount, UNITS(1));
	}

	// Step 3: the selected tile starts a little small and a little far away.
	tweenSet(tileDip, ARRIVE_DIP);
}

void sceneTilePop(void) {
	tweenAim(tileDip, 0, ARRIVE_POP_FRAMES, EASE_OUT_BACK);
}

void sceneSwingGondolas(void) {
	gondolaSwing = ARRIVE_SWING;
	gondolaSwingSpeed = 0;
}

// ---------------------------------------------------------------- one frame

void sceneDraw(const std::vector<int>& visibleGames) {
	iconMadeThisFrame = false;

	// Step 1: the camera. A lens with a 40 degree view angle...
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	gluPerspectivef32(CAMERA_VIEW_ANGLE, floattof32(256.0 / 192.0), UNITS(1), UNITS(24));
	// ...standing 10 units back. The scale by 4 undoes the quarter-size
	// positions that vertex() and moveOrigin() send.
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();
	glTranslatef32(0, 0, -CAMERA_DISTANCE);
	glScalef32(inttof32(4), inttof32(4), inttof32(4));

	// Step 2: solid shapes. Nothing see-through, and both sides of every shape are drawn.
	glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(0));
	glBindTexture(0, 0);

	drawSky();
	drawStars();
	drawFireworks();
	drawGroundAndTents();
	// the wheel turns by one slot for every game the list moves
	drawWheel(-mulf32(tweenValue(wheelTween), WHEEL_STEP));
	drawTiles(visibleGames);

	// Step 3: see-through shapes. The 3D chip draws these after all the solid
	// ones, in the order they are sent.
	drawGlow();
	drawTextPanels();

	// Step 4: hand the finished frame to the 3D chip. It shows up at the next screen refresh.
	glFlush(GL_TRANS_MANUALSORT);
}
