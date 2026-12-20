// Zach Jake Menu - a custom home menu for the Nintendo DSi.
//
// Top screen:    a 3D night park where the games ride a Ferris wheel (scene.cpp),
//                with the clock, battery and the selected game's name over it.
// Bottom screen: tabs for each system, the game list, and touch buttons (bottom.cpp).
//
// Controls: D-pad = turn the wheel (past the last game it comes round to the first),
//           L/R = change tab, A = play, X = favorite, Y = sort by name/recent,
//           START = settings, B = back. B during the launch animation calls it off.
//           Hold SELECT to see how fast the menu is running.
// Touch:    tap a tab to switch to it, tap a game to pick it, tap it again to play.
//           The FAVE, MENU and PLAY buttons do the same as X, START and A.
#include <nds.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <algorithm>
#include "ease.h"
#include "gfx.h"
#include "scene.h"
#include "bottom.h"
#include "library.h"
#include "launch.h"
#include "nds_loader_arm9.h"
#include <sys/stat.h>

#define MENU_VERSION "1.0"

// ---------------------------------------------------------------- themes

struct Theme {
	const char* name;
	u16 bgTop, bgBottom;   // background gradient
	u16 panel;             // cards and bars
	u16 accent;            // selected things
	u16 text, dim;         // main text and faded text
	u16 onAccent;          // text drawn on the accent colour
};

static const Theme themes[] = {
	{"Midnight Blue", col(18, 32, 70),  col(6, 12, 30),   col(30, 50, 100), col(80, 170, 255), col(240, 245, 255), col(140, 160, 200), col(5, 20, 45)},
	{"Toad Red",      col(120, 20, 30), col(40, 5, 10),   col(150, 40, 50), col(255, 255, 255), col(255, 240, 240), col(230, 160, 160), col(160, 20, 30)},
	{"Luigi Green",   col(20, 90, 40),  col(5, 30, 15),   col(35, 115, 55), col(150, 255, 120), col(240, 255, 240), col(160, 210, 170), col(10, 50, 20)},
	{"Banana",        col(255, 200, 40), col(230, 130, 10), col(255, 225, 120), col(40, 30, 20),  col(40, 30, 20),   col(110, 80, 40),   col(255, 210, 60)},
	{"Purple Haze",   col(70, 30, 110), col(20, 8, 40),   col(95, 50, 140), col(255, 120, 220), col(250, 240, 255), col(190, 160, 220), col(60, 10, 60)},
	{"Clean White",   col(245, 247, 250), col(205, 212, 225), col(255, 255, 255), col(40, 120, 240), col(25, 30, 40), col(110, 120, 140), col(255, 255, 255)},
};
static const int themeCount = sizeof(themes) / sizeof(themes[0]);
static const Theme* T = &themes[0];

// ---------------------------------------------------------------- tabs + list

enum { TAB_ALL = -1, TAB_FAV = -2, TAB_RECENT = -3 };

static std::vector<int> tabs;          // tab ids: TAB_* or a system number
static int tabIdx = 0;
static std::vector<int> visible;       // indices into games[] for this tab
static int sel = 0;
static bool sortRecentFirst = false;

static const char* tabName(int t) {
	if (t == TAB_ALL) return "ALL";
	if (t == TAB_FAV) return "FAVES";
	if (t == TAB_RECENT) return "RECENT";
	return systemInfo(t).tab;
}

static void buildTabs(void) {
	tabs = {TAB_ALL, TAB_FAV, TAB_RECENT};
	for (int s = 0; s < SYS_COUNT; s++)
		for (auto& g : games)
			if (g.system == s) { tabs.push_back(s); break; }
	if (tabIdx >= (int)tabs.size()) tabIdx = 0;

	// tell the bottom screen the names of the tabs, from left to right
	std::vector<std::string> tabNames;
	for (int i = 0; i < (int)tabs.size(); i++) {
		tabNames.push_back(tabName(tabs[i]));
	}
	bottomSetTabs(tabNames);
}

static void buildList(const std::string& keepPath = "") {
	std::string want = keepPath;
	if (want.empty() && sel < (int)visible.size()) want = games[visible[sel]].path;
	visible.clear();
	int t = tabs[tabIdx];
	if (t == TAB_RECENT) {
		for (auto& p : recentList())
			for (int i = 0; i < (int)games.size(); i++)
				if (games[i].path == p) visible.push_back(i);
	} else {
		for (int i = 0; i < (int)games.size(); i++) {
			const Game& g = games[i];
			if (t == TAB_ALL || (t == TAB_FAV && g.favorite) || g.system == t) visible.push_back(i);
		}
		if (sortRecentFirst) {
			auto& rec = recentList();
			std::stable_sort(visible.begin(), visible.end(), [&](int a, int b) {
				auto ra = std::find(rec.begin(), rec.end(), games[a].path);
				auto rb = std::find(rec.begin(), rec.end(), games[b].path);
				return ra < rb;
			});
		}
	}
	sel = 0;
	for (int i = 0; i < (int)visible.size(); i++)
		if (games[visible[i]].path == want) sel = i;
}

static Game* current(void) {
	if (sel < 0 || sel >= (int)visible.size()) return nullptr;
	return &games[visible[sel]];
}

