// Zach Jake Menu - the 3D picture on the top screen, in both looks (skins).
//
// Night Park: a night sky, tents, fireworks, and a Ferris wheel whose gondolas
// are the game icons.
// Big Picture: a blue sky with faint slanted light bars and small rising
// squares, and a row of covers (the game icons) standing on a floor line. The
// selected cover stands big in the middle, facing the camera. The ones next
// to it are turned to face the middle and stand further back, and under each
// cover is a faded upside-down copy of its icon, as if the floor were shiny.
//
// Both looks use the same list position, the same moves and the same timings.
// Only where a tile is placed (round the wheel, or along the row) and the
// scenery around it are different. skin() from skin.h says which look is in use.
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
// The wheel's turn, the tiles growing and shrinking, the selected tile's
// launch and return moves, and the boot splash are tweens from ease.h.
// Their timings come from docs/feel.md.
//
// The boot splash uses the same scene: a dark veil hangs over the scenery, 13
// lights come on one by one in front of it (the wheel's bulbs, or dashes along
// the floor line), and the "ZACH JAKE MENU" logo sits in front of everything.
// At the end the veil lifts and the game tiles drop into place.
#include "scene.h"
#include <nds.h>
#include <stdlib.h>
#include <string.h>
#include "ease.h"
#include "gfx.h"
#include "library.h"
#include "skin.h"

#define UNITS(x) floattof32(x)
#define DEGREES(x) degreesToAngle(x)
#define FULL_TURN 32768
// An angle written in radians, the way the prototype writes its small swings.
#define RADIANS(x) ((int)((x) * FULL_TURN / (2 * 3.14159265)))
// The prototype writes its wobbles as sin(time * speed), with speed in radians
// per second. This turns that speed into "angle added per frame".
#define ANGLE_PER_FRAME(speed) ((int)((speed) * FULL_TURN / (2 * 3.14159265) / 60 + 0.5))

// ---------------------------------------------------------------- colors

// The colors both looks have (the selected frame, the dim frames, the logo,
// the veil...) come from skin(). These are the colors of each look's scenery.

// Night Park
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
static const u16 HUB_COLOR = col(255, 201, 74);          // #ffc94a
static const u16 FIREWORK_COLORS[4] = {
	col(255, 93, 143),   // pink   #ff5d8f
	col(255, 201, 74),   // yellow #ffc94a
	col(110, 231, 255),  // cyan   #6ee7ff
	col(182, 255, 110),  // green  #b6ff6e
};

// Big Picture (its floor line uses the skin's accent color)
static const u16 BIG_SKY_TOP_COLOR = col(7, 26, 51);         // #071a33
static const u16 BIG_SKY_BOTTOM_COLOR = col(18, 74, 107);    // #124a6b
static const u16 LIGHT_BAR_COLOR = col(111, 214, 255);       // #6fd6ff
static const u16 RISING_SQUARE_COLOR = col(159, 230, 255);   // #9fe6ff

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
// Only tiles less than 4 steps from the selected spot can be on screen on the
// wheel. In the row, a cover 4 steps away still shows a few pixels at the
// edge of the screen, so the row goes half a step further (see drawTiles).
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

// Big Picture's row of covers. The covers stand on a floor line, 1 unit below
// the middle of the screen. The selected cover stands 0.8 units in front of
// the middle and grows to 2.1 times a normal cover. Over the first step to
// each side, a cover moves 2.3 units out, steps 2 units back, and turns 0.95
// radians (about 54 degrees) to face the middle. Covers further out just
// line up 1.15 units apart.
static const int FLOOR_Y = UNITS(-1.0);
static const int ROW_SELECTED_Z = UNITS(0.8);
static const int SELECTED_COVER_GROWTH = UNITS(1.1);   // added to the normal size of 1
static const int ROW_FIRST_STEP = UNITS(2.3);
static const int ROW_STEP_BACK = UNITS(2.0);
static const int ROW_TURN = RADIANS(0.95);
static const int ROW_SPACING = UNITS(1.15);
// How solid the reflections under the covers are: 7 of 31 is 22 percent.
static const int REFLECTION_SOLID = 7;
// The floor line: 11 units wide and very thin, in the accent color, 60
// percent solid (19 of 31), just behind the selected cover.
static const int FLOOR_Z = UNITS(-0.5);
static const int FLOOR_WIDTH = UNITS(11);
static const int FLOOR_HEIGHT = UNITS(0.04);
static const int FLOOR_SOLID = 19;

// Big Picture's scenery. 5 faint light bars, slanted, drifting slowly to the
// right. Each is 7 percent solid (2 of 31) and moves half a unit a second.
// Past x = 15 a bar jumps back to x = -15, which is off screen on both sides.
static const int LIGHT_BAR_COUNT = 5;
static const int LIGHT_BAR_WIDTH = UNITS(2.2);
static const int LIGHT_BAR_HEIGHT = UNITS(26);
static const int LIGHT_BAR_TILT = RADIANS(-0.5);
static const int LIGHT_BAR_Z = UNITS(-7);
static const int LIGHT_BAR_SOLID = 2;
static const int LIGHT_BAR_SPEED = UNITS(0.5);   // units per second
// 18 small squares rising slowly, half see-through (15 of 31). Each one has
// its own speed. Past y = 5 a square jumps back to y = -5.
static const int RISING_SQUARE_COUNT = 18;
static const int RISING_SQUARE_SIZE = UNITS(0.14);
static const int RISING_SQUARE_SOLID = 15;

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

