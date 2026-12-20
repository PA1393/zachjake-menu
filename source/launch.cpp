// Zach Jake Menu - starts games, apps and emulators.
//
// How each kind of file is started:
//  - DS homebrew (.nds apps)  -> loaded directly.
//  - DS game dumps            -> handed to nds-bootstrap (comes with TWiLight Menu++),
//                                which can run cartridge games from the SD card.
//  - Other systems            -> the emulator from emulators.ini, with the game's path
//                                passed as an argument (same way TWiLight Menu++ does it).
#include "launch.h"
#include "nds_loader_arm9.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <vector>

static std::string emuPath[SYS_COUNT];

static const char* emuKey[SYS_COUNT] = {"ds", "gba", "snes", "nes", "gb", "genesis", "sms", "pce"};

static bool exists(const std::string& p) {
	struct stat st;
	return stat(p.c_str(), &st) == 0;
}

// Places emulators usually live (TWiLight Menu++ layout first, then our own folder)
static std::vector<std::string> candidates(int sys) {
	std::string r = sdRoot;
	std::string tw = r + "_nds/TWiLightMenu/emulators/";
	std::string zj = r + "zachjake/emulators/";
	switch (sys) {
	case SYS_GBA:
		return {r + "_nds/GBARunner2_arm7dldi_dsi.nds", r + "_nds/GBARunner2_arm7dldi_ds.nds",
		        r + "_nds/GBARunner2.nds", zj + "GBARunner2.nds"};
	case SYS_SNES: return {tw + "SNEmulDS.nds", zj + "SNEmulDS.nds", zj + "lolSnes.nds"};
	case SYS_NES:  return {tw + "nesds.nds", zj + "nesds.nds"};
	case SYS_GB:   return {tw + "gameyob.nds", zj + "gameyob.nds"};
	case SYS_GENESIS: return {tw + "PicoDriveTWL.nds", tw + "jEnesisDS.nds", zj + "PicoDriveTWL.nds"};
	case SYS_SMS:  return {tw + "S8DS.nds", zj + "S8DS.nds"};
	case SYS_PCE:  return {tw + "NitroGrafx.nds", zj + "NitroGrafx.nds"};
	case SYS_DS:   return {r + "_nds/nds-bootstrap-release.nds", zj + "nds-bootstrap-release.nds"};
	}
	return {};
}

void emulatorsInit(void) {
	std::string ini = zjPath("emulators.ini");
	bool have[SYS_COUNT] = {false};
	FILE* f = fopen(ini.c_str(), "r");
	if (f) {
		char line[512];
		while (fgets(line, sizeof(line), f)) {
			line[strcspn(line, "\r\n")] = 0;
			char* eq = strchr(line, '=');
			if (!eq || line[0] == '#') continue;
			*eq = 0;
			for (int s = 0; s < SYS_COUNT; s++)
				if (!strcmp(line, emuKey[s])) { emuPath[s] = eq + 1; have[s] = true; }
		}
		fclose(f);
	}
	// Fill in anything missing (or no longer there) with an emulator we can find
	bool changed = (f == nullptr);
	for (int s = 0; s < SYS_COUNT; s++) {
		if (have[s] && !emuPath[s].empty() && exists(emuPath[s])) continue;
		for (auto& c : candidates(s))
			if (exists(c) && c != emuPath[s]) { emuPath[s] = c; changed = true; break; }
	}
	if (!changed) return;
	f = fopen(ini.c_str(), "w");
	if (!f) return;
	fprintf(f, "# Zach Jake Menu - which program opens which kind of game.\n");
	fprintf(f, "# Change a path to use a different emulator. ds = nds-bootstrap (for DS game dumps).\n");
	for (int s = 0; s < SYS_COUNT; s++) fprintf(f, "%s=%s\n", emuKey[s], emuPath[s].c_str());
	fclose(f);
}

std::string emulatorFor(int sys) { return emuPath[sys]; }

// Save file in "<game folder>/saves/<name>.sav", the same place TWiLight Menu++ uses,
// so saves are shared between the two menus.
static std::string savePathFor(const std::string& rom) {
	size_t slash = rom.rfind('/');
	std::string dir = rom.substr(0, slash + 1);
	std::string name = rom.substr(slash + 1);
	size_t dot = name.rfind('.');
	if (dot != std::string::npos) name = name.substr(0, dot);
	mkdir((dir + "saves").c_str(), 0777);
	return dir + "saves/" + name + ".sav";
}