// Moves the selection 'step' games along the list (-1 = back, 1 = forward).
// Going past the last game comes round to the first one, and the other way too.
static void moveSel(int step) {
	int gameCount = visible.size();
	if (gameCount == 0) {
		return;
	}
	sel = sel + step;
	if (sel < 0) {
		sel = gameCount - 1;
	}
	if (sel >= gameCount) {
		sel = 0;
	}
}

// ---------------------------------------------------------------- drawing helpers

// Breaks text into lines that fit 'maxW' pixels
static std::vector<std::string> wrap(const std::string& text, int maxW, FontSize f) {
	std::vector<std::string> out;
	std::string line, word;
	auto flushWord = [&]() {
		std::string tryLine = line.empty() ? word : line + " " + word;
		if (!line.empty() && textWidth(tryLine.c_str(), f) > maxW) {
			out.push_back(line);
			line = word;
		} else {
			line = tryLine;
		}
		word.clear();
	};
	for (char c : text) {
		if (c == ' ') { if (!word.empty()) flushWord(); }
		else if (c == '\n') { if (!word.empty()) flushWord(); out.push_back(line); line.clear(); }
		else word += c;
	}
	if (!word.empty()) flushWord();
	if (!line.empty()) out.push_back(line);
	return out;
}

// ---------------------------------------------------------------- top screen text

// The top screen's text is drawn on a see-through layer over the 3D scene.
// It has two strips: the header at the top and the title area at the bottom.
// Each strip is only redrawn when something in it changes.

// Night Park colors for the text
static const u16 TOP_ACCENT = col(255, 201, 74);    // #ffc94a
static const u16 TOP_TEXT = col(255, 246, 224);     // #fff6e0
static const u16 TOP_DIM = col(179, 166, 217);      // #b3a6d9
static const u16 PILL_TEXT = col(6, 16, 28);        // #06101c

// When the selection changes, the title slides up 8 pixels and fades in over
// 12 frames (0.2 seconds).
static const int TITLE_ANIM_FRAMES = 12;
static const int TITLE_SLIDE_PIXELS = 8;

static int titleAnim = 0;         // frames since the selection changed, up to TITLE_ANIM_FRAMES
static int arrowNudge = 0;        // the little arrows wiggle sideways by this many pixels
static bool headerDirty = true;   // true when the header strip needs to be redrawn
static bool titleDirty = true;    // true when the title strip needs to be redrawn

// Speed check, shown in the header while SELECT is held.
static bool showSpeed = false;
static int measuredFps = 0;       // frames drawn during the last second
static int busyPercent = 0;       // how much of a frame's time the menu needed, on average
static int peakBusyPercent = 0;   // the slowest single frame of the last second

static void drawBattery(int x, int y) {
	unsigned state = pmGetBatteryState();
	int level = PM_BATT_LEVEL(state);   // 0 (empty) to 15 (full)
	bool charging = state & PM_BATT_CHARGING;
	// the outline and the little nub on the right
	fillRect(TOP, x, y, 17, 8, TOP_TEXT);
	fillRect(TOP, x + 17, y + 2, 2, 4, TOP_TEXT);
	// the dark inside
	fillRect(TOP, x + 1, y + 1, 15, 6, col(16, 16, 32));
	// the charge bar: green, yellow while charging, red when nearly empty
	u16 color = col(91, 240, 122);
	if (charging) {
		color = col(255, 210, 40);
	}
	if (level <= 3) {
		color = col(255, 70, 60);
	}
	int width = (level * 13 + 7) / 15;
	if (width > 0) {
		fillRect(TOP, x + 2, y + 2, width, 4, color);
	}
}

static void drawHeader(void) {
	fillRect(TOP, 0, 0, SCREEN_W, HEADER_HEIGHT, SEE_THROUGH);

	// left: the menu's name, or the speed check while SELECT is held
	if (showSpeed) {
		char speed[40];
		snprintf(speed, sizeof(speed), "%d FPS  BUSY %d%%  PEAK %d%%", measuredFps, busyPercent, peakBusyPercent);
		drawText(TOP, 5, 1, speed, SMALL, TOP_ACCENT);
	} else {
		drawText(TOP, 5, 1, "ZACH JAKE MENU", SMALL, TOP_ACCENT);
	}

	// right: clock and battery
	time_t now = time(NULL);
	struct tm* tm = localtime(&now);
	int hour12 = tm->tm_hour % 12;
	if (hour12 == 0) {
		hour12 = 12;
	}
	char clock[16];
	snprintf(clock, sizeof(clock), "%d:%02d %s", hour12, tm->tm_min, tm->tm_hour < 12 ? "AM" : "PM");
	if (!showSpeed) {
		drawText(TOP, 226 - textWidth(clock, SMALL), 1, clock, SMALL, TOP_TEXT);
	}
	drawBattery(232, 4);

	gfxFlushRows(TOP, 0, HEADER_HEIGHT);
}

