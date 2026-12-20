// Zach Jake Menu - a custom home menu for the Nintendo DSi.
//
// Top screen:    a 3D night park where the games ride a Ferris wheel (scene.cpp),
//                with the clock, battery and the selected game's name over it.
// Bottom screen: tabs for each system, the game list, and touch buttons.
//
// Controls: D-pad = turn the wheel, L/R = change tab, A = play, X = favorite,
//           Y = sort by name/recent, START = settings, B = back.
//           Hold SELECT to see how fast the menu is running.
#include <nds.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <algorithm>
#include "gfx.h"
#include "scene.h"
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
static int sel = 0, scroll = 0;
static int tabScrollX = 0;
static bool sortRecentFirst = false;

static const int ROWS = 4, ROW_H = 34, LIST_Y = 26;
static const int BAR_Y = 164;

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
	scroll = std::max(0, std::min(sel - 1, (int)visible.size() - ROWS));
}

static Game* current(void) {
	if (sel < 0 || sel >= (int)visible.size()) return nullptr;
	return &games[visible[sel]];
}

static void moveSel(int d) {
	if (visible.empty()) return;
	sel = std::max(0, std::min((int)visible.size() - 1, sel + d));
	if (sel < scroll) scroll = sel;
	if (sel >= scroll + ROWS) scroll = sel - ROWS + 1;
}

// ---------------------------------------------------------------- drawing helpers

static void drawTriangle(Canvas s, int cx, int cy, int size, bool up, u16 c) {
	for (int i = 0; i < size; i++) {
		int y = up ? cy - size / 2 + i : cy + size / 2 - i;
		fillRect(s, cx - i, y, i * 2 + 1, 1, c);
	}
}

static void drawStar(Canvas s, int x, int y, u16 c) {  // small 9x9 star
	static const char* star[9] = {
		"....#....", "....#....", "...###...", "#########", ".#######.",
		"..#####..", "..##.##..", ".##...##.", ".#.....#.",
	};
	for (int j = 0; j < 9; j++)
		for (int i = 0; i < 9; i++)
			if (star[j][i] == '#') fillRect(s, x + i, y + j, 1, 1, c);
}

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
	if (sel > 0) {
		drawText(TOP, 8 - arrowNudge, 158, "<", SMALL, TOP_ACCENT);
	}
	if (sel < (int)visible.size() - 1) {
		drawText(TOP, 248 - textWidth(">", SMALL) + arrowNudge, 158, ">", SMALL, TOP_ACCENT);
	}

	gfxFlushRows(TOP, TITLE_AREA_Y, TITLE_AREA_HEIGHT);
}

// ---------------------------------------------------------------- bottom screen

struct Button { int x, w; const char* label; };
static const Button buttons[] = {
	{4, 36, nullptr}, {44, 36, nullptr}, {84, 50, "FAVE"}, {138, 52, "MENU"}, {194, 58, "PLAY"},
};

static int tabX(int i) {  // x position of tab i before scrolling
	int x = 4;
	for (int j = 0; j < i; j++) x += textWidth(tabName(tabs[j]), SMALL) + 16;
	return x;
}

