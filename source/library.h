// Zach Jake Menu - finds games on the SD card and remembers favorites/recents.
#pragma once
#include <nds.h>
#include <string>
#include <vector>

enum System {
	SYS_DS = 0,
	SYS_GBA,
	SYS_SNES,
	SYS_NES,
	SYS_GB,
	SYS_GENESIS,
	SYS_SMS,      // Master System + Game Gear
	SYS_PCE,      // PC Engine / TurboGrafx-16
	SYS_COUNT
};

struct SystemInfo {
	const char* tab;     // short name on the tab bar
	const char* name;    // full name
	u16 color;           // badge colour
};

const SystemInfo& systemInfo(int sys);

struct Game {
	std::string path;    // full path, e.g. sd:/roms/gba/game.gba
	std::string title;   // name shown in the menu
	std::string sub;     // second line (publisher etc.)
	int system;
	bool favorite = false;

	// DS icon, loaded only when needed
	bool iconLoaded = false;
	bool hasIcon = false;
	bool homebrew = false;  // DS file that is homebrew (not a game cartridge dump)
	char gameCode[5] = {0};
	u8* iconTiles = nullptr;  // 512 bytes
	u16* iconPal = nullptr;   // 16 colours
};

extern std::vector<Game> games;
extern std::string sdRoot;   // "sd:/" on DSi, "fat:/" on a flashcard

bool libraryInit(void);      // mounts the SD card
// Scans the card. 'progress' is called with the folder being scanned.
void libraryScan(void (*progress)(const char* folder, int found));
void loadGameInfo(Game& g);  // reads the DS banner (title + icon)

void toggleFavorite(Game& g);
void addRecent(const Game& g);
const std::vector<std::string>& recentList(void);

// Settings saved in sd:/zachjake/settings.ini
struct Settings {
	int skin = 0;            // which look: 0 = Night Park, 1 = Big Picture (see skin.h)
	bool sound = true;       // the menu's sound effects, on or off
	bool fastCpu = true;
	bool dsGamesUseBootstrap = true;
	std::string lastPath;
	int lastTab = 0;
};
extern Settings settings;
void saveSettings(void);

std::string zjPath(const char* file);  // path inside the zachjake folder