static void drawTitleArea(void) {
	fillRect(TOP, 0, TITLE_AREA_Y, SCREEN_W, TITLE_AREA_HEIGHT, SEE_THROUGH);

	Game* g = current();
	if (!g) {
		// an empty tab: say so, with a hint
		const char* message = "NOTHING HERE YET";
		const char* hint = "Games you play show up here.";
		if (games.empty()) {
			message = "NO GAMES FOUND";
			hint = "Put games on the SD card, then rescan.";
		} else if (tabs[tabIdx] == TAB_FAV) {
			hint = "Press X on a game to add it here.";
		}
		drawTextCentered(TOP, 128, 158, message, SMALL, TOP_TEXT);
		drawTextCentered(TOP, 128, 172, hint, SMALL, TOP_DIM);
		gfxFlushRows(TOP, TITLE_AREA_Y, TITLE_AREA_HEIGHT);
		return;
	}
	loadGameInfo(*g);   // a DS game's real name comes from inside its file

	// Step 1: how far along the slide-in is. The title starts 8 pixels low and
	// see-through, and is fully solid two thirds of the way through.
	int slide = (TITLE_ANIM_FRAMES - titleAnim) * TITLE_SLIDE_PIXELS / TITLE_ANIM_FRAMES;
	int solid = titleAnim * 256 * 3 / (TITLE_ANIM_FRAMES * 2);   // 0 = invisible, 256 = solid
	if (solid > 256) {
		solid = 256;
	}

	if (solid > 0) {
		// Step 2: the game's name. Big letters if they fit, small ones if not.
		FontSize titleFont = BIG;
		int titleY = 153;
		if (textWidth(g->title.c_str(), BIG) > 244) {
			titleFont = SMALL;
			titleY = 159;
		}
		int titleWidth = textWidth(g->title.c_str(), titleFont);
		if (titleWidth > 244) {
			titleWidth = 244;
		}
		u16 titleColor = mixColor(TEXT_BACKDROP, TOP_TEXT, solid);
		drawText(TOP, 128 - titleWidth / 2, titleY + slide, g->title.c_str(), titleFont, titleColor, 244);

		// Step 3: the system pill under it, with a star to its left for favorites.
		const SystemInfo& system = systemInfo(g->system);
		int pillWidth = textWidth(system.tab, SMALL) + 10;
		int pillX = 128 - pillWidth / 2;
		int pillY = 177 + slide;
		fillRoundRect(TOP, pillX, pillY, pillWidth, 11, 5, mixColor(TEXT_BACKDROP, system.color, solid));
		drawText(TOP, pillX + 5, pillY - 1, system.tab, SMALL, mixColor(TEXT_BACKDROP, PILL_TEXT, solid));
		if (g->favorite) {
			drawStar(TOP, pillX - 13, pillY + 1, mixColor(TEXT_BACKDROP, TOP_ACCENT, solid));
		}
	}

	// Step 4: "3/14" at the right. This part does not slide.
	char count[24];
	snprintf(count, sizeof(count), "%d/%d", sel + 1, (int)visible.size());
	drawText(TOP, 250 - textWidth(count, SMALL), 176, count, SMALL, TOP_DIM);

	// Step 5: little arrows that wiggle when there are more games that way.
	// The list wraps around, so with two or more games there are more both ways.
	if (visible.size() > 1) {
		drawText(TOP, 8 - arrowNudge, 158, "<", SMALL, TOP_ACCENT);
		drawText(TOP, 248 - textWidth(">", SMALL) + arrowNudge, 158, ">", SMALL, TOP_ACCENT);
	}

	gfxFlushRows(TOP, TITLE_AREA_Y, TITLE_AREA_HEIGHT);
}

// ---------------------------------------------------------------- popups

static void waitRelease(void) {
	while (pmMainLoop()) {
		swiWaitForVBlank();
		scanKeys();
		if (!keysHeld()) break;
	}
}

// Shows a message box on the bottom screen until A, B or a tap.
// It paints over the whole bottom screen; the caller puts back what was there.
static void popup(const char* title, const std::string& text) {
	waitRelease();
	// a plain darkened background behind the box
	gradientV(BOTTOM, 0, 0, 256, 192, T->bgBottom, T->bgTop);
	blendRect(BOTTOM, 0, 0, 256, 192, col(0, 0, 0), 150);
	auto lines = wrap(text, 210, SMALL);
	int h = 50 + lines.size() * 14;
	int y0 = (192 - h) / 2;
	fillRoundRect(BOTTOM, 14, y0, 228, h, 10, T->panel);
	drawTextCentered(BOTTOM, 128, y0 + 6, title, BIG, T->accent);
	int y = y0 + 32;
	for (auto& l : lines) { drawText(BOTTOM, 23, y, l.c_str(), SMALL, T->text); y += 14; }
	drawTextCentered(BOTTOM, 128, y0 + h - 15, "Tap or press A", SMALL, T->dim);
	gfxFlush();
	while (pmMainLoop()) {
		swiWaitForVBlank();
		scanKeys();
		if (keysDown() & (KEY_A | KEY_B | KEY_TOUCH)) break;
	}
	waitRelease();
}

static void scanProgress(const char* folder, int found) {
	static int frame = 0;
	if (++frame % 4) return;  // don't redraw for every folder, it slows scanning down
	gradientV(BOTTOM, 0, 0, 256, 192, T->bgBottom, T->bgTop);
	drawTextCentered(BOTTOM, 128, 70, "Finding games...", BIG, T->text);
	char n[32];
	snprintf(n, sizeof(n), "%d found", found);
	drawTextCentered(BOTTOM, 128, 98, n, SMALL, T->accent);
	std::string f = folder;
	if (f.compare(0, sdRoot.size(), sdRoot) == 0) f = "/" + f.substr(sdRoot.size());
	drawText(BOTTOM, 10, 120, f.c_str(), SMALL, T->dim, 236);
	gfxFlush();
}

