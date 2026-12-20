// Zach Jake Menu - a custom home menu for the Nintendo DSi.
//
// Top screen:    clock, battery, and a big view of the selected game.
// Bottom screen: tabs for each system, the game list, and touch buttons.
//
// Controls: D-pad = move, L/R = change tab, A = play, X = favorite,
//           Y = sort by name/recent, START = settings, B = back.
#include <nds.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <algorithm>
#include "gfx.h"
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

static void drawTriangle(Screen s, int cx, int cy, int size, bool up, u16 c) {
	for (int i = 0; i < size; i++) {
		int y = up ? cy - size / 2 + i : cy + size / 2 - i;
		fillRect(s, cx - i, y, i * 2 + 1, 1, c);
	}
}

static void drawStar(Screen s, int x, int y, u16 c) {  // small 9x9 star
	static const char* star[9] = {
		"....#....", "....#....", "...###...", "#########", ".#######.",
		"..#####..", "..##.##..", ".##...##.", ".#.....#.",
	};
	for (int j = 0; j < 9; j++)
		for (int i = 0; i < 9; i++)
			if (star[j][i] == '#') fillRect(s, x + i, y + j, 1, 1, c);
}

static void drawBattery(Screen s, int x, int y) {
	unsigned st = pmGetBatteryState();
	int level = PM_BATT_LEVEL(st);
	bool charging = st & PM_BATT_CHARGING;
	fillRoundRect(s, x, y, 24, 12, 2, T->text);
	fillRect(s, x + 24, y + 3, 2, 6, T->text);
	fillRect(s, x + 2, y + 2, 20, 8, T->bgTop);
	int w = (level * 20 + 14) / 15;
	u16 c = level <= 3 ? col(255, 70, 60) : (charging ? col(255, 210, 40) : col(90, 220, 110));
	if (w > 0) fillRect(s, x + 2, y + 2, w, 8, c);
}

// Badge used for games without a DS icon (GBA, SNES, ...)
static void drawBadge(Screen s, int x, int y, int size, int sys) {
	const SystemInfo& si = systemInfo(sys);
	fillRoundRect(s, x, y, size, size, size / 5, si.color);
	blendRect(s, x + 2, y + size / 2, size - 4, size / 2 - 2, col(0, 0, 0), 50);
	FontSize f = size >= 48 ? BIG : SMALL;
	drawTextCentered(s, x + size / 2, y + (size - fontHeight(f)) / 2, si.tab, f, col(255, 255, 255));
}

