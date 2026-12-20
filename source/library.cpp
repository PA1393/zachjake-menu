// Zach Jake Menu - finds games on the SD card and remembers favorites/recents.
#include "library.h"
#include "gfx.h"
#include <fat.h>
#include <dirent.h>
#include <sys/stat.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <algorithm>

std::vector<Game> games;
std::string sdRoot = "sd:/";
Settings settings;

static std::vector<std::string> favorites;
static std::vector<std::string> recents;

static const SystemInfo systems[SYS_COUNT] = {
	{"DS",   "Nintendo DS",        col(90, 160, 255)},
	{"GBA",  "Game Boy Advance",   col(150, 100, 240)},
	{"SNES", "Super Nintendo",     col(230, 80, 90)},
	{"NES",  "Nintendo (NES)",     col(200, 60, 50)},
	{"GB",   "Game Boy / Color",   col(120, 190, 80)},
	{"SEGA", "Sega Genesis",       col(40, 110, 220)},
	{"SMS",  "Master System / GG", col(60, 180, 200)},
	{"PCE",  "PC Engine",          col(240, 150, 40)},
};

const SystemInfo& systemInfo(int sys) { return systems[sys]; }

std::string zjPath(const char* file) { return sdRoot + "zachjake/" + file; }

// ---------- small file helpers ----------

static std::vector<std::string> readLines(const std::string& path) {
	std::vector<std::string> out;
	FILE* f = fopen(path.c_str(), "r");
	if (!f) return out;
	char line[512];
	while (fgets(line, sizeof(line), f)) {
		size_t n = strlen(line);
		while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
		if (n) out.push_back(line);
	}
	fclose(f);
	return out;
}

static void writeLines(const std::string& path, const std::vector<std::string>& lines) {
	FILE* f = fopen(path.c_str(), "w");
	if (!f) return;
	for (auto& l : lines) fprintf(f, "%s\n", l.c_str());
	fclose(f);
}

// ---------- settings ----------

static void loadSettings(void) {
	for (auto& l : readLines(zjPath("settings.ini"))) {
		size_t eq = l.find('=');
		if (eq == std::string::npos) continue;
		std::string k = l.substr(0, eq), v = l.substr(eq + 1);
		if (k == "skin") settings.skin = atoi(v.c_str());
		else if (k == "sound") settings.sound = v == "1";
		else if (k == "fast_cpu") settings.fastCpu = v == "1";
		else if (k == "ds_games_use_nds_bootstrap") settings.dsGamesUseBootstrap = v == "1";
		else if (k == "last_path") settings.lastPath = v;
		else if (k == "last_tab") settings.lastTab = atoi(v.c_str());
	}
}

void saveSettings(void) {
	std::vector<std::string> l;
	l.push_back("skin=" + std::to_string(settings.skin));
	l.push_back(std::string("sound=") + (settings.sound ? "1" : "0"));
	l.push_back(std::string("fast_cpu=") + (settings.fastCpu ? "1" : "0"));
	l.push_back(std::string("ds_games_use_nds_bootstrap=") + (settings.dsGamesUseBootstrap ? "1" : "0"));
	l.push_back("last_path=" + settings.lastPath);
	l.push_back("last_tab=" + std::to_string(settings.lastTab));
	writeLines(zjPath("settings.ini"), l);
}

bool libraryInit(void) {
	if (!fatInitDefault()) return false;
	DIR* d = opendir("sd:/");
	if (d) { closedir(d); sdRoot = "sd:/"; }
	else sdRoot = "fat:/";
	mkdir((sdRoot + "zachjake").c_str(), 0777);
	loadSettings();
	favorites = readLines(zjPath("favorites.txt"));
	recents = readLines(zjPath("recent.txt"));
	return true;
}

// ---------- scanning ----------

static int systemForFile(const char* name) {
	const char* dot = strrchr(name, '.');
	if (!dot) return -1;
	const char* e = dot + 1;
	struct { const char* ext; int sys; } map[] = {
		{"nds", SYS_DS}, {"dsi", SYS_DS}, {"srl", SYS_DS},
		{"gba", SYS_GBA}, {"agb", SYS_GBA},
		{"sfc", SYS_SNES}, {"smc", SYS_SNES},
		{"nes", SYS_NES}, {"fds", SYS_NES},
		{"gb", SYS_GB}, {"gbc", SYS_GB}, {"sgb", SYS_GB},
		{"gen", SYS_GENESIS}, {"md", SYS_GENESIS}, {"smd", SYS_GENESIS},
		{"sms", SYS_SMS}, {"gg", SYS_SMS},
		{"pce", SYS_PCE},
	};
	for (auto& m : map)
		if (!strcasecmp(e, m.ext)) return m.sys;
	return -1;
}

// System folders that never have games in them
static bool skipFolder(const char* n) {
	static const char* skip[] = {
		"_nds", "_gba", "_wfwd", "private", "DCIM", "photo", "title", "ticket",
		"shared1", "shared2", "sys", "tmp", "import", "progress", "zachjake",
		"saves", "System Volume Information", "Nintendo 3DS", "3ds", "luma",
		"cheats", "boxart", "gm9", "_pycache_",
	};
	if (n[0] == '.') return true;
	for (auto s : skip)
		if (!strcasecmp(n, s)) return true;
	return false;
}