static void rescan(void) {
	libraryScan(scanProgress);
	sceneForgetIcons();
	buildTabs();
	buildList(settings.lastPath);
}

// ---------------------------------------------------------------- settings

// Makes the whole top text layer see-through again, so the 3D scene shows.
static void clearTopText(void) {
	fillRect(TOP, 0, 0, SCREEN_W, SCREEN_H, SEE_THROUGH);
	gfxFlushRows(TOP, 0, SCREEN_H);
	headerDirty = true;
	titleDirty = true;
}

// Puts the menu back on both screens after an older full-screen picture
// (the settings screen, the "finding games" screen) covered them.
static void showMenuAgain(void) {
	clearTopText();
	bottomRedraw();
}

static void restartConsole(void) {
	// With no program to jump to, the DSi restarts, and Unlaunch opens
	// whatever is set as its default (Zach Jake Menu).
	pmClearResetJumpTarget();
	exit(0);
}

static void settingsMenu(void) {
	enum { S_THEME, S_CPU, S_DSMODE, S_RESCAN, S_EMUS, S_RESTART, S_ABOUT, S_BACK, S_COUNT };
	int item = 0;
	waitRelease();
	while (pmMainLoop()) {
		const char* labels[S_COUNT];
		std::string values[S_COUNT];
		labels[S_THEME] = "Theme";          values[S_THEME] = T->name;
		labels[S_CPU] = "Fast CPU (DSi)";   values[S_CPU] = settings.fastCpu ? "On" : "Off";
		labels[S_DSMODE] = "DS games open with"; values[S_DSMODE] = settings.dsGamesUseBootstrap ? "nds-bootstrap" : "Direct";
		labels[S_RESCAN] = "Find games again";
		labels[S_EMUS] = "Emulators";
		labels[S_RESTART] = "Restart DSi";
		labels[S_ABOUT] = "About";
		labels[S_BACK] = "Back";

		static const char* help[S_COUNT] = {
			"Change the colors of the whole menu.",
			"Runs the menu at the DSi's full 133 MHz speed so it feels snappier. Only works in DSi mode.",
			"nds-bootstrap runs DS game files from the SD card (needs TWiLight Menu++ installed). "
			"Direct only works for homebrew apps.",
			"Look through the SD card again after you add or remove games.",
			"See which emulator opens each kind of game.",
			"Restart the DSi. Unlaunch opens Zach Jake Menu again.",
			"Version and credits.",
			"Go back to your games.",
		};
		gradientV(TOP, 0, 0, 256, 192, T->bgTop, T->bgBottom);
		blendRect(TOP, 0, 0, 256, 20, T->panel, 200);
		drawText(TOP, 6, 4, "ZACH JAKE MENU", SMALL, T->accent);
		drawTextCentered(TOP, 128, 40, "Settings", BIG, T->text);
		fillRoundRect(TOP, 16, 74, 224, 80, 10, T->panel);
		drawText(TOP, 28, 82, labels[item], BIG, T->accent, 200);
		int hy = 108;
		for (auto& l : wrap(help[item], 200, SMALL)) { drawText(TOP, 28, hy, l.c_str(), SMALL, T->text); hy += 14; }
		blendRect(TOP, 0, 172, 256, 20, T->panel, 200);
		drawTextCentered(TOP, 128, 176, "Up/Down choose   A change   B back", SMALL, T->dim);

		gradientV(BOTTOM, 0, 0, 256, 192, T->bgBottom, T->bgTop);
		for (int i = 0; i < S_COUNT; i++) {
			int y = 4 + i * 23;
			bool on = i == item;
			fillRoundRect(BOTTOM, 6, y, 244, 21, 6, on ? T->accent : T->panel);
			u16 c = on ? T->onAccent : T->text;
			drawText(BOTTOM, 14, y + 4, labels[i], SMALL, c);
			if (!values[i].empty())
				drawText(BOTTOM, 242 - textWidth(values[i].c_str(), SMALL), y + 4, values[i].c_str(), SMALL, c);
		}
		gfxFlush();

		int pick = -1;
		while (pmMainLoop()) {
			swiWaitForVBlank();
			scanKeys();
			int k = keysDownRepeat();
			if (k & KEY_UP) { item = (item + S_COUNT - 1) % S_COUNT; break; }
			if (k & KEY_DOWN) { item = (item + 1) % S_COUNT; break; }
			if (k & KEY_B) { pick = S_BACK; break; }
			if (k & KEY_A) { pick = item; break; }
			if (k & KEY_TOUCH) {
				touchPosition tp;
				touchRead(&tp);
				int i = (tp.py - 4) / 23;
				if (i >= 0 && i < S_COUNT) { item = i; pick = i; }
				break;
			}
		}
		if (pick < 0) continue;
		waitRelease();
		switch (pick) {
		case S_THEME:
			settings.theme = (settings.theme + 1) % themeCount;
			T = &themes[settings.theme];
			saveSettings();
			break;
		case S_CPU:
			settings.fastCpu = !settings.fastCpu;
			if (isDSiMode()) setCpuClock(settings.fastCpu);
			saveSettings();
			break;
		case S_DSMODE:
			settings.dsGamesUseBootstrap = !settings.dsGamesUseBootstrap;
			saveSettings();
			break;
		case S_RESCAN:
			rescan();
			return;
		case S_EMUS: {
			std::string text;
			for (int s = 0; s < SYS_COUNT; s++) {
				std::string p = emulatorFor(s);
				size_t slash = p.rfind('/');
				text += std::string(systemInfo(s).tab) + ": " + (p.empty() ? "(none found)" : p.substr(slash + 1)) + "\n";
			}
			text += "Change in /zachjake/emulators.ini";
			popup("Emulators", text);
			break;
		}
		case S_RESTART:
			restartConsole();
			break;
		case S_ABOUT:
			popup("Zach Jake Menu", "Version " MENU_VERSION "\nA custom home menu for the Nintendo DSi.\n"
			      "Free software (GPL). Uses code from devkitPro's Homebrew Menu.");
			break;
		case S_BACK:
			return;
		}
	}
}

