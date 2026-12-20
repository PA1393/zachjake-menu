// Zach Jake Menu - easing curves and a small tween.
//
// How numbers work in this file (the DSi has no hardware for decimal math):
// - Progress and curve results are whole numbers where 4096 means 1.0.
//   floattof32(1.5) writes "1.5".
// - To multiply two such numbers, use mulf32(a, b).
// - Time is counted in frames. There are 60 frames in a second.
#include "ease.h"
#include <nds.h>

// 1.0 in our number format.
static const int ONE = 4096;

// How far EASE_OUT_BACK shoots past the end. 1.70158 is the usual amount,
// it makes the move go about 10% too far before coming back.
static const int BACK_OVERSHOOT = floattof32(1.70158);
static const int BACK_OVERSHOOT_PLUS_ONE = BACK_OVERSHOOT + ONE;

int ease(Curve curve, int progress) {
	// Keep progress between the start and the end.
	if (progress < 0) {
		progress = 0;
	}
	if (progress > ONE) {
		progress = ONE;
	}

	switch (curve) {
		case LINEAR: {
			return progress;
		}
		case EASE_OUT_CUBIC: {
			// Take what is left of the move, cube it, and subtract it from the end.
			int left = ONE - progress;
			int leftCubed = mulf32(mulf32(left, left), left);
			return ONE - leftCubed;
		}
		case EASE_IN_CUBIC: {
			// Cube the progress: small at first, then quickly bigger.
			return mulf32(mulf32(progress, progress), progress);
		}
		case EASE_IN_OUT_CUBIC: {
			if (progress < ONE / 2) {
				// First half: ease in, 4 * progress cubed.
				int progressCubed = mulf32(mulf32(progress, progress), progress);
				return 4 * progressCubed;
			}
			// Second half: ease out, the end minus 4 * (what is left) cubed.
			int left = ONE - progress;
			int leftCubed = mulf32(mulf32(left, left), left);
			return ONE - 4 * leftCubed;
		}
		case EASE_OUT_BACK: {
			// 'behind' is how far we are from the end, so it is 0 or less.
			int behind = progress - ONE;
			int behindSquared = mulf32(behind, behind);
			int behindCubed = mulf32(behindSquared, behind);
			// 1 + (overshoot + 1) * behind cubed + overshoot * behind squared
			return ONE + mulf32(BACK_OVERSHOOT_PLUS_ONE, behindCubed) + mulf32(BACK_OVERSHOOT, behindSquared);
		}
	}
	// Every curve returns above. The compiler still wants a return at the end.
	return progress;
}

void tweenSet(Tween& tween, int value) {
	// Start and end on the same value, with nothing left to do.
	tween.from = value;
	tween.to = value;
	tween.frames = 0;
	tween.elapsed = 0;
	tween.curve = LINEAR;
}

void tweenStart(Tween& tween, int from, int to, int frames, Curve curve) {
	// A move with no time to happen just lands on the end right away.
	if (frames <= 0) {
		tweenSet(tween, to);
		return;
	}
	tween.from = from;
	tween.to = to;
	tween.frames = frames;
	tween.elapsed = 0;
	tween.curve = curve;
}

void tweenAim(Tween& tween, int to, int frames, Curve curve) {
	// Start the new move from wherever the tween is right now, so nothing jumps.
	int valueNow = tweenValue(tween);
	tweenStart(tween, valueNow, to, frames, curve);
}

void tweenStep(Tween& tween) {
	// One more frame has gone by, but never count past the end of the move.
	if (tween.elapsed < tween.frames) {
		tween.elapsed = tween.elapsed + 1;
	}
}

int tweenValue(const Tween& tween) {
	// Once the move is over, sit exactly on the end value.
	if (tween.elapsed >= tween.frames) {
		return tween.to;
	}
	// How far through the move we are in time, 0 to 4096.
	int progress = tween.elapsed * ONE / tween.frames;
	// Bend that with the curve, then use it to go part of the way from 'from' to 'to'.
	int eased = ease(tween.curve, progress);
	return tween.from + mulf32(tween.to - tween.from, eased);
}

bool tweenDone(const Tween& tween) {
	return tween.elapsed >= tween.frames;
}