static std::string prettyName(const char* file) {
	std::string s = file;
	size_t dot = s.rfind('.');
	if (dot != std::string::npos) s = s.substr(0, dot);
	for (auto& c : s) if (c == '_') c = ' ';
	return s;
}

static void scanDir(const std::string& dir, int depth, void (*progress)(const char*, int)) {
	if (depth > 4 || games.size() >= 1500) return;
	DIR* d = opendir(dir.c_str());
	if (!d) return;
	if (progress) progress(dir.c_str(), games.size());
	std::vector<std::string> subdirs;
	struct dirent* e;
	while ((e = readdir(d))) {
		const char* n = e->d_name;
		if (!strcmp(n, ".") || !strcmp(n, "..")) continue;
		std::string full = dir + n;
		bool isDir = e->d_type == DT_DIR;
		if (e->d_type == DT_UNKNOWN) {
			struct stat st;
			isDir = stat(full.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
		}
		if (isDir) {
			if (!skipFolder(n)) subdirs.push_back(full + "/");
			continue;
		}
		int sys = systemForFile(n);
		if (sys < 0) continue;
		Game g;
		g.path = full;
		g.title = prettyName(n);
		g.system = sys;
		g.favorite = std::find(favorites.begin(), favorites.end(), full) != favorites.end();
		games.push_back(g);
		if (games.size() >= 1500) break;
	}
	closedir(d);
	for (auto& s : subdirs) scanDir(s, depth + 1, progress);
}

static std::string lower(std::string s) {
	for (auto& c : s) c = tolower(c);
	return s;
}

void libraryScan(void (*progress)(const char*, int)) {
	for (auto& g : games) { free(g.iconTiles); free(g.iconPal); }
	games.clear();
	scanDir(sdRoot, 0, progress);
	// Hide the menu itself and the tools it launches, so the list is only games
	games.erase(std::remove_if(games.begin(), games.end(), [](const Game& g) {
		std::string p = lower(g.path);
		return p.find("/zachjake") != std::string::npos || p.find("boot.nds") != std::string::npos ||
		       p.find("/emulators/") != std::string::npos || p.find("gbarunner2") != std::string::npos;
	}), games.end());
	std::sort(games.begin(), games.end(), [](const Game& a, const Game& b) {
		return lower(a.title) < lower(b.title);
	});
}

// ---------- DS banner (icon + title) ----------

static u32 rd32(const u8* p) { return p[0] | p[1] << 8 | p[2] << 16 | p[3] << 24; }

void loadGameInfo(Game& g) {
	if (g.iconLoaded) return;
	g.iconLoaded = true;
	if (g.system != SYS_DS) return;
	FILE* f = fopen(g.path.c_str(), "rb");
	if (!f) return;
	u8 hdr[0x70];
	if (fread(hdr, 1, sizeof(hdr), f) != sizeof(hdr)) { fclose(f); return; }
	memcpy(g.gameCode, hdr + 0x0C, 4);
	u32 arm7Load = rd32(hdr + 0x38);
	g.homebrew = !strcmp(g.gameCode, "####") || g.gameCode[0] == 0 || arm7Load >= 0x037F0000;
	u32 bannerOff = rd32(hdr + 0x68);
	if (bannerOff == 0 || fseek(f, bannerOff, SEEK_SET) != 0) { fclose(f); return; }
	static u8 banner[0x840];
	if (fread(banner, 1, sizeof(banner), f) != sizeof(banner)) { fclose(f); return; }
	fclose(f);

	g.iconTiles = (u8*)malloc(512);
	g.iconPal = (u16*)malloc(32);
	if (!g.iconTiles || !g.iconPal) return;
	memcpy(g.iconTiles, banner + 0x20, 512);
	memcpy(g.iconPal, banner + 0x220, 32);
	g.hasIcon = true;

	// English title (falls back to Japanese slot), up to 3 lines
	const u16* t = (const u16*)(banner + 0x240 + 256);
	if (t[0] == 0 || t[0] == 0xFFFF) t = (const u16*)(banner + 0x240);
	std::string lines[3];
	int line = 0;
	for (int i = 0; i < 128 && t[i] && t[i] != 0xFFFF && line < 3; i++) {
		if (t[i] == '\n') { line++; continue; }
		lines[line] += (t[i] >= 32 && t[i] < 127) ? (char)t[i] : '?';
	}
	if (!lines[0].empty()) {
		// Banners have 2 or 3 lines; the last one is usually the publisher
		g.title = lines[0];
		if (!lines[2].empty()) {
			g.title += " " + lines[1];
			g.sub = lines[2];
		} else {
			g.sub = lines[1];
		}
	}
	if (g.sub.empty()) g.sub = g.homebrew ? "Homebrew app" : "Nintendo DS";
}

// ---------- favorites / recents ----------

void toggleFavorite(Game& g) {
	g.favorite = !g.favorite;
	auto it = std::find(favorites.begin(), favorites.end(), g.path);
	if (g.favorite && it == favorites.end()) favorites.push_back(g.path);
	if (!g.favorite && it != favorites.end()) favorites.erase(it);
	writeLines(zjPath("favorites.txt"), favorites);
}

void addRecent(const Game& g) {
	recents.erase(std::remove(recents.begin(), recents.end(), g.path), recents.end());
	recents.insert(recents.begin(), g.path);
	if (recents.size() > 12) recents.resize(12);
	writeLines(zjPath("recent.txt"), recents);
}

const std::vector<std::string>& recentList(void) { return recents; }