// ---------------------------------------------------------------- splash

static void splash(void) {
	setScreenFade(-16);
	gradientV(TOP, 0, 0, 256, 192, T->bgTop, T->bgBottom);
	fillRoundRect(TOP, 38, 52, 180, 88, 16, T->panel);
	drawTextCentered(TOP, 128, 66, "ZACH JAKE", BIG, T->text);
	fillRect(TOP, 70, 92, 116, 2, T->accent);
	drawTextCentered(TOP, 128, 100, "MENU", BIG, T->accent);
	drawTextCentered(TOP, 128, 170, "v" MENU_VERSION, SMALL, T->dim);
	gradientV(BOTTOM, 0, 0, 256, 192, T->bgBottom, T->bgTop);
	drawTextCentered(BOTTOM, 128, 86, "Starting up...", SMALL, T->dim);
	gfxFlush();
	for (int i = 16; i >= 0; i--) { setScreenFade(-i); swiWaitForVBlank(); swiWaitForVBlank(); }
}

// ---------------------------------------------------------------- the "playing" marker

// When a game exits, the DSi loads this menu again from the very start, and
// nothing the menu had in memory is still there. So, to tell "a game just
// exited" apart from "the DSi was just switched on", the menu leaves a small
// file on the SD card right before it starts a game, and looks for it (and
// deletes it) when it starts up. When the file is there, the menu skips the
// splash and fades in from white instead (see "return from a game" below).
// One known limit: if the DSi is switched off in the middle of a game, the
// file is still there, so the next time it is switched on the menu also
// skips the splash and fades in from white, once. That is fine.
static const char* PLAYING_MARKER_FILE = "playing.txt";

// Leaves the marker file on the SD card, just before a game starts.
static void noteGameStarting(void) {
	std::string path = zjPath(PLAYING_MARKER_FILE);
	FILE* file = fopen(path.c_str(), "w");
	if (file == nullptr) {
		return;   // could not write it: the menu just shows its splash next time
	}
	fputs("A game was started from Zach Jake Menu.\n", file);
	fclose(file);
}

// True if a game was started and has now exited. It deletes the marker file,
// so this is true only once for each game played.
static bool cameBackFromGame(void) {
	std::string path = zjPath(PLAYING_MARKER_FILE);
	struct stat info;
	if (stat(path.c_str(), &info) != 0) {
		return false;
	}
	remove(path.c_str());
	return true;
}

// ---------------------------------------------------------------- launch

// Starting a game is a short animation (docs/feel.md, "2. Launch"), counted in
// frames from the press of A or PLAY. There are 60 frames in a second.
// - Frames 0 to 6: the selected tile dips away from the camera and shrinks to 0.95.
// - Frames 6 to 36: the tile flies at the camera, ease-in cubic.
static const int LAUNCH_FLY_START = 6;
// - Frames 18 to 42: both screens fade to white with the master brightness, ease-in.
static const int LAUNCH_FADE_START = 18;
static const int LAUNCH_FADE_FRAMES = 24;
// - Frames 42 to 48: hold white, then start the game.
static const int LAUNCH_GO_FRAME = 48;
// B calls the launch off while the screens are not fully white yet. Then the
// screens fade back to normal this quickly...
static const int LAUNCH_CANCEL_FADE_FRAMES = 8;
// ...and if the game could not be started, they fade back from white this
// quickly before the message saying why shows up.
static const int LAUNCH_FAIL_FADE_FRAMES = 12;
// When the DSi is switched on, the menu fades in from black over 16 frames
// after the splash.
static const int MENU_FADE_IN_FRAMES = 16;

// Frames since A or PLAY was pressed, or -1 when no game is being started.
static int launchFrame = -1;
// How bright both screens are: -4096 = black, 0 = normal, 4096 = white.
static Tween screenFade;
// Why the last launch failed. It waits here until the screens are back to
// normal, then shows in a message. Empty when there is nothing to show.
static std::string launchError;

// Moves the launch animation forward by one frame, and starts its later parts
// on time.
static void stepLaunch(void) {
	if (launchFrame < 0) {
		return;
	}
	launchFrame = launchFrame + 1;
	if (launchFrame == LAUNCH_FLY_START) {
		sceneTileFly();
	}
	if (launchFrame == LAUNCH_FADE_START) {
		tweenStart(screenFade, 0, 4096, LAUNCH_FADE_FRAMES, EASE_IN_CUBIC);
	}
}

// Stops the launch animation: the tile goes back to its place, and the screens
// fade back to normal over 'fadeBackFrames' frames.
static void callOffLaunch(int fadeBackFrames) {
	launchFrame = -1;
	sceneTileHome();
	tweenAim(screenFade, 0, fadeBackFrames, EASE_OUT_CUBIC);
}