// The boot splash (docs/feel.md, "4. Boot splash"). main.cpp says when each
// part starts.
// Splash frames 0 to 24: the "ZACH JAKE" logo pops in from 0.8 of its size to
// full size, with ease-out back.
static const int LOGO_START_SIZE = UNITS(0.8);
static const int LOGO_POP_FRAMES = 24;
// The word "MENU" under it fades in this quickly.
static const int MENU_WORD_FADE_FRAMES = 8;
// Each word is a 256x32 picture, as wide as the screen. These are the screen
// rows their middles sit on. At full size "ZACH JAKE" covers rows 48 to 79.
// Both words sit inside the wheel, clear of the bulbs along its bottom rim
// (and in Big Picture, above the floor line at row 121).
static const int LOGO_MIDDLE_Y = 64;
static const int MENU_WORD_MIDDLE_Y = 88;
// Extra pixels between the letters, so the words read as a logo.
static const int LOGO_LETTER_GAP = 2;
static const int MENU_WORD_LETTER_GAP = 4;
// How solid the dark veil over the scenery is during the splash (21 of 31 is
// about 68 percent).
static const int VEIL_SOLID = 21;
// In Big Picture the veil hangs 2 units behind the middle: behind every cover,
// so the covers drop in at full brightness while it lifts (like the gondolas
// in Night Park), and in front of the light bars and rising squares.
static const int BIG_PICTURE_VEIL_Z = UNITS(-2);
// Hand off frame 0: the logo fades out, and the veil lifts.
static const int LOGO_FADE_FRAMES = 8;
static const int VEIL_LIFT_FRAMES = 18;
// During the splash, the bulbs on the lower half of the wheel light up one by
// one: from 90 degrees left of the bottom to 90 degrees right, 13 bulbs.
static const int SPLASH_BULB_COUNT = 13;
// In Big Picture, 13 dashes along the floor line light up instead, from left
// to right. They are 0.74 units apart, middle to middle.
static const int FLOOR_DASH_WIDTH = UNITS(0.6);
static const int FLOOR_DASH_HEIGHT = UNITS(0.12);
static const int FLOOR_DASH_SPACING = UNITS(0.74);
// Hand off frame 4: the tiles drop into place, one starting every 2 frames.
// Each drop takes 14 frames and starts 5.5 units above the tile's place, which
// is above the top of the screen.
static const int DROP_GAP_FRAMES = 2;
static const int DROP_FRAMES = 14;
static const int DROP_HEIGHT = UNITS(5.5);
// The last tile to drop is the 9th (4 on each side of the selected one), so
// every drop is over this many frames after the first one starts.
static const int DROP_TOTAL_FRAMES = TILES_EACH_SIDE * 2 * DROP_GAP_FRAMES + DROP_FRAMES;
// Hand off frame 10: the dark panels behind the text fade in.
static const int PANELS_FADE_FRAMES = 18;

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
static const int VEIL_POLYGON_ID = 4;
static const int LOGO_POLYGON_ID = 5;            // both words of the logo (they never overlap)
static const int LIGHT_BAR_POLYGON_ID = 6;       // all five light bars (they never overlap)
static const int RISING_SQUARE_POLYGON_ID = 7;
static const int FLOOR_POLYGON_ID = 8;
// Two reflections next to each other can overlap while the row moves, so
// every other one (by its place in the list) uses the second number.
static const int REFLECTION_POLYGON_ID = 9;
static const int REFLECTION_ODD_POLYGON_ID = 10;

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

// The boot splash. When the menu comes back from a game there is no splash,
// and all of these sit on "nothing to show" (no veil, no logo, panels and
// tiles shown, no splash lights).
// How solid the dark veil over the scenery is (0 to 31).
static Tween veilSolid;
// The logo's size (4096 = full size), and how solid each of its two words
// is (0 to 31).
static Tween logoSize;
static Tween logoSolid;
static Tween menuWordSolid;
// How far the dark panels behind the text have faded in: 0 = gone, 4096 = fully there.
static Tween textPanelsShown;
// How many of the splash's 13 lights are lit (the bulbs on the lower half of
// the wheel, or the dashes along the floor line), or -1 for "no splash lights,
// show the wheel's bulbs and the floor line as usual".
static int splashLitBulbs = -1;
// True while the game tiles are not drawn (until they drop into place).
static bool tilesHidden = false;
// Frames since the tiles started dropping into place, or -1 when no drop
// is going on. 'dropCenter' is the list position of the tile that drops first.
static int dropFrame = -1;
static int dropCenter = 0;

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

// Big Picture's light bars: where each one is across the sky.
static int lightBarX[LIGHT_BAR_COUNT];

struct RisingSquare {
	int x;
	int y;
	int z;
	int speed;        // units per second, upward
};
static RisingSquare risingSquares[RISING_SQUARE_COUNT];

// Where a game tile goes this frame, how big it is, and how it is turned.
struct TilePlace {
	int x;
	int y;
	int z;
	int size;         // 4096 = normal size
	int turn;         // a gondola: how far it swings (about the top of its hanger bar).
	                  // a cover: how far it is turned about the up-and-down axis.
};

// Big Picture: the reflections to draw this frame. They are see-through, so
// they have to be drawn after every solid shape: drawTiles writes down each
// cover's reflection here, and drawReflections draws them later.
struct Reflection {
	TilePlace place;  // the cover's place: the reflection turns and grows with it
	int iconTexture;
	int brightness;   // 0 (black) to 31 (full), the same as the cover's
	int solid;        // 1 to 31
	int polygonId;
};
static Reflection reflections[TILES_EACH_SIDE * 2 + 1];   // one per tile drawTiles can draw
static int reflectionCount = 0;

static int fadeTexture;
static int glowTexture;
// The two words of the splash logo, "ZACH JAKE" and "MENU".
static int logoTexture;
static int menuWordTexture;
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

// Paints one word of the splash logo into its 256x32 texture (reserved by
// sceneInit): the word in the middle, with 'letterGap' extra pixels between
// its letters, and see-through everywhere else.
static void makeWordTexture(int texture, const char* word, FontSize font, u16 color, int letterGap) {
	// Step 1: clear the 256x32 scratch canvas. The smooth edges of the letters
	// get mixed toward the veil's color, because that is what shows behind them.
	fillRect(ROW, 0, 0, ROW_CANVAS_WIDTH, ROW_CANVAS_HEIGHT, SEE_THROUGH);
	setTextBackdrop(ROW, skin().veil);

	// Step 2: where the word starts, so it sits in the middle both ways.
	int letterCount = strlen(word);
	int wordWidth = textWidth(word, font) + letterGap * (letterCount - 1);
	int x = (ROW_CANVAS_WIDTH - wordWidth) / 2;
	int y = (ROW_CANVAS_HEIGHT - fontHeight(font)) / 2;

	// Step 3: draw it one letter at a time, with the gap after each letter.
	for (int i = 0; i < letterCount; i++) {
		char letter[2] = {word[i], 0};
		int letterWidth = drawText(ROW, x, y, letter, font, color);
		x = x + letterWidth + letterGap;
	}

	// Step 4: copy the canvas into the texture. Same format as the icons:
	// 15-bit color, and a top bit that says whether the pixel is see-through.
	glBindTexture(0, texture);
	glTexImage2D(0, 0, GL_RGBA, TEXTURE_SIZE_256, TEXTURE_SIZE_32, 0, TEXGEN_OFF, gfxBuffer(ROW));
	glBindTexture(0, 0);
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
	// The same for the logo's two words. sceneSkinChanged paints them, in the
	// colors of the look in use.
	glGenTextures(1, &logoTexture);
	glBindTexture(0, logoTexture);
	glTexImage2D(0, 0, GL_RGBA, TEXTURE_SIZE_256, TEXTURE_SIZE_32, 0, TEXGEN_OFF, NULL);
	glGenTextures(1, &menuWordTexture);
	glBindTexture(0, menuWordTexture);
	glTexImage2D(0, 0, GL_RGBA, TEXTURE_SIZE_256, TEXTURE_SIZE_32, 0, TEXGEN_OFF, NULL);
	// No tile is growing or shrinking yet.
	for (int i = 0; i < TILE_POP_COUNT; i++) {
		tilePops[i].gameNumber = -1;
	}
	makeGlowTexture();
	makeFadeTexture();
	glBindTexture(0, 0);

	// The panels behind the text are fully there, unless the splash takes them away.
	tweenSet(textPanelsShown, UNITS(1));
}