static void drawGameArt(Screen s, int x, int y, Game& g, int scale) {
	loadGameInfo(g);
	if (g.hasIcon) drawNdsIcon(s, x, y, g.iconTiles, g.iconPal, scale);
	else drawBadge(s, x, y, 32 * scale, g.system);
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

// ---------------------------------------------------------------- top screen

static void drawTop(void) {
	gradientV(TOP, 0, 0, 256, 192, T->bgTop, T->bgBottom);

	// header bar
	blendRect(TOP, 0, 0, 256, 20, T->panel, 200);
	drawText(TOP, 6, 4, "ZACH JAKE MENU", SMALL, T->accent);
	time_t now = time(NULL);
	struct tm* tm = localtime(&now);
	char clock[16];
	int h12 = tm->tm_hour % 12 == 0 ? 12 : tm->tm_hour % 12;
	snprintf(clock, sizeof(clock), "%d:%02d %s", h12, tm->tm_min, tm->tm_hour < 12 ? "AM" : "PM");
	drawText(TOP, 256 - 36 - textWidth(clock, SMALL), 4, clock, SMALL, T->text);
	drawBattery(TOP, 256 - 30, 4);

	Game* g = current();
	if (!g) {
		drawTextCentered(TOP, 128, 70, games.empty() ? "No games found" : "Nothing here yet", BIG, T->text);
		const char* hint = games.empty() ? "Put games on the SD card, then pick Rescan in Settings."
		                                 : (tabs[tabIdx] == TAB_FAV ? "Press X on a game to add it here."
		                                                            : "Games you play show up here.");
		int y = 100;
		for (auto& l : wrap(hint, 220, SMALL)) { drawTextCentered(TOP, 128, y, l.c_str(), SMALL, T->dim); y += 14; }
		return;
	}

	// card with the game's art and name
	fillRoundRect(TOP, 10, 30, 236, 110, 10, T->panel);
	fillRoundRect(TOP, 20, 40, 88, 88, 8, mixColor(T->panel, col(0, 0, 0), 60));
	drawGameArt(TOP, 32, 52, *g, 2);

	auto lines = wrap(g->title, 126, BIG);
	int y = 44;
	for (int i = 0; i < (int)lines.size() && i < 3; i++) {
		drawText(TOP, 116, y, lines[i].c_str(), BIG, T->text, 126);
		y += 22;
	}
	drawText(TOP, 116, y + 2, g->sub.c_str(), SMALL, T->dim, 126);

	// system pill
	const SystemInfo& si = systemInfo(g->system);
	int pw = textWidth(si.name, SMALL) + 14;
	fillRoundRect(TOP, 116, 116, pw, 16, 8, si.color);
	drawText(TOP, 123, 117, si.name, SMALL, col(255, 255, 255));
	if (g->favorite) drawStar(TOP, 116 + pw + 6, 119, col(255, 210, 40));

	// file path
	std::string path = g->path;
	if (path.compare(0, sdRoot.size(), sdRoot) == 0) path = "/" + path.substr(sdRoot.size());
	drawText(TOP, 14, 146, path.c_str(), SMALL, T->dim, 228);

	// controls help + count
	blendRect(TOP, 0, 172, 256, 20, T->panel, 200);
	drawText(TOP, 6, 176, "A Play   X Fave   START Menu", SMALL, T->dim, 200);
	char count[24];
	snprintf(count, sizeof(count), "%d/%d", sel + 1, (int)visible.size());
	drawText(TOP, 250 - textWidth(count, SMALL), 176, count, SMALL, T->text);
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
	gradientV(BOTTOM, 0, 0, 256, 192, T->bgBottom, T->bgTop);

	// tab bar (scrolls so the chosen tab is always visible)
	int selX = tabX(tabIdx), selW = textWidth(tabName(tabs[tabIdx]), SMALL) + 12;
	if (selX - tabScrollX < 4) tabScrollX = selX - 4;
	if (selX + selW - tabScrollX > 252) tabScrollX = selX + selW - 252;
	blendRect(BOTTOM, 0, 0, 256, 22, T->panel, 200);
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
	drawTop();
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
	buildTabs();
	buildList(settings.lastPath);
}

// ---------------------------------------------------------------- settings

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

	bool dirty = true;
	int lastMinute = -1;
	while (pmMainLoop()) {
		swiWaitForVBlank();
		scanKeys();
		int down = keysDown();
		int rep = keysDownRepeat();

		if (rep & KEY_UP) { moveSel(-1); dirty = true; }
		if (rep & KEY_DOWN) { moveSel(1); dirty = true; }
		if (rep & KEY_LEFT) { moveSel(-ROWS); dirty = true; }
		if (rep & KEY_RIGHT) { moveSel(ROWS); dirty = true; }
		if (down & (KEY_L | KEY_R)) {
			int n = tabs.size();
			tabIdx = (tabIdx + (down & KEY_R ? 1 : n - 1)) % n;
			settings.lastTab = tabIdx;
			buildList();
			dirty = true;
		}
		if ((down & KEY_A) && current()) {
			std::string err;
			launchGame(*current(), err);   // only comes back if it failed
			popup("Couldn't start", err);
			dirty = true;
		}
		if ((down & KEY_X) && current()) {
			toggleFavorite(*current());
			if (tabs[tabIdx] == TAB_FAV) buildList();
			dirty = true;
		}
		if (down & KEY_Y) {
			sortRecentFirst = !sortRecentFirst;
			buildList();
			popup("Sorting", sortRecentFirst ? "Recently played games first." : "A to Z.");
			dirty = true;
		}
		if (down & KEY_START) { settingsMenu(); buildList(); dirty = true; }
		if (down & KEY_TOUCH) { handleTouch(); if (tabs[tabIdx] == TAB_FAV) buildList(); dirty = true; }

		time_t now = time(NULL);
		int minute = localtime(&now)->tm_min;
		if (minute != lastMinute) { lastMinute = minute; dirty = true; }

		if (dirty) {
			drawTop();
			drawBottom();
			gfxFlush();
			dirty = false;
		}
	}
	saveSettings();
	return 0;
}
