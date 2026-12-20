// Zach Jake Menu - easing curves and a small tween.
//
// An easing curve decides how a move speeds up and slows down.
// A tween is one move from one number to another over a number of frames.
//
// How numbers work in this file:
// - Progress and curve results are whole numbers where 4096 means 1.0
//   (0 = start of the move, 4096 = end of the move).
// - Time is counted in frames. There are 60 frames in a second.
#pragma once

enum Curve {
	LINEAR,             // same speed all the way
	EASE_OUT_CUBIC,     // fast start, slows to a stop
	EASE_IN_CUBIC,      // slow start, fast end
	EASE_IN_OUT_CUBIC,  // slow start, fast middle, slow end
	EASE_OUT_BACK       // shoots a little past the end, then comes back to it
};

// 'progress' runs from 0 (start) to 4096 (end). Returns how far along the move is:
// 0 at the start, 4096 at the end. EASE_OUT_BACK goes above 4096 on the way.
int ease(Curve curve, int progress);

struct Tween {
	int from;
	int to;
	int frames;    // how long the whole move takes
	int elapsed;   // frames gone by so far
	Curve curve;
};

// Parks the tween on 'value': it is finished and tweenValue returns 'value'.
void tweenSet(Tween& tween, int value);
// Starts a move from 'from' to 'to' that takes 'frames' frames.
void tweenStart(Tween& tween, int from, int to, int frames, Curve curve);
// Re-aims the tween mid-move: the new move starts from the value it has right now.
void tweenAim(Tween& tween, int to, int frames, Curve curve);
// Moves the tween forward by one frame.
void tweenStep(Tween& tween);
// The value right now.
int tweenValue(const Tween& tween);
// True once the move is over (the value is exactly 'to').
bool tweenDone(const Tween& tween);