// Forgets which game icons are in the icon textures, so each one gets made
// again the next time it is drawn.
static void forgetIconTextures(void) {
	for (int i = 0; i < ICON_SLOT_COUNT; i++) {
		iconSlots[i].gameNumber = -1;
	}
}

void sceneForgetIcons(void) {
	forgetIconTextures();
	// The grow and shrink entries are kept by game number too, so they go as well.
	for (int i = 0; i < TILE_POP_COUNT; i++) {
		tilePops[i].gameNumber = -1;
	}
	selectedGame = -1;
}

void sceneSkinChanged(void) {
	// Step 1: paint the logo's two words again, in the new look's colors:
	// "ZACH JAKE" in the accent color, "MENU" in the text color.
	makeWordTexture(logoTexture, "ZACH JAKE", BIG, skin().accent, LOGO_LETTER_GAP);
	makeWordTexture(menuWordTexture, "MENU", SMALL, skin().text, MENU_WORD_LETTER_GAP);

	// Step 2: the icon textures have the old look's dark color baked in where
	// an icon is see-through, so they get made again, one per frame as usual.
	// Which game is selected, and which tiles are grown, stays as it is.
	forgetIconTextures();

	// Step 3: Big Picture's scenery goes to its starting places. The light bars
	// stand 6 units apart, and the rising squares get scattered over the sky,
	// each with its own speed (0.2 to 0.7 units a second).
	for (int bar = 0; bar < LIGHT_BAR_COUNT; bar++) {
		lightBarX[bar] = UNITS(-12) + bar * UNITS(6);
	}
	for (int i = 0; i < RISING_SQUARE_COUNT; i++) {
		risingSquares[i].x = randomUnits(UNITS(14)) - UNITS(7);
		risingSquares[i].y = randomUnits(UNITS(9)) - UNITS(4.5);
		risingSquares[i].z = UNITS(-5) - randomUnits(UNITS(1));
		risingSquares[i].speed = UNITS(0.2) + randomUnits(UNITS(0.5));
	}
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
	fillRect(ICON, 0, 0, ICON_SIZE, ICON_SIZE, skin().iconBack);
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

static void drawSky(u16 topColor, u16 bottomColor) {
	// One big rectangle far in the back. Its top corners are one color and its
	// bottom corners another, and the 3D chip blends the colors in between.
	int halfWidth = UNITS(15);
	int halfHeight = UNITS(10);
	int z = UNITS(-8);
	glBegin(GL_QUADS);
	glColor(topColor);
	vertex(-halfWidth, halfHeight, z);
	glColor(bottomColor);
	vertex(-halfWidth, -halfHeight, z);
	vertex(halfWidth, -halfHeight, z);
	glColor(topColor);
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

// During the splash: is the bulb at this angle on the screen lit?
// 'screenAngle' is where the bulb is right now, counted from the bottom of the
// wheel (negative = the left side, positive = the right side).
// The bulbs on the lower half of the wheel are numbered 0 (90 degrees left of
// the bottom) to 12 (90 degrees right), and the first 'splashLitBulbs' of them are lit.
static bool splashBulbLit(int screenAngle) {
	// Step 1: bring the angle into -half a turn to +half a turn. The wheel may
	// have turned many times, either way, so the angle can be anything.
	// (A remainder keeps the sign of the number it came from.)
	screenAngle = screenAngle % FULL_TURN;
	if (screenAngle < -FULL_TURN / 2) {
		screenAngle = screenAngle + FULL_TURN;
	}
	if (screenAngle >= FULL_TURN / 2) {
		screenAngle = screenAngle - FULL_TURN;
	}

	// Step 2: its number, counted in bulb places (15 degrees each) from 90
	// degrees left of the bottom, rounded to the nearest place. Bulbs further
	// round than that are on the upper half, and stay off.
	int bulbSpacing = WHEEL_STEP / 2;
	int fromLeftEnd = screenAngle + DEGREES(90) + bulbSpacing / 2;
	if (fromLeftEnd < 0) {
		return false;
	}
	int bulbNumber = fromLeftEnd / bulbSpacing;
	if (bulbNumber >= SPLASH_BULB_COUNT) {
		return false;
	}

	// Step 3: they light up in that order.
	return bulbNumber < splashLitBulbs;
}

// The wheel: two rims, 12 spokes, a hub and 24 light bulbs.
// 'turnAngle' is how far the whole wheel is turned.
static void drawWheel(int turnAngle) {
	glPushMatrix();
	moveOrigin(0, WHEEL_CENTER_Y, WHEEL_Z);
	glRotateZi(turnAngle);

	// The parts sit at slightly different depths so the 3D chip always
	// knows which one is in front: spokes, then rims, then hub, then bulbs.
	// During the splash the dark veil goes between the hub and the bulbs
	// (0.1 units in front of the rims), so the bulbs shine through it.
	int spokeZ = UNITS(-0.05);
	int rimZ = 0;
	int hubZ = UNITS(0.05);
	int bulbZ = UNITS(0.15);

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
		             hubZ, HUB_COLOR);
	}

	// bulbs: two per slot, sitting on the outer rim. Every other bulb is lit,
	// and the lit ones swap twice a second. During the splash they light up
	// one by one instead.
	int litOnes = (clockFrames / 30) % 2;
	for (int bulb = 0; bulb < WHEEL_SLOTS * 2; bulb++) {
		int angle = bulb * WHEEL_STEP / 2;
		int x = mulf32(WHEEL_RADIUS, sinLerp(angle));
		int y = -mulf32(WHEEL_RADIUS, cosLerp(angle));
		bool lit = (bulb % 2 == litOnes);
		if (splashLitBulbs >= 0) {
			lit = splashBulbLit(angle + turnAngle);
		}
		u16 color = BULB_DARK_COLOR;
		if (lit) {
			color = BULB_LIT_COLOR;
		}
		drawQuad(x, y, bulbZ, UNITS(0.16), UNITS(0.16), color);
	}

	glPopMatrix(1);
}