static void drawBottom(void) {
	// The background (the gradient plus the tinted strip behind the tabs) takes
	// about three frames' worth of time to work out, which made the wheel on the
	// top screen stutter. So it is worked out once per theme and kept as a
	// picture that is copied back each time.
	static u16 savedBackground[SCREEN_W * SCREEN_H];
	static const Theme* savedTheme = nullptr;
	if (savedTheme != T) {
		gradientV(BOTTOM, 0, 0, 256, 192, T->bgBottom, T->bgTop);
		blendRect(BOTTOM, 0, 0, 256, 22, T->panel, 200);
		memcpy(savedBackground, gfxBuffer(BOTTOM), sizeof(savedBackground));
		savedTheme = T;
	} else {
		memcpy(gfxBuffer(BOTTOM), savedBackground, sizeof(savedBackground));
	}

	// tab bar (scrolls so the chosen tab is always visible)
	int selX = tabX(tabIdx), selW = textWidth(tabName(tabs[tabIdx]), SMALL) + 12;
	if (selX - tabScrollX < 4) tabScrollX = selX - 4;
	if (selX + selW - tabScrollX > 252) tabScrollX = selX + selW - 252;
	for (int i = 0; i < (int)tabs.size(); i++) {
		int x = tabX(i) - tabScrollX;
		int w = textWidth(tabName(tabs[i]), SMALL) + 12;
		if (x > 256 || x + w < 0) continue;
		if (i == tabIdx) {
			fillRoundRect(BOTTOM, x, 3, w, 16, 8, T->accent);
			drawText(BOTTOM, x + 6, 4, tabName(tabs[i]), SMALL, T->onAccent);
		} else {
			drawText(BOTTOM, x + 6, 4, tabName(tabs[i]), SMALL, T->dim);
		}
	}

	// game list
	if (visible.empty()) {
		drawTextCentered(BOTTOM, 128, 80, "Empty", BIG, T->dim);
	}
	for (int r = 0; r < ROWS; r++) {
		int i = scroll + r;
		if (i >= (int)visible.size()) break;
		Game& g = games[visible[i]];
		int y = LIST_Y + r * ROW_H;
		bool on = i == sel;
		fillRoundRect(BOTTOM, 4, y, 240, ROW_H - 3, 6, on ? T->accent : T->panel);
		drawGameArt(BOTTOM, 6, y, g, 1);
		u16 tc = on ? T->onAccent : T->text;
		drawText(BOTTOM, 42, y + 3, g.title.c_str(), SMALL, tc, 186);
		drawText(BOTTOM, 42, y + 16, systemInfo(g.system).name, SMALL, on ? mixColor(T->onAccent, T->accent, 90) : T->dim, 170);
		if (g.favorite) drawStar(BOTTOM, 230, y + 4, on ? T->onAccent : col(255, 210, 40));
	}

	// scroll bar
	if ((int)visible.size() > ROWS) {
		int trackH = ROWS * ROW_H - 3;
		int barH = std::max(12, trackH * ROWS / (int)visible.size());
		int barY = LIST_Y + (trackH - barH) * scroll / ((int)visible.size() - ROWS);
		fillRoundRect(BOTTOM, 248, LIST_Y, 5, trackH, 2, mixColor(T->panel, col(0, 0, 0), 80));
		fillRoundRect(BOTTOM, 248, barY, 5, barH, 2, T->accent);
	}

	// touch buttons
	for (int b = 0; b < 5; b++) {
		const Button& bt = buttons[b];
		bool play = b == 4;
		fillRoundRect(BOTTOM, bt.x, BAR_Y, bt.w, 24, 8, play ? T->accent : T->panel);
		u16 c = play ? T->onAccent : T->text;
		if (b == 0) drawTriangle(BOTTOM, bt.x + bt.w / 2, BAR_Y + 12, 7, true, c);
		else if (b == 1) drawTriangle(BOTTOM, bt.x + bt.w / 2, BAR_Y + 12, 7, false, c);
		else drawTextCentered(BOTTOM, bt.x + bt.w / 2, BAR_Y + 5, bt.label, SMALL, c);
	}
}

// ---------------------------------------------------------------- popups

static void waitRelease(void) {
	while (pmMainLoop()) {
		swiWaitForVBlank();
		scanKeys();
		if (!keysHeld()) break;
	}
}

static void popup(const char* title, const std::string& text) {
	waitRelease();
	drawBottom();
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
			clearTopText();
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
			clearTopText();
			return;
		}
	}
}

// ---------------------------------------------------------------- splash

static void splash(void) {
	setFade(16);
	gradientV(TOP, 0, 0, 256, 192, T->bgTop, T->bgBottom);
	fillRoundRect(TOP, 38, 52, 180, 88, 16, T->panel);
	drawTextCentered(TOP, 128, 66, "ZACH JAKE", BIG, T->text);
	fillRect(TOP, 70, 92, 116, 2, T->accent);
	drawTextCentered(TOP, 128, 100, "MENU", BIG, T->accent);
	drawTextCentered(TOP, 128, 170, "v" MENU_VERSION, SMALL, T->dim);
	gradientV(BOTTOM, 0, 0, 256, 192, T->bgBottom, T->bgTop);
	drawTextCentered(BOTTOM, 128, 86, "Starting up...", SMALL, T->dim);
	gfxFlush();
	for (int i = 16; i >= 0; i--) { setFade(i); swiWaitForVBlank(); swiWaitForVBlank(); }
}

// ---------------------------------------------------------------- main

// Counts screen refreshes (60 a second), so the animation keeps its speed
// even if drawing a frame takes too long now and then.
static volatile u32 refreshCount = 0;
static void onScreenRefresh(void) {
	refreshCount = refreshCount + 1;
}