// At the end of the launch animation, starts the game.
static void finishLaunch(void) {
	if (launchFrame < LAUNCH_GO_FRAME) {
		return;
	}
	// The screens have been white since frame 42. The selection cannot change
	// during the launch (the D-pad and touch are ignored), so this is still the
	// game that was picked. launchGame saves it and the tab first, so the menu
	// comes back to it, and only returns if the game could not be started.
	// The marker file goes on the SD card before any of that, so when the game
	// exits, the menu knows it is coming back from it.
	std::string error;
	noteGameStarting();
	launchGame(*current(), error);
	// Still here, so it failed. The game never ran, so take the marker away
	// again. Then fade back from white, and say why after that.
	remove(zjPath(PLAYING_MARKER_FILE).c_str());
	launchError = error;
	callOffLaunch(LAUNCH_FAIL_FADE_FRAMES);
}

// After a failed launch, says why once the screens are back to normal (the
// message must never show while they are white), then puts the menu's bottom
// screen back.
static void showLaunchError(void) {
	if (launchError.empty() || !tweenDone(screenFade)) {
		return;
	}
	popup("Couldn't start", launchError);
	bottomRedraw();
	launchError.clear();
}

// ---------------------------------------------------------------- return from a game

// Coming back from a game is a short animation too (docs/feel.md, "3. Return
// from a game"). There is no splash: both screens start white, with the wheel
// already on the saved game. It is counted in frames from the start of the
// fade from white.
// Before the fade starts, the menu runs this many frames under full white.
// The top screen loads one game icon per frame (9 tiles) and the bottom screen
// paints one list row per frame, so without this wait the fade would show
// icons and rows popping in.
static const int RETURN_WARMUP_FRAMES = 10;
// - Frames 0 to 24: both screens fade from white to normal, ease-out. The
//   gondolas get a gentle swing as the fade starts.
static const int RETURN_FADE_FRAMES = 24;
// - Frames 8 to 20: the selected tile grows from 0.9 to full size with
//   ease-out back (scene.cpp holds its length, 12 frames).
static const int RETURN_POP_START = 8;

// True while the return animation still has something left to start.
static bool returnRunning = false;
// Frames since the fade from white started. It starts at -RETURN_WARMUP_FRAMES
// (during the wait under full white), so it reaches 0 when the fade starts.
static int returnFrame = 0;

// Moves the return animation forward by one frame, and starts its parts on time.
static void stepReturn(void) {
	if (!returnRunning) {
		return;
	}
	returnFrame = returnFrame + 1;
	if (returnFrame == 0) {
		tweenStart(screenFade, 4096, 0, RETURN_FADE_FRAMES, EASE_OUT_CUBIC);
		sceneSwingGondolas();
	}
	if (returnFrame == RETURN_POP_START) {
		sceneTilePop();
		// that was the last part: the rest plays out by itself
		returnRunning = false;
	}
}

// Ends the return animation at once, for a launch that starts before it is
// over: the tile is sent on its way to full size, and if the screens are still
// parked on white, they start fading from it. (The launch then fades them
// back to white itself.)
static void endReturn(void) {
	if (!returnRunning) {
		return;
	}
	if (returnFrame < 0) {
		tweenStart(screenFade, 4096, 0, RETURN_FADE_FRAMES, EASE_OUT_CUBIC);
	}
	sceneTilePop();
	returnRunning = false;
}

// ---------------------------------------------------------------- actions

// Each of these is one thing the player can do. The real buttons and the touch
// screen both call them, so both ways work the same.

// Starts the launch animation for the selected game. The main loop starts the
// game itself when the animation is over.
static void startSelectedGame(void) {
	// no game in this tab
	if (!current()) {
		return;
	}
	// a launch is already running
	if (launchFrame >= 0) {
		return;
	}
	// the last launch failed, and its message has not been shown yet
	if (!launchError.empty()) {
		return;
	}
	// the menu is still coming back from the last game: finish that first
	endReturn();
	bottomPressButton(TAP_PLAY);
	sceneTileDip();
	launchFrame = 0;
}

// Marks the selected game as a favorite, or takes the mark away.
static void toggleSelectedFavorite(void) {
	Game* game = current();
	if (!game) {
		return;
	}
	bottomPressButton(TAP_FAVE);
	toggleFavorite(*game);
	// on the FAVES tab the game leaves the list right away
	if (tabs[tabIdx] == TAB_FAV) {
		buildList();
	}
}

// Opens the settings screen, and puts the menu back on both screens afterwards.
static void openSettings(void) {
	bottomPressButton(TAP_MENU);
	settingsMenu();
	buildList();
	showMenuAgain();
}

// After a tab change, the wheel starts 1.5 games to the side and turns onto the
// selected game over 18 frames (0.3 seconds), so the new set of games slides in.
static const int TAB_SPIN_FRAMES = 18;
// When the DSi is switched on, the wheel starts 3 games to the side and turns
// into place over 36 frames (0.6 seconds).
static const int START_SPIN_FRAMES = 36;

// Switches to tab number 'newTab' (counted from the left, starting at 0).
static void changeTab(int newTab) {
	if (newTab == tabIdx) {
		return;
	}
	tabIdx = newTab;
	settings.lastTab = tabIdx;
	buildList();
	// nudge the wheel so the new set of games slides in
	sceneSpinIn(sel, 3, TAB_SPIN_FRAMES);
}