// ---------------------------------------------------------------- Big Picture scenery

// Moves the light bars and the rising squares forward by one frame.
static void updateBigPictureScenery(void) {
	// The light bars drift to the right. Past x = 15 a bar jumps back to x = -15.
	for (int bar = 0; bar < LIGHT_BAR_COUNT; bar++) {
		lightBarX[bar] = lightBarX[bar] + LIGHT_BAR_SPEED / 60;
		if (lightBarX[bar] > UNITS(15)) {
			lightBarX[bar] = UNITS(-15);
		}
	}
	// The squares rise. Past y = 5 a square jumps back to y = -5.
	for (int i = 0; i < RISING_SQUARE_COUNT; i++) {
		risingSquares[i].y = risingSquares[i].y + risingSquares[i].speed / 60;
		if (risingSquares[i].y > UNITS(5)) {
			risingSquares[i].y = UNITS(-5);
		}
	}
}

// The faint slanted light bars, far in the back. They are see-through.
static void drawLightBars(void) {
	glPolyFmt(POLY_ALPHA(LIGHT_BAR_SOLID) | POLY_CULL_NONE | POLY_ID(LIGHT_BAR_POLYGON_ID));
	for (int bar = 0; bar < LIGHT_BAR_COUNT; bar++) {
		glPushMatrix();
		// Each bar stands 0.1 units in front of the one before it, and is
		// slanted by turning it about its middle.
		moveOrigin(lightBarX[bar], 0, LIGHT_BAR_Z + bar * UNITS(0.1));
		glRotateZi(LIGHT_BAR_TILT);
		drawQuad(0, 0, 0, LIGHT_BAR_WIDTH, LIGHT_BAR_HEIGHT, LIGHT_BAR_COLOR);
		glPopMatrix(1);
	}
}

// The small rising squares, in front of the light bars. They are see-through.
static void drawRisingSquares(void) {
	glPolyFmt(POLY_ALPHA(RISING_SQUARE_SOLID) | POLY_CULL_NONE | POLY_ID(RISING_SQUARE_POLYGON_ID));
	for (int i = 0; i < RISING_SQUARE_COUNT; i++) {
		drawQuad(risingSquares[i].x, risingSquares[i].y, risingSquares[i].z, RISING_SQUARE_SIZE, RISING_SQUARE_SIZE, RISING_SQUARE_COLOR);
	}
}

// The floor line during the splash, in place of the wheel's bulbs. These are
// solid shapes in front of the veil, so they shine through it at full
// brightness, like the bulbs do.
static void drawSplashFloor(void) {
	// Step 1: while the splash shows, the floor line is 13 dashes in a row,
	// with the row's middle at x = 0. They light up one by one from the left.
	if (splashLitBulbs >= 0) {
		for (int dash = 0; dash < SPLASH_BULB_COUNT; dash++) {
			int x = (dash - SPLASH_BULB_COUNT / 2) * FLOOR_DASH_SPACING;
			u16 color = skin().dimFrame;
			if (dash < splashLitBulbs) {
				color = skin().accent;
			}
			drawQuad(x, FLOOR_Y, FLOOR_Z, FLOOR_DASH_WIDTH, FLOOR_DASH_HEIGHT, color);
		}
		return;
	}

	// Step 2: after the splash, while the veil lifts, it is one solid line that
	// thins from the dashes' height down to the floor line's, in step with the veil.
	int veil = tweenValue(veilSolid);
	if (veil > 0) {
		int height = FLOOR_HEIGHT + (FLOOR_DASH_HEIGHT - FLOOR_HEIGHT) * veil / VEIL_SOLID;
		drawQuad(0, FLOOR_Y, FLOOR_Z, FLOOR_WIDTH, height, skin().accent);
	}
}

// The normal floor line, see-through. Not while the splash or its veil is
// there: drawSplashFloor draws the floor line then.
static void drawFloorLine(void) {
	if (splashLitBulbs >= 0 || tweenValue(veilSolid) > 0) {
		return;
	}
	glPolyFmt(POLY_ALPHA(FLOOR_SOLID) | POLY_CULL_NONE | POLY_ID(FLOOR_POLYGON_ID));
	drawQuad(0, FLOOR_Y, FLOOR_Z, FLOOR_WIDTH, FLOOR_HEIGHT, skin().accent);
}

// ---------------------------------------------------------------- game tiles

// A game's icon picture, stretched over a square 1.14 units wide whose middle
// is at (0, middleY). 'upsideDown' flips the picture top to bottom, for the
// reflections. The color set before this tints the picture (white shows it as it is).
static void drawIconPicture(int iconTexture, int middleY, bool upsideDown) {
	// Step 1: which row of the picture goes along the top edge, and which along the bottom edge.
	int topRow = 0;
	int bottomRow = ICON_SIZE;
	if (upsideDown) {
		topRow = ICON_SIZE;
		bottomRow = 0;
	}
	// Step 2: the square, with the picture's corners pinned to its corners.
	int half = TILE_ICON_SIZE / 2;
	glBindTexture(0, iconTexture);
	glBegin(GL_QUADS);
	glTexCoord2t16(inttot16(0), inttot16(topRow));
	vertex(-half, middleY + half, 0);
	glTexCoord2t16(inttot16(0), inttot16(bottomRow));
	vertex(-half, middleY - half, 0);
	glTexCoord2t16(inttot16(ICON_SIZE), inttot16(bottomRow));
	vertex(half, middleY - half, 0);
	glTexCoord2t16(inttot16(ICON_SIZE), inttot16(topRow));
	vertex(half, middleY + half, 0);
	glEnd();
	glBindTexture(0, 0);
}