static void handleTouch(void) {
	touchPosition tp;
	touchRead(&tp);
	int x = tp.px, y = tp.py;

	if (y < 22) {  // tabs
		for (int i = 0; i < (int)tabs.size(); i++) {
			int tx = tabX(i) - tabScrollX;
			int w = textWidth(tabName(tabs[i]), SMALL) + 12;
			if (x >= tx && x < tx + w) { tabIdx = i; buildList(); settings.lastTab = tabIdx; return; }
		}
		return;
	}
	if (y >= LIST_Y && y < LIST_Y + ROWS * ROW_H && x < 246) {  // list rows
		int i = scroll + (y - LIST_Y) / ROW_H;
		if (i >= (int)visible.size()) return;
		if (i == sel) {  // tapping the selected game starts it
			std::string err;
			launchGame(*current(), err);
			popup("Couldn't start", err);
		} else {
			sel = i;
		}
		return;
	}
	if (y >= BAR_Y) {  // buttons
		for (int b = 0; b < 5; b++) {
			if (x < buttons[b].x || x >= buttons[b].x + buttons[b].w) continue;
			if (b == 0) moveSel(-ROWS);
			if (b == 1) moveSel(ROWS);
			if (b == 2 && current()) toggleFavorite(*current());
			if (b == 3) settingsMenu();
			if (b == 4 && current()) {
				std::string err;
				launchGame(*current(), err);
				popup("Couldn't start", err);
			}
		}
	}
}

int main(int argc, char** argv) {
	// Tapping POWER while in the menu goes back to the DSi system menu
	pmClearResetJumpTarget();

	gfxInit();
	sceneInit();
	keysSetRepeat(20, 5);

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

	splash();
	emulatorsInit();
	tabIdx = settings.lastTab;
	rescan();

	// Go from the splash picture to the menu: fade to black, uncover the 3D scene,
	// and let the main loop below fade back in.
	for (int level = 0; level <= 16; level++) {
		setFade(level);
		swiWaitForVBlank();
	}
	clearTopText();
	int fadeLevel = 16;
	// start the wheel 3 games to the side, so it spins into place
	sceneSetCarousel(sel, -6);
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

	bool changed = true;   // true when a button or tap may have changed what the menu shows
	int lastMinute = -1;
	while (pmMainLoop()) {
		swiWaitForVBlank();
		u32 workStartTicks = cpuGetTiming();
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
		if (rep & (KEY_UP | KEY_LEFT)) { moveSel(-1); changed = true; }
		if (rep & (KEY_DOWN | KEY_RIGHT)) { moveSel(1); changed = true; }
		if (down & (KEY_L | KEY_R)) {
			int n = tabs.size();
			tabIdx = (tabIdx + (down & KEY_R ? 1 : n - 1)) % n;
			settings.lastTab = tabIdx;
			buildList();
			// nudge the wheel so the new set of games slides in
			sceneSetCarousel(sel, 3);
			changed = true;
		}
		if ((down & KEY_A) && current()) {
			std::string err;
			launchGame(*current(), err);   // only comes back if it failed
			popup("Couldn't start", err);
			changed = true;
		}
		if ((down & KEY_X) && current()) {
			toggleFavorite(*current());
			if (tabs[tabIdx] == TAB_FAV) buildList();
			changed = true;
		}
		if (down & KEY_Y) {
			sortRecentFirst = !sortRecentFirst;
			buildList();
			popup("Sorting", sortRecentFirst ? "Recently played games first." : "A to Z.");
			changed = true;
		}
		if (down & KEY_START) { settingsMenu(); buildList(); changed = true; }
		if (down & KEY_TOUCH) { handleTouch(); if (tabs[tabIdx] == TAB_FAV) buildList(); changed = true; }

		// ---- top screen: move the animation forward, then draw the 3D scene fresh
		for (int frame = 0; frame < framesPassed; frame++) {
			sceneStep(sel);
		}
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
		if (changed) {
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

		// ---- bottom screen: only redrawn when something changed
		if (changed) {
			drawBottom();
			gfxFlushRows(BOTTOM, 0, SCREEN_H);
			changed = false;
		}

		if (fadeLevel > 0) {
			fadeLevel = fadeLevel - 1;
			setFade(fadeLevel);
		}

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
