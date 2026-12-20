// Zach Jake Menu - starts games, apps and emulators.
#pragma once
#include "library.h"
#include <string>

// Writes sd:/zachjake/emulators.ini the first time, filling in emulators it can find.
void emulatorsInit(void);
// Path of the emulator used for a system ("" if none set).
std::string emulatorFor(int system);

// Starts the game. Only returns if it failed; 'error' then says why.
bool launchGame(Game& g, std::string& error);