// A tile's colored frame with the game icon on it, with its middle on the
// drawing origin. 'brightness' is 0 (black) to 31 (full).
static void drawFrameAndIcon(int iconTexture, u16 frameColor, int brightness) {
	// the frame, just behind the icon
	drawQuad(0, 0, UNITS(-0.05), TILE_SIZE, TILE_SIZE, frameColor);
	// the icon. If the picture is not ready yet, draw a plain dark square for now.
	if (iconTexture == 0) {
		drawQuad(0, 0, 0, TILE_ICON_SIZE, TILE_ICON_SIZE, skin().iconBack);
	} else {
		glColor(RGB15(brightness, brightness, brightness));
		drawIconPicture(iconTexture, 0, false);
	}
}

// Night Park: one gondola, a hanger bar above a tile.
// 'place.turn' tilts the whole gondola like a pendulum, turning it about the
// top end of its hanger bar.
static void drawGondola(const TilePlace& place, int iconTexture, u16 frameColor, int brightness) {
	glPushMatrix();
	// Step 1: move to the middle of the tile.
	moveOrigin(place.x, place.y, place.z);
	// Step 2: tilt it about the top of its hanger bar: move up to that point,
	// turn, and move back down. With no tilt the two moves cancel out.
	int pivotY = mulf32(TILE_SIZE / 2 + HANGER_LENGTH, place.size);
	moveOrigin(0, pivotY, 0);
	glRotateZi(place.turn);
	moveOrigin(0, -pivotY, 0);
	// Step 3: grow or shrink it.
	glScalef32(place.size, place.size, UNITS(1));

	// Step 4: the bar the gondola hangs from, just behind the frame, then the tile.
	drawQuad(0, TILE_SIZE / 2 + HANGER_LENGTH / 2, UNITS(-0.1), UNITS(0.08), HANGER_LENGTH, HANGER_COLOR);
	drawFrameAndIcon(iconTexture, frameColor, brightness);

	glPopMatrix(1);
}

// Big Picture: moves the drawing origin to the middle of a cover, turned and
// grown like the cover. The cover and its reflection are both drawn from here.
static void moveToCover(const TilePlace& place) {
	moveOrigin(place.x, place.y, place.z);
	glRotateYi(place.turn);
	glScalef32(place.size, place.size, UNITS(1));
}

// Big Picture: one cover, a tile turned about the up-and-down axis by 'place.turn'.
static void drawCover(const TilePlace& place, int iconTexture, u16 frameColor, int brightness) {
	glPushMatrix();
	moveToCover(place);
	drawFrameAndIcon(iconTexture, frameColor, brightness);
	glPopMatrix(1);
}