static bool makeBlankSave(const std::string& path) {
	if (exists(path)) return true;
	FILE* f = fopen(path.c_str(), "wb");
	if (!f) return false;
	static u8 block[4096];
	memset(block, 0xFF, sizeof(block));
	for (int i = 0; i < 512 * 1024 / 4096; i++) fwrite(block, 1, sizeof(block), f);  // 512 KB
	fclose(f);
	return true;
}

// Updates nds-bootstrap.ini, keeping any other settings TWiLight Menu++ wrote there.
static bool writeBootstrapIni(const std::string& rom, const std::string& save) {
	std::string ini = sdRoot + "_nds/nds-bootstrap.ini";
	std::vector<std::pair<std::string, std::string>> want = {
		{"NDS_PATH", rom}, {"SAV_PATH", save}, {"AP_FIX_PATH", ""}, {"HOMEBREW_ARG", ""},
		{"RAM_DRIVE_PATH", ""}, {"LANGUAGE", "-1"}, {"DSI_MODE", "0"}, {"BOOST_CPU", "0"},
		{"BOOST_VRAM", "0"}, {"DEBUG", "0"}, {"LOGGING", "0"},
	};
	// keys we only set if the file doesn't already have them
	const int alwaysSet = 5;

	std::vector<std::string> lines;
	FILE* f = fopen(ini.c_str(), "r");
	if (f) {
		char line[512];
		while (fgets(line, sizeof(line), f)) {
			line[strcspn(line, "\r\n")] = 0;
			lines.push_back(line);
		}
		fclose(f);
	}
	if (lines.empty() || lines[0].find("[NDS-BOOTSTRAP]") == std::string::npos)
		lines.insert(lines.begin(), "[NDS-BOOTSTRAP]");

	for (int i = 0; i < (int)want.size(); i++) {
		bool found = false;
		for (auto& l : lines) {
			size_t eq = l.find('=');
			if (eq == std::string::npos) continue;
			std::string k = l.substr(0, eq);
			while (!k.empty() && k.back() == ' ') k.pop_back();
			if (k == want[i].first) {
				found = true;
				if (i < alwaysSet) l = want[i].first + " = " + want[i].second;
			}
		}
		if (!found) lines.push_back(want[i].first + " = " + want[i].second);
	}

	f = fopen(ini.c_str(), "w");
	if (!f) return false;
	for (auto& l : lines) fprintf(f, "%s\n", l.c_str());
	fclose(f);
	return true;
}

static bool run(const std::string& nds, const std::vector<std::string>& args, std::string& error) {
	if (!exists(nds)) {
		error = "Can't find " + nds;
		return false;
	}
	std::vector<const char*> argv;
	for (auto& a : args) argv.push_back(a.c_str());
	int err = runNdsFile(argv[0], argv.size(), argv.data());
	error = "Start failed (error " + std::to_string(err) + ")";
	return false;
}

bool launchGame(Game& g, std::string& error) {
	loadGameInfo(g);
	addRecent(g);
	settings.lastPath = g.path;
	saveSettings();

	if (g.system == SYS_DS) {
		if (g.homebrew || !settings.dsGamesUseBootstrap)
			return run(g.path, {g.path}, error);

		std::string boot = emulatorFor(SYS_DS);
		if (boot.empty()) {
			error = "DS games need nds-bootstrap. Install TWiLight Menu++ "
			        "(it puts nds-bootstrap in /_nds/).";
			return false;
		}
		std::string save = savePathFor(g.path);
		if (!makeBlankSave(save)) { error = "Couldn't make save file"; return false; }
		if (!writeBootstrapIni(g.path, save)) { error = "Couldn't write nds-bootstrap.ini"; return false; }
		return run(boot, {boot}, error);
	}

	std::string emu = emulatorFor(g.system);
	if (emu.empty()) {
		error = std::string("No emulator set for ") + systemInfo(g.system).name +
		        ". Put one in sd:/zachjake/emulators/ or edit emulators.ini";
		return false;
	}
	return run(emu, {emu, g.path}, error);
}