// Works out what a tap on the touch screen hit, and does what it asks for.
static void handleTouch(void) {
	touchPosition touch;
	touchRead(&touch);
	int index = 0;
	Tap tap = bottomTap(touch.px, touch.py, &index);

	if (tap == TAP_TAB) {
		changeTab(index);
	} else if (tap == TAP_ROW) {
		// tapping the selected game starts it, tapping another one selects it
		if (index == sel) {
			startSelectedGame();
		} else {
			sel = index;
		}
	} else if (tap == TAP_FAVE) {
		toggleSelectedFavorite();
	} else if (tap == TAP_MENU) {
		openSettings();
	} else if (tap == TAP_PLAY) {
		startSelectedGame();
	}
}

// ---------------------------------------------------------------- main

// Counts screen refreshes (60 a second), so the animation keeps its speed
// even if drawing a frame takes too long now and then.
static volatile u32 refreshCount = 0;
static void onScreenRefresh(void) {
	refreshCount = refreshCount + 1;
}

int main(int argc, char** argv) {
	// Tapping POWER while in the menu goes back to the DSi system menu
	pmClearResetJumpTarget();

	// Both screens start white. The DSi shows white screens while it loads the
	// menu, and the menu cannot tell yet whether a game just exited (it has to
	// read the SD card first). If one did, the screens must stay white until
	// the menu fades in, with no dark flicker in between. If not, the splash
	// below starts from black by itself.
	setScreenFade(16);

	gfxInit();
	sceneInit();
	bottomInit();
	// A held button repeats after 18 frames, then every 6 frames.
	keysSetRepeat(18, 6);

	if (!libraryInit()) {
		splash();
		popup("No SD card", "Couldn't read the SD card. Turn the DSi off, check the card, and try again.");
		while (pmMainLoop()) swiWaitForVBlank();
		return 0;
	}
	T = &themes[settings.theme % themeCount];

	// When a game or app exits, come back to this menu (not /BOOT.NDS)
	struct stat st;
	std::string self = zjPath("zachjake.nds");
	if (stat(self.c_str(), &st) == 0) setReturnFile(self.c_str());
	else if (argc > 0 && argv[0] && (strstr(argv[0], "zachjake") || strstr(argv[0], "ZACHJAKE"))) setReturnFile(argv[0]);
	if (isDSiMode()) setCpuClock(settings.fastCpu);

	// Did a game just exit? Then there is no splash: both screens stay white
	// while the menu gets ready. (The "finding games" picture is still painted
	// during the scan, but nobody sees it under the white.)
	bool returning = cameBackFromGame();
	if (!returning) {
		splash();
	}
	emulatorsInit();
	tabIdx = settings.lastTab;
	rescan();

	if (returning) {
		// Coming back from a game: uncover the 3D scene and the bottom screen's
		// tabs and list under the white, put the wheel on the saved game, and let
		// the main loop below run the return animation.
		showMenuAgain();
		tweenSet(screenFade, 4096);
		sceneArrive(visible, sel);
		returnRunning = true;
		returnFrame = -RETURN_WARMUP_FRAMES;
		// A button still held from quitting the game (START, A) must not count as
		// a new press in the menu, so read the buttons once now. The main loop
		// then only sees presses that start after this.
		scanKeys();
	} else {
		// Go from the splash picture to the menu: fade to black, uncover the 3D scene
		// and the bottom screen's tabs and list, and let the main loop below fade back in.
		for (int level = 0; level <= 16; level++) {
			setScreenFade(-level);
			swiWaitForVBlank();
		}
		showMenuAgain();
		tweenStart(screenFade, -4096, 0, MENU_FADE_IN_FRAMES, LINEAR);
		// start the wheel 3 games to the side, so it spins into place
		sceneSpinIn(sel, -6, START_SPIN_FRAMES);
	}
	irqSet(IRQ_VBLANK, onScreenRefresh);
	u32 lastRefreshCount = refreshCount;

	// For the speed check: a stopwatch that counts 33,513,982 ticks a second,
	// which is 560,190 ticks for each screen refresh.
	cpuStartTiming(0);
	const u32 TICKS_PER_FRAME = 560190;
	int framesThisSecond = 0;      // frames drawn since the last speed report
	int refreshesThisSecond = 0;   // screen refreshes since the last speed report
	u32 busyTicksThisSecond = 0;
	u32 peakTicksThisSecond = 0;

	int lastMinute = -1;
	while (pmMainLoop()) {
		swiWaitForVBlank();
		u32 workStartTicks = cpuGetTiming();
		// The bottom screen goes first, so its sliding parts move while the screen
		// is between two pictures. It shows how things stood at the end of the last
		// time round, one 60th of a second ago, which nobody can see.
		bottomDraw(tabIdx, visible, sel);
		scanKeys();
		int down = keysDown();
		int rep = keysDownRepeat();
		Game* selectedBefore = current();

		// How many screen refreshes went by since the last time around (normally 1).
		// After a popup or the settings screen it can be a lot, so cap it.
		int framesPassed = refreshCount - lastRefreshCount;
		lastRefreshCount = lastRefreshCount + framesPassed;
		if (framesPassed > 4) {
			framesPassed = 4;
		}

		// ---- buttons and touch
		// A D-pad move is a "held repeat" when it comes from holding the D-pad
		// down, not from a fresh press. The wheel turns quicker for those.
		int dpadKeys = KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT;
		bool dpadRepeated = (rep & dpadKeys) != 0;
		bool dpadPressed = (down & dpadKeys) != 0;
		bool heldRepeat = dpadRepeated && !dpadPressed;
		bool dpadHeld = (keysHeld() & dpadKeys) != 0;
		if (launchFrame >= 0) {
			// A game is being started. The launch is set on the game that was
			// picked, so every button and tap is ignored, except B: it calls the
			// launch off, as long as the screens are not fully white yet.
			bool screensWhite = launchFrame >= LAUNCH_FADE_START + LAUNCH_FADE_FRAMES;
			if ((down & KEY_B) && !screensWhite) {
				callOffLaunch(LAUNCH_CANCEL_FADE_FRAMES);
			}
		} else {
			if (rep & (KEY_UP | KEY_LEFT)) {
				moveSel(-1);
			}
			if (rep & (KEY_DOWN | KEY_RIGHT)) {
				moveSel(1);
			}
			int tabCount = tabs.size();
			if (down & KEY_R) {
				changeTab((tabIdx + 1) % tabCount);
			} else if (down & KEY_L) {
				changeTab((tabIdx + tabCount - 1) % tabCount);
			}
			if (down & KEY_X) {
				toggleSelectedFavorite();
			}
			if (down & KEY_Y) {
				sortRecentFirst = !sortRecentFirst;
				buildList();
				popup("Sorting", sortRecentFirst ? "Recently played games first." : "A to Z.");
				bottomRedraw();
			}
			if (down & KEY_START) {
				openSettings();
			}
			if (down & KEY_TOUCH) {
				handleTouch();
			}
			// A goes last. Once a launch has started, nothing else may change the
			// selected game, and the other buttons above can (X on the FAVES tab,
			// tapping a row).
			if (down & KEY_A) {
				startSelectedGame();
			}
		}

		// ---- both screens: move the animation forward
		for (int frame = 0; frame < framesPassed; frame++) {
			sceneStep(visible, sel, heldRepeat, dpadHeld);
			bottomStep(tabIdx, sel, visible.size());
			tweenStep(screenFade);
			stepLaunch();
			stepReturn();
		}

		// ---- top screen: draw the 3D scene fresh
		sceneDraw(visible);

		// ---- top screen text
		// a new game got selected: start its title's slide-in over
		if (current() != selectedBefore) {
			titleAnim = 0;
		}
		if (titleAnim < TITLE_ANIM_FRAMES) {
			titleAnim = titleAnim + framesPassed;
			if (titleAnim > TITLE_ANIM_FRAMES) {
				titleAnim = TITLE_ANIM_FRAMES;
			}
			titleDirty = true;
		}
		// The arrows wiggle 1 pixel each way, a little under once a second.
		// 435 is how far the wave's angle moves per frame for the prototype's sin(time * 5).
		int wiggle = sinLerp((s16)(refreshCount * 435));
		int newNudge = (wiggle * 3 / 2 + 2048) >> 12;
		if (newNudge != arrowNudge) {
			arrowNudge = newNudge;
			titleDirty = true;
		}
		// the clock: redraw the header when the minute changes
		time_t now = time(NULL);
		int minute = localtime(&now)->tm_min;
		if (minute != lastMinute) {
			lastMinute = minute;
			headerDirty = true;
		}
		// the speed check shows while SELECT is held
		bool selectHeld = keysHeld() & KEY_SELECT;
		if (selectHeld != showSpeed) {
			showSpeed = selectHeld;
			headerDirty = true;
		}
		// a button press or a tap may have changed what the title strip shows
		// (the favorite star, the "3/14" count, a different tab)
		if (down) {
			titleDirty = true;
		}
		if (headerDirty) {
			drawHeader();
			headerDirty = false;
		}
		if (titleDirty) {
			drawTitleArea();
			titleDirty = false;
		}

		// ---- both screens: how bright they are
		// The fade's -4096 to 4096 becomes the brightness levels -16 to 16,
		// rounded to the nearest level.
		int fadeLevel = (tweenValue(screenFade) * 16 + 2048) >> 12;
		setScreenFade(fadeLevel);

		// ---- the launch: start the game once the screens have been white for a
		// moment, or, after a failed launch, say why once they are back to normal
		finishLaunch();
		showLaunchError();

		// ---- speed check: once a second, work out the numbers for the header
		u32 workTicks = cpuGetTiming() - workStartTicks;
		busyTicksThisSecond = busyTicksThisSecond + workTicks;
		if (workTicks > peakTicksThisSecond) {
			peakTicksThisSecond = workTicks;
		}
		framesThisSecond = framesThisSecond + 1;
		refreshesThisSecond = refreshesThisSecond + framesPassed;
		if (refreshesThisSecond >= 60) {
			measuredFps = framesThisSecond * 60 / refreshesThisSecond;
			busyPercent = (busyTicksThisSecond / framesThisSecond) * 100 / TICKS_PER_FRAME;
			peakBusyPercent = peakTicksThisSecond / (TICKS_PER_FRAME / 100);
			framesThisSecond = 0;
			refreshesThisSecond = 0;
			busyTicksThisSecond = 0;
			peakTicksThisSecond = 0;
			if (showSpeed) {
				headerDirty = true;
			}
		}
	}
	saveSettings();
	return 0;
}