// Big Picture: the faded upside-down copies of the covers' icons, as if the
// floor were shiny. Each one is drawn in its cover's own turned and grown
// space, with its middle one frame size (1.3 units) below the cover's middle.
// That mirrors the icon across the cover's bottom edge, which stands on the
// floor line. They are see-through, so drawTiles wrote them down for later.
static void drawReflections(void) {
	for (int i = 0; i < reflectionCount; i++) {
		int brightness = reflections[i].brightness;
		glPolyFmt(POLY_ALPHA(reflections[i].solid) | POLY_CULL_NONE | POLY_ID(reflections[i].polygonId));
		glPushMatrix();
		moveToCover(reflections[i].place);
		glColor(RGB15(brightness, brightness, brightness));
		drawIconPicture(reflections[i].iconTexture, -TILE_SIZE, true);
		glPopMatrix(1);
	}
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

// When the tiles drop into place at the end of the splash: how far along
// this tile's drop is, 0 = just starting high above its place, 4096 = landed
// (a little more for a moment, because the drop bounces a little past its place).
// Returns -1 if its turn has not come yet.
// 'fromCenter' is how many places the tile is from the one that drops first.
static int dropProgress(int fromCenter) {
	// Step 1: no drop going on, or the tile is too far out to drop: it is in place.
	if (dropFrame < 0 || abs(fromCenter) > TILES_EACH_SIDE) {
		return UNITS(1);
	}
	// Step 2: its turn. The middle one goes first, then the ones next to it,
	// left and right in turns: 0, -1, +1, -2, +2, and so on.
	int turn = fromCenter * 2;
	if (fromCenter < 0) {
		turn = -fromCenter * 2 - 1;
	}
	// Step 3: each turn starts 2 frames after the one before.
	int framesIntoDrop = dropFrame - turn * DROP_GAP_FRAMES;
	if (framesIntoDrop < 0) {
		return -1;
	}
	// Step 4: how far along it is. Ease-out back alone goes 10 percent past
	// the end, and on a 5.5 unit drop that is a big bounce (the selected tile
	// went 14 pixels below its place). A plain ease-out does not go past at
	// all. So mix them, 3 parts ease-out back to 1 part plain ease-out: the
	// selected tile now goes 7 pixels below its place.
	int progress = framesIntoDrop * UNITS(1) / DROP_FRAMES;
	return (ease(EASE_OUT_BACK, progress) * 3 + ease(EASE_OUT_CUBIC, progress)) / 4;
}

// Night Park: where a tile goes on the Ferris wheel. 'offset' is how far it is
// from the bottom of the wheel, in list positions (4096 = one game). 'amount'
// and 'shown' say how selected it is (see drawTiles), and 'index' is its entry
// in the list.
static TilePlace placeOnWheel(int offset, int amount, int shown, int index) {
	TilePlace place;
	// Step 1: its place on the wheel. Angle 0 is the bottom, where the selected gondola sits.
	int angle = mulf32(offset, WHEEL_STEP);
	place.x = mulf32(WHEEL_RADIUS, sinLerp(angle));
	place.y = WHEEL_CENTER_Y - mulf32(WHEEL_RADIUS, cosLerp(angle));

	// Step 2: the selected one comes toward the camera, grows by 70 percent,
	// and bobs gently up and down
	place.z = mulf32(amount, SELECTED_FORWARD);
	place.size = UNITS(1) + mulf32(amount, SELECTED_GROWTH);
	int bob = mulf32(wave(ANGLE_PER_FRAME(2.4), 0), UNITS(0.06));
	place.y = place.y + mulf32(shown, bob);

	// Step 3: all gondolas swing together when the wheel moves. The others also
	// sway a little all the time, each one out of step with its neighbors.
	int sway = mulf32(wave(ANGLE_PER_FRAME(1.7), index * RADIANS(1)), RADIANS(0.04));
	place.turn = gondolaSwing + mulf32(sway, UNITS(1) - shown);
	return place;
}

// Big Picture: where a cover goes in the row on the floor. 'offset' and
// 'amount' are the same as for placeOnWheel. The covers stand still: no bob,
// no swing.
static TilePlace placeInRow(int offset, int amount) {
	TilePlace place;
	// Step 1: 'bend' is the offset, kept between -1 and 1 game. Over that first
	// step to each side, a cover moves out, steps back and turns to face the
	// middle. Past it, the covers just line up.
	int bend = offset;
	if (bend > UNITS(1)) {
		bend = UNITS(1);
	}
	if (bend < -UNITS(1)) {
		bend = -UNITS(1);
	}
	place.x = mulf32(bend, ROW_FIRST_STEP) + mulf32(offset - bend, ROW_SPACING);
	place.z = ROW_SELECTED_Z - mulf32(abs(bend), ROW_STEP_BACK);
	place.turn = -mulf32(bend, ROW_TURN);

	// Step 2: the selected one grows by 110 percent.
	place.size = UNITS(1) + mulf32(amount, SELECTED_COVER_GROWTH);

	// Step 3: its bottom edge stands on the floor line, however big it is.
	place.y = FLOOR_Y + mulf32(TILE_SIZE / 2, place.size);
	return place;
}

// Places every tile that can be on screen (round the wheel, or along the
// row), and works out where the glow goes. In Big Picture it also writes down
// the covers' reflections for drawReflections.
static void drawTiles(const std::vector<int>& visibleGames) {
	glowStrength = 0;
	reflectionCount = 0;
	int gameCount = visibleGames.size();
	if (gameCount == 0) {
		return;
	}
	bool bigPicture = (skinNumber() == BIG_PICTURE);
	// the list position at the selected spot right now (the bottom of the
	// wheel, or the middle of the row), and the whole-number list position
	// nearest to it
	int wheelPos = tweenValue(wheelTween);
	int nearest = (wheelPos + UNITS(0.5)) >> 12;
	// how far the selected tile is dipped back and flown forward (both 0 when
	// no game is starting and the menu is not coming back from one)
	int dip = tweenValue(tileDip);
	int fly = tweenValue(launchFly);
	// How far from the selected spot a tile can be and still get drawn. On the
	// wheel a tile 4 steps away is above the screen. In the row a cover 4 steps
	// away still shows a few pixels at the edge, and one 4.3 steps away is gone,
	// so the row goes half a step further. That is as far as this loop reaches.
	int farthest = UNITS(TILES_EACH_SIDE);
	if (bigPicture) {
		farthest = UNITS(TILES_EACH_SIDE) + UNITS(0.5);
	}

	for (int step = -TILES_EACH_SIDE; step <= TILES_EACH_SIDE; step++) {
		// Step 1: which game sits at this spot?
		int listPosition = nearest + step;
		int index = listPosition;
		if (gameCount >= WRAP_MIN_GAMES) {
			// wrap around: one past the last game is the first game again
			index = index % gameCount;
			if (index < 0) {
				index = index + gameCount;
			}
		} else if (index < 0 || index >= gameCount) {
			continue;
		}

		// Step 2: how far is it from the selected spot? 0 = right at it.
		int offset = (listPosition << 12) - wheelPos;
		if (abs(offset) >= farthest) {
			continue;
		}

		// Step 3: its icon. This loads the icon if it is not loaded yet, even
		// while the tiles are hidden during the splash, so the icons are ready
		// by the time the tiles drop into place.
		int gameNumber = visibleGames[index];
		int iconTexture = iconTextureFor(gameNumber);

		// Step 4: at the end of the splash the tiles drop into place, one
		// after another. Until then they are hidden, and so is a tile whose turn
		// to drop has not come yet. 'dropped' says how far along its drop is
		// (4096 = in place, which is what it is when nothing is dropping).
		if (tilesHidden) {
			continue;
		}
		int dropped = dropProgress(listPosition - dropCenter);
		if (dropped < 0) {
			continue;
		}

		// Step 5: how selected is it? 'amount' is 0 for a normal tile and 4096
		// for the selected one, and goes a little over 4096 while it grows.
		// 'shown' is the same but kept between 0 and 4096, for the things
		// that should not shoot past.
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

		// Step 6: its place, size and turn, on the wheel or in the row.
		TilePlace place;
		if (bigPicture) {
			place = placeInRow(offset, amount);
		} else {
			place = placeOnWheel(offset, amount, shown, index);
		}

		// Step 7: while a game is starting, the selected tile makes its launch
		// moves. Coming back from a game, it uses the dip too, to grow back from
		// a little small and a little far away.
		if (gameNumber == selectedGame && (dip != 0 || fly != 0)) {
			// the dip: a little smaller, and a little away from the camera
			place.size = place.size - mulf32(place.size, mulf32(dip, DIP_SHRINK));
			place.z = place.z - mulf32(dip, DIP_DEPTH);
			// the fly: much bigger, and toward the camera
			place.size = place.size + mulf32(place.size, mulf32(fly, FLY_GROWTH));
			place.z = place.z + mulf32(fly, FLY_FORWARD);
			// It also moves to the middle of the screen (y = 0), so it fills the
			// screen evenly. On the wheel this takes the bob away along with the
			// rest of y. In the row the cover lifts off the floor.
			place.y = place.y - mulf32(place.y, fly);
			// and it stops swinging (or turning), so it flies straight
			place.turn = place.turn - mulf32(place.turn, fly);
		}

		// Step 8: a dropping tile is still above its place: 5.5 units at the
		// start of its drop, then less and less. Near the end it goes a little
		// below its place and comes back up (the small bounce).
		place.y = place.y + DROP_HEIGHT - mulf32(DROP_HEIGHT, dropped);

		// Step 9: far tiles are darker, and the selected frame uses the accent color.
		int brightness = 16 + ((shown * 15) >> 12);
		u16 frameColor = skin().dimFrame;
		if (shown > UNITS(0.5)) {
			frameColor = skin().accent;
		}

		if (bigPicture) {
			drawCover(place, iconTexture, frameColor, brightness);
		} else {
			drawGondola(place, iconTexture, frameColor, brightness);
		}

		// Step 10: the glow and the reflection come in as the tile lands
		// ('landed' is how far its drop is along, without the bounce past the end).
		// When the selected tile flies at the camera, both fade out twice as
		// fast as it flies, so they are gone halfway through the fly.
		int landed = dropped;
		if (landed > UNITS(1)) {
			landed = UNITS(1);
		}
		int flyLeft = UNITS(1);
		if (gameNumber == selectedGame) {
			flyLeft = UNITS(1) - 2 * fly;
			if (flyLeft < 0) {
				flyLeft = 0;
			}
		}

		// Step 11: the glow sits just behind the selected game's tile, and gets
		// stronger as the tile grows.
		if (gameNumber == selectedGame) {
			glowX = place.x;
			glowY = place.y;
			glowZ = place.z - UNITS(0.2);
			glowStrength = mulf32(mulf32(shown, flyLeft), landed);
		}

		// Step 12: Big Picture: write down the cover's reflection, to be drawn
		// with the see-through shapes. It needs the icon's picture, and is
		// skipped while it is too faint to see (the 3D chip treats 0 as
		// "draw outlines only").
		int reflectionSolid = (REFLECTION_SOLID * mulf32(flyLeft, landed)) >> 12;
		if (bigPicture && iconTexture != 0 && reflectionSolid >= 1) {
			Reflection& reflection = reflections[reflectionCount];
			reflection.place = place;
			reflection.iconTexture = iconTexture;
			reflection.brightness = brightness;
			reflection.solid = reflectionSolid;
			// every other one uses the second polygon ID (see REFLECTION_ODD_POLYGON_ID)
			reflection.polygonId = REFLECTION_POLYGON_ID;
			if (listPosition % 2 != 0) {
				reflection.polygonId = REFLECTION_ODD_POLYGON_ID;
			}
			reflectionCount = reflectionCount + 1;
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
	glColor(skin().accent);   // the white texture takes on this color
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

// Swaps the camera for a flat one that maps positions straight to screen
// pixels: 4 units wide and 3 units tall, top-left corner at 0,0. Then 64 steps
// of the 3D chip's position numbers are exactly one pixel.
static void useScreenPixelCamera(void) {
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glOrthof32(0, inttof32(4), inttof32(3), 0, inttof32(-1), inttof32(1));
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();
}

// A corner of a flat shape given in screen pixels (0..256 across, 0..192 down),
// for the camera from useScreenPixelCamera.
static void pixelVertex(int x, int y) {
	glVertex3v16(x * 64, y * 64, 0);
}

// The same, but given in 64ths of a pixel, for a shape whose corners do not
// land on whole pixels.
static void finePixelVertex(int x, int y) {
	glVertex3v16(x, y, 0);
}

// Two dark see-through panels in front of everything else, so the text that
// main.cpp draws over the scene is easy to read: a bar across the top, and a
// fade at the bottom behind the game title. They are gone during the splash
// and fade in at its end. Needs the camera from useScreenPixelCamera.
static void drawTextPanels(void) {
	int shown = tweenValue(textPanelsShown);

	// Step 1: the header bar, 72 percent solid (22 of 31) when fully shown.
	// (The 3D chip treats 0 as "draw outlines only", so skip it then.)
	int headerSolid = (22 * shown) >> 12;
	if (headerSolid >= 1) {
		glPolyFmt(POLY_ALPHA(headerSolid) | POLY_CULL_NONE | POLY_ID(HEADER_POLYGON_ID));
		glColor(TEXT_BACKDROP);
		glBegin(GL_QUADS);
		pixelVertex(0, 0);
		pixelVertex(0, HEADER_HEIGHT);
		pixelVertex(SCREEN_W, HEADER_HEIGHT);
		pixelVertex(SCREEN_W, 0);
		glEnd();
	}

	// Step 2: the fade. The texture decides how solid each row is.
	int fadeSolid = (31 * shown) >> 12;
	if (fadeSolid < 1) {
		return;
	}
	glPolyFmt(POLY_ALPHA(fadeSolid) | POLY_CULL_NONE | POLY_ID(FADE_POLYGON_ID));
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

// ---------------------------------------------------------------- the splash

// The dark see-through veil that hangs over the scenery during the splash. It
// is one big rectangle. In Night Park it hangs just in front of the wheel's
// hub and just behind its bulbs, so it darkens everything except the bulbs
// (and the tiles, which are hidden then). In Big Picture it hangs behind the
// covers and the floor line, in front of the light bars and rising squares.
static void drawVeil(void) {
	int solid = tweenValue(veilSolid);
	if (solid < 1) {
		return;   // the 3D chip treats 0 as "draw outlines only", so skip it
	}
	int z = WHEEL_Z + UNITS(0.1);
	if (skinNumber() == BIG_PICTURE) {
		z = BIG_PICTURE_VEIL_Z;
	}
	glPolyFmt(POLY_ALPHA(solid) | POLY_CULL_NONE | POLY_ID(VEIL_POLYGON_ID));
	drawQuad(0, 0, z, UNITS(16), UNITS(12), skin().veil);
}

// One word of the logo: its 256x32 picture, with its middle on screen pixel
// (128, middleY). 'size' is 4096 for full size, where every pixel of the
// picture lands on exactly one screen pixel, so the letters stay sharp.
// 'solid' is 0 (gone) to 31. Needs the camera from useScreenPixelCamera.
static void drawLogoWord(int texture, int middleY, int size, int solid) {
	if (solid < 1) {
		return;   // the 3D chip treats 0 as "draw outlines only", so skip it
	}
	// Step 1: where its corners go, in 64ths of a pixel (it can be scaled, so
	// they do not always land on whole pixels).
	int halfWidth = mulf32(ROW_CANVAS_WIDTH / 2 * 64, size);
	int halfHeight = mulf32(ROW_CANVAS_HEIGHT / 2 * 64, size);
	int middleX = SCREEN_W / 2 * 64;
	int left = middleX - halfWidth;
	int right = middleX + halfWidth;
	int top = middleY * 64 - halfHeight;
	int bottom = middleY * 64 + halfHeight;

	// Step 2: draw it with the picture's own colors (a white shape shows the
	// texture as it is).
	glPolyFmt(POLY_ALPHA(solid) | POLY_CULL_NONE | POLY_ID(LOGO_POLYGON_ID));
	glBindTexture(0, texture);
	glColor(RGB15(31, 31, 31));
	glBegin(GL_QUADS);
	glTexCoord2t16(inttot16(0), inttot16(0));
	finePixelVertex(left, top);
	glTexCoord2t16(inttot16(0), inttot16(ROW_CANVAS_HEIGHT));
	finePixelVertex(left, bottom);
	glTexCoord2t16(inttot16(ROW_CANVAS_WIDTH), inttot16(ROW_CANVAS_HEIGHT));
	finePixelVertex(right, bottom);
	glTexCoord2t16(inttot16(ROW_CANVAS_WIDTH), inttot16(0));
	finePixelVertex(right, top);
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

	// Step 5: the boot splash: the logo, the veil, the panels behind the text,
	// and the tiles dropping into place. Once the last tile has landed,
	// the drop is over.
	tweenStep(logoSize);
	tweenStep(logoSolid);
	tweenStep(menuWordSolid);
	tweenStep(veilSolid);
	tweenStep(textPanelsShown);
	if (dropFrame >= 0) {
		dropFrame = dropFrame + 1;
		if (dropFrame >= DROP_TOTAL_FRAMES) {
			dropFrame = -1;
		}
	}

	// Step 6: the scenery of the look in use: the fireworks in Night Park, the
	// light bars and rising squares in Big Picture.
	if (skinNumber() == BIG_PICTURE) {
		updateBigPictureScenery();
	} else {
		updateFireworks();
	}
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

// Puts the wheel on the selected game with nothing moving, and that game's
// tile already fully selected. Used when the menu comes back from a game, and
// when the splash has found the games.
static void standOnSelectedGame(const std::vector<int>& visibleGames, int selectedIndex) {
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
}

void sceneArrive(const std::vector<int>& visibleGames, int selectedIndex) {
	// Step 1: the wheel stands on the selected game, its tile already selected.
	standOnSelectedGame(visibleGames, selectedIndex);
	// Step 2: the selected tile starts a little small and a little far away.
	tweenSet(tileDip, ARRIVE_DIP);
}

void sceneTilePop(void) {
	tweenAim(tileDip, 0, ARRIVE_POP_FRAMES, EASE_OUT_BACK);
}

void sceneSwingGondolas(void) {
	gondolaSwing = ARRIVE_SWING;
	gondolaSwingSpeed = 0;
}

void sceneSplashStart(void) {
	// Step 1: the dark veil hangs over the scenery, and the panels behind the
	// text are gone.
	tweenSet(veilSolid, VEIL_SOLID);
	tweenSet(textPanelsShown, 0);
	// Step 2: there are no game tiles, and all the splash lights are off.
	tilesHidden = true;
	splashLitBulbs = 0;
	// Step 3: "ZACH JAKE" pops in, shooting a little past its full size and
	// coming back. "MENU" waits for sceneSplashShowMenuWord.
	tweenSet(logoSolid, 31);
	tweenStart(logoSize, LOGO_START_SIZE, UNITS(1), LOGO_POP_FRAMES, EASE_OUT_BACK);
	tweenSet(menuWordSolid, 0);
}

void sceneSplashShowMenuWord(void) {
	tweenStart(menuWordSolid, 0, 31, MENU_WORD_FADE_FRAMES, LINEAR);
}

void sceneSplashBulbs(int litCount) {
	// keep it between none and all of the 13 lights
	if (litCount < 0) {
		litCount = 0;
	}
	if (litCount > SPLASH_BULB_COUNT) {
		litCount = SPLASH_BULB_COUNT;
	}
	splashLitBulbs = litCount;
}

void sceneSplashGamesFound(const std::vector<int>& visibleGames, int selectedIndex) {
	// The tiles stay hidden (sceneSplashStart hid them), but drawTiles still
	// loads their icons, one per frame, until sceneDropTiles shows them.
	standOnSelectedGame(visibleGames, selectedIndex);
}

void sceneSplashEnd(void) {
	// Step 1: the logo fades out and the veil lifts, from wherever they are.
	tweenAim(logoSolid, 0, LOGO_FADE_FRAMES, LINEAR);
	tweenAim(menuWordSolid, 0, LOGO_FADE_FRAMES, LINEAR);
	tweenAim(veilSolid, 0, VEIL_LIFT_FRAMES, LINEAR);
	// Step 2: no more splash lights: the wheel's bulbs blink as usual again,
	// and in Big Picture the floor line thins back to normal as the veil lifts.
	splashLitBulbs = -1;
}

void sceneDropTiles(int selectedIndex) {
	tilesHidden = false;
	dropCenter = selectedIndex;
	dropFrame = 0;
}

void sceneShowTextPanels(void) {
	tweenAim(textPanelsShown, UNITS(1), PANELS_FADE_FRAMES, EASE_OUT_CUBIC);
}

int sceneTextPanelsShown(void) {
	return tweenValue(textPanelsShown);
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

	bool bigPicture = (skinNumber() == BIG_PICTURE);
	if (bigPicture) {
		drawSky(BIG_SKY_TOP_COLOR, BIG_SKY_BOTTOM_COLOR);
		drawSplashFloor();
	} else {
		drawSky(SKY_TOP_COLOR, SKY_BOTTOM_COLOR);
		drawStars();
		drawFireworks();
		drawGroundAndTents();
		// the wheel turns by one slot for every game the list moves
		drawWheel(-mulf32(tweenValue(wheelTween), WHEEL_STEP));
	}
	drawTiles(visibleGames);

	// Step 3: see-through shapes. The 3D chip draws these after all the solid
	// ones, in the order they are sent, so they go from back to front: in Big
	// Picture the light bars and rising squares first, then the splash's veil,
	// then in Big Picture the reflections and the floor line, then the glow,
	// and last the panels behind the text and the splash's logo, which both use
	// a flat camera that works in screen pixels.
	if (bigPicture) {
		drawLightBars();
		drawRisingSquares();
	}
	drawVeil();
	if (bigPicture) {
		drawReflections();
		drawFloorLine();
	}
	drawGlow();
	useScreenPixelCamera();
	drawTextPanels();
	drawLogoWord(logoTexture, LOGO_MIDDLE_Y, tweenValue(logoSize), tweenValue(logoSolid));
	drawLogoWord(menuWordTexture, MENU_WORD_MIDDLE_Y, UNITS(1), tweenValue(menuWordSolid));

	// Step 4: hand the finished frame to the 3D chip. It shows up at the next screen refresh.
	glFlush(GL_TRANS_MANUALSORT);
}
