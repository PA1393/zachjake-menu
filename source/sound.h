// Zach Jake Menu - the menu's sound effects (made by tools/make_sounds.py).
#pragma once

enum MenuSound {
	SOUND_MOVE,     // the selection moved: a tiny quiet tick
	SOUND_TAB,      // changed tabs: two quick notes
	SOUND_FAVE,     // added a favorite: two rising notes
	SOUND_UNFAVE,   // took a favorite away: one lower note
	SOUND_LAUNCH,   // a game is starting: a rising whoosh, loudest at launch frame 42
	SOUND_RETURN,   // back from a game: a soft short chime
	SOUND_SPLASH,   // the logo pops in at power-on: a quick C major chime
	MENU_SOUND_COUNT
};

// Switches the DSi's sound on. Call once at startup.
void menuSoundInit(void);

// The sound on/off setting. When it is off, menuSoundPlay does nothing.
// Turning it off also stops whatever is playing.
void menuSoundSetOn(bool on);

// Starts a sound. If the same sound is still playing, that one stops first.
void menuSoundPlay(MenuSound which);

// Stops that sound if it is still playing (used when a launch is called off).
void menuSoundStop(MenuSound which);
