// Zach Jake Menu - plays the menu's sound effects.
//
// The sounds themselves are made by tools/make_sounds.py, which writes them
// into sound_data.h as long lists of numbers. This file only starts and stops them.
//
// How the DS plays a sound: it has 16 sound channels, and each can play one
// sound at a time. libnds's soundPlaySample() takes the first channel that is
// not playing, starts the sound there, and gives back the channel's number
// (0 to 15). If all 16 are busy it gives back -1. A sound that is played once
// frees its channel by itself when it ends, and the next sound may then get
// that same channel.
#include "sound.h"
#include <nds.h>
#include <stdlib.h>
#include "sound_data.h"

// One sound effect: where its samples are, how many bytes they take, and how
// loud to play it (0 to 127).
struct SoundEffect {
	const s16* samples;
	u32 bytes;
	u8 volume;
};

// The sounds, in the same order as MenuSound in sound.h.
static const SoundEffect SOUND_EFFECTS[MENU_SOUND_COUNT] = {
	{ sound_move_samples, sizeof(sound_move_samples), sound_move_volume },
	{ sound_tab_samples, sizeof(sound_tab_samples), sound_tab_volume },
	{ sound_fave_samples, sizeof(sound_fave_samples), sound_fave_volume },
	{ sound_unfave_samples, sizeof(sound_unfave_samples), sound_unfave_volume },
	{ sound_launch_samples, sizeof(sound_launch_samples), sound_launch_volume },
	{ sound_return_samples, sizeof(sound_return_samples), sound_return_volume },
	{ sound_splash_samples, sizeof(sound_splash_samples), sound_splash_volume },
};

static const int CHANNEL_COUNT = 16;
static const int NO_SOUND = -1;
static const u8 PAN_MIDDLE = 64;

// Is sound switched on in the settings?
static bool soundOn = true;

// For each channel: which of our sounds was started on it last, or NO_SOUND.
//
// This is how we stop a sound without cutting off a different one. Say the
// move tick played on channel 0 and ended, and then the tab sound got channel 0.
// If we only remembered "the tick is on channel 0", stopping the tick would
// stop the tab sound. With this list, channel 0 now says "tab", so stopping
// the tick leaves it alone. Every sound in the menu goes through this file,
// so the list always knows who last used each channel. (If the list still
// names a sound that has already ended, stopping it does no harm.)
static int channelSound[CHANNEL_COUNT];

void menuSoundInit(void) {
	// libnds connects to the sound driver on its own when the menu starts.
	// This switches the sound hardware's power on.
	soundEnable();

	// No channel is playing any of our sounds yet.
	for (int channel = 0; channel < CHANNEL_COUNT; channel++) {
		channelSound[channel] = NO_SOUND;
	}
}

void menuSoundSetOn(bool on) {
	soundOn = on;

	// Switching sound off also stops everything that is still playing.
	if (!on) {
		for (int which = 0; which < MENU_SOUND_COUNT; which++) {
			menuSoundStop((MenuSound)which);
		}
	}
}

void menuSoundPlay(MenuSound which) {
	if (!soundOn) {
		return;
	}

	// Never play the same sound twice on top of itself (two move ticks would
	// sound like a buzz): stop the one that is still going first.
	menuSoundStop(which);

	// The move tick is played very often. To keep it from getting annoying,
	// each tick is played a little faster or slower, which makes it a little
	// higher or lower: anywhere from 96% to 104% of its normal speed.
	// rand() % 81 is a random whole number from 0 to 80.
	int playbackRate = sound_sample_rate;
	if (which == SOUND_MOVE) {
		int speedPerThousand = 960 + rand() % 81;
		playbackRate = sound_sample_rate * speedPerThousand / 1000;
	}

	// Start it once (no looping), in the middle between the two speakers.
	const SoundEffect& effect = SOUND_EFFECTS[which];
	int channel = soundPlaySample(effect.samples, SoundFormat_16Bit, effect.bytes, playbackRate,
	                              effect.volume, PAN_MIDDLE, false, 0);

	// All 16 channels busy: just skip this sound.
	if (channel < 0) {
		return;
	}
	channelSound[channel] = which;
}

void menuSoundStop(MenuSound which) {
	// Stop every channel that this sound was the last one to use.
	for (int channel = 0; channel < CHANNEL_COUNT; channel++) {
		if (channelSound[channel] == which) {
			soundKill(channel);
			channelSound[channel] = NO_SOUND;
		}
	}
}
