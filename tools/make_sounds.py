#!/usr/bin/env python3
"""Makes the menu's sound effects out of plain math. Nothing is downloaded.

Every sound is built from sine waves (and, for the launch whoosh, some
filtered noise), using only notes from C major, so they all sound good
together. Then each sound is measured and the numbers are printed, because
nobody working on this can hear them: length, loudness, and when the launch
whoosh is at its loudest.

Run:     python3 tools/make_sounds.py
Output:  source/sound_data.h

To listen on a computer, also write .wav files into a folder:
         python3 tools/make_sounds.py --wav /some/folder
(Do not commit the .wav files.)
"""
import argparse
import math
import os
import sys
import wave

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "source", "sound_data.h")

# How many samples per second. 16000 is plenty for short beeps and keeps the
# data small. The highest pitch a sound can hold is half of this, 8000 Hz.
RATE = 16000

# The DSi speakers are tiny and the DS sound chip does not smooth its samples,
# so we keep the sounds' energy below this pitch.
HIGHEST_PITCH = 4000

# Loudest sample, as a part of the biggest number a 16-bit sample can hold.
PEAK_LEVEL = 0.9
FULL_SCALE = 32767

# The same "random" noise on every run, so the output never changes.
random_numbers = np.random.default_rng(2026)

# The pitch of every note we may use, in Hz. Only C, D, E, G and A: the notes of
# C major that always sound nice together (the "pentatonic" scale).
NOTES = {
    "C4": 261.63, "D4": 293.66, "E4": 329.63, "G4": 392.00, "A4": 440.00,
    "C5": 523.25, "D5": 587.33, "E5": 659.26, "G5": 783.99, "A5": 880.00,
    "C6": 1046.50, "D6": 1174.66, "E6": 1318.51, "G6": 1567.98, "A6": 1760.00,
}


# ---------------------------------------------------------------------------
# Building blocks
# ---------------------------------------------------------------------------

def samples_for(ms):
    """How many samples a stretch of 'ms' milliseconds takes."""
    return int(round(ms * RATE / 1000))


def bell(note, length_ms, attack_ms, decay_ms):
    """One soft bell note.

    It is a sine wave at the note's pitch, plus two quieter sine waves at 2 and
    3 times the pitch that give it a little color. It grows in over 'attack_ms'
    and then dies away: after every 'decay_ms' it is about a third as loud.
    """
    pitch = NOTES[note]
    count = samples_for(length_ms)
    time = np.arange(count) / RATE  # the time of each sample, in seconds

    # The main tone and its two helpers: (times the pitch, loudness).
    # The helpers die away faster than the main tone, like a real bell.
    partials = [(1, 1.0), (2, 0.25), (3, 0.08)]
    sound = np.zeros(count)
    for times_the_pitch, loudness in partials:
        partial_pitch = pitch * times_the_pitch
        # Skip a helper that would be too high for the little speakers.
        if partial_pitch > HIGHEST_PITCH:
            continue
        partial_decay = decay_ms / 1000 / times_the_pitch
        wave_shape = np.sin(2 * math.pi * partial_pitch * time)
        dying_away = np.exp(-time / partial_decay)
        sound = sound + loudness * wave_shape * dying_away

    # The attack: a smooth rise from silence, so the note does not click on.
    attack_count = max(1, samples_for(attack_ms))
    for i in range(min(attack_count, count)):
        sound[i] = sound[i] * smooth_step(i / attack_count)
    return sound


def smooth_step(progress):
    """Goes from 0 to 1 as 'progress' goes from 0 to 1, starting and ending gently."""
    return 0.5 - 0.5 * math.cos(math.pi * progress)


def mix_in(target, sound, start_ms):
    """Adds 'sound' into 'target', starting 'start_ms' milliseconds in.
    Whatever would hang over the end of 'target' is cut off."""
    start = samples_for(start_ms)
    room = len(target) - start
    piece = sound[:room]
    target[start:start + len(piece)] += piece


def finish(sound, fade_in_ms, fade_out_ms):
    """Makes a sound ready to store: silent ends, no DC offset, 90% loud, 16-bit."""
    count = len(sound)

    # 1. The fade shape: 0 at the very first sample, smoothly up to 1, flat,
    #    then smoothly back down to 0 at the very last sample.
    fade = np.ones(count)
    fade_in_count = samples_for(fade_in_ms)
    fade_out_count = samples_for(fade_out_ms)
    for i in range(fade_in_count):
        fade[i] = smooth_step(i / fade_in_count)
    for i in range(fade_out_count):
        fade[count - 1 - i] = smooth_step(i / fade_out_count)
    sound = sound * fade

    # 2. Take away the DC offset. A sound whose average is not zero keeps the
    #    speaker pushed out a little the whole time. We take away a small copy
    #    of the fade shape, sized so that the average comes out exactly zero.
    #    The fade shape is zero at both ends, so the ends stay silent.
    sound = sound - fade * (sound.mean() / fade.mean())

    # 3. Make the loudest sample 90% of full scale. How loud each sound
    #    really plays is set by its playback volume instead (see SOUNDS below).
    loudest = np.abs(sound).max()
    sound = sound * (PEAK_LEVEL * FULL_SCALE / loudest)

    # 4. Round to whole 16-bit numbers.
    sound = np.round(sound).astype(np.int16)

    # 5. The DS reads samples two at a time (4 bytes), so the count must be
    #    even. Add one silent sample at the end if it is not.
    if len(sound) % 2 == 1:
        sound = np.append(sound, np.int16(0))
    return sound


# ---------------------------------------------------------------------------
# The sounds
# ---------------------------------------------------------------------------

def make_move():
    """Moving the selection: a tiny, soft, high tick."""
    sound = bell("E6", length_ms=35, attack_ms=1, decay_ms=7)
    return finish(sound, fade_in_ms=0.5, fade_out_ms=5)


def make_tab():
    """Changing tabs: two quick notes, the second a little higher."""
    sound = np.zeros(samples_for(110))
    mix_in(sound, bell("E5", length_ms=110, attack_ms=2, decay_ms=30), start_ms=0)
    mix_in(sound, bell("G5", length_ms=70, attack_ms=2, decay_ms=30), start_ms=40)
    return finish(sound, fade_in_ms=0.5, fade_out_ms=15)


def make_fave():
    """Adding a favorite: two rising notes, a happy jump up."""
    sound = np.zeros(samples_for(180))
    mix_in(sound, bell("C6", length_ms=180, attack_ms=2, decay_ms=45), start_ms=0)
    mix_in(sound, bell("G6", length_ms=110, attack_ms=2, decay_ms=50), start_ms=70)
    return finish(sound, fade_in_ms=0.5, fade_out_ms=25)


def make_unfave():
    """Taking a favorite away: one lower note."""
    sound = bell("G4", length_ms=120, attack_ms=3, decay_ms=45)
    return finish(sound, fade_in_ms=0.5, fade_out_ms=25)


# The launch whoosh lasts 800 ms and is loudest at 700 ms. The launch
# animation has both screens fully white at frame 42, and 42 frames is 700 ms.
LAUNCH_LENGTH_MS = 800
LAUNCH_PEAK_MS = 700


def make_launch():
    """Starting a game: a whoosh that rises in pitch and loudness, is loudest
    at 700 ms (when both screens are fully white), then fades fast.

    It mixes two things:
    - noise (a hiss) that goes through a filter whose pitch sweeps up,
    - a tone that glides up from C4 to C6, with a quieter tone a fifth above it
      (G4 up to G6), so it ends on a C major chord.
    """
    count = samples_for(LAUNCH_LENGTH_MS)
    peak_seconds = LAUNCH_PEAK_MS / 1000
    hiss = np.zeros(count)
    tone = np.zeros(count)
    loudness = np.zeros(count)

    # White noise: every sample a random number between -1 and 1.
    noise = random_numbers.uniform(-1.0, 1.0, count)

    # The filter remembers a little from one sample to the next.
    smooth_once = 0.0      # the noise after the first smoothing step
    smooth_twice = 0.0     # ...after the second one
    smooth_thrice = 0.0    # ...after the third one (now the highs are cut)
    rumble = 0.0           # a very smoothed copy, taken away to cut the lows
    # The tones' positions in their wave (0 to 2 pi and round again).
    root_angle = 0.0
    fifth_angle = 0.0

    for i in range(count):
        seconds = i / RATE

        # How far along the rise we are: 0 at the start, 1 at the peak, and it
        # stays 1 after the peak.
        rise = min(seconds / peak_seconds, 1.0)

        # The filter's pitch sweeps up from 400 Hz to 2400 Hz. Multiplying
        # (not adding) makes each step sound like the same amount of rise.
        filter_pitch = 400 * (2400 / 400) ** rise
        # How much of the new noise a smoothing step lets in. A higher filter
        # pitch lets in more, so more of the hiss comes through.
        let_in_high = 1 - math.exp(-2 * math.pi * filter_pitch / RATE)
        let_in_low = 1 - math.exp(-2 * math.pi * (filter_pitch / 4) / RATE)
        # Three smoothing steps in a row cut the hiss above the filter pitch.
        smooth_once = smooth_once + let_in_high * (noise[i] - smooth_once)
        smooth_twice = smooth_twice + let_in_high * (smooth_once - smooth_twice)
        smooth_thrice = smooth_thrice + let_in_high * (smooth_twice - smooth_thrice)
        # Taking away a very smoothed copy cuts the rumble far below it.
        rumble = rumble + let_in_low * (smooth_thrice - rumble)
        hiss[i] = smooth_thrice - rumble

        # The tone glides from C4 up two octaves to C6 (and its fifth from G4
        # up to G6), reaching the top at the peak and staying there.
        root_pitch = NOTES["C4"] * 4 ** rise
        fifth_pitch = NOTES["G4"] * 4 ** rise
        root_angle = root_angle + 2 * math.pi * root_pitch / RATE
        fifth_angle = fifth_angle + 2 * math.pi * fifth_pitch / RATE
        tone[i] = math.sin(root_angle) + 0.25 * math.sin(2 * root_angle) + 0.4 * math.sin(fifth_angle)

        # Loudness, made of two halves added together:
        # - one that grows steadily from the start, so the whoosh answers the
        #   press at once,
        # - one that stays tiny for a long time and then shoots up near the
        #   end, so the loudest moment lands right on the peak.
        # After the peak it falls to silence in the last 100 ms.
        if seconds <= peak_seconds:
            loudness[i] = 0.5 * rise ** 1.5 + 0.5 * rise ** 8
        else:
            left = 1 - (seconds - peak_seconds) / (LAUNCH_LENGTH_MS / 1000 - peak_seconds)
            loudness[i] = left * left

    # Make the hiss and the tone equally loud at their loudest, then mix them.
    hiss = hiss / np.abs(hiss).max()
    tone = tone / np.abs(tone).max()
    sound = (0.55 * hiss + 0.45 * tone) * loudness
    return finish(sound, fade_in_ms=1, fade_out_ms=2)


def make_return():
    """Coming back from a game: a soft short chime with a gentle start."""
    sound = np.zeros(samples_for(300))
    mix_in(sound, bell("C5", length_ms=300, attack_ms=25, decay_ms=110), start_ms=0)
    mix_in(sound, bell("E5", length_ms=300, attack_ms=25, decay_ms=110), start_ms=0)
    mix_in(sound, bell("G5", length_ms=270, attack_ms=25, decay_ms=100), start_ms=30)
    return finish(sound, fade_in_ms=0.5, fade_out_ms=40)


def make_splash():
    """The logo popping in at power-on: C, E, G, C quickly one after another,
    all left ringing together as a C major chord."""
    sound = np.zeros(samples_for(560))
    arpeggio = ["C5", "E5", "G5", "C6"]
    for step in range(len(arpeggio)):
        start_ms = step * 55
        note = bell(arpeggio[step], length_ms=560 - start_ms, attack_ms=3, decay_ms=160)
        mix_in(sound, note, start_ms)
    return finish(sound, fade_in_ms=0.5, fade_out_ms=60)


# Every sound: (name, how to make it, playback volume 0 to 127, shortest ms, longest ms).
# The playback volume sets how loud the DSi plays it. The move tick is played
# very often, so it gets about a third of the others.
SOUNDS = [
    ("move", make_move, 36, 25, 60),
    ("tab", make_tab, 95, 90, 120),
    ("fave", make_fave, 100, 160, 200),
    ("unfave", make_unfave, 100, 100, 140),
    ("launch", make_launch, 110, 790, 810),
    ("return", make_return, 90, 250, 350),
    ("splash", make_splash, 100, 500, 600),
]


# ---------------------------------------------------------------------------
# Measuring
# ---------------------------------------------------------------------------

def loudest_window_ms(sound):
    """Finds the loudest 10 ms stretch of the sound. Returns its middle, in ms."""
    window = samples_for(10)
    energy = sound.astype(np.float64) ** 2
    # Running total of the energy, so each window's energy is one subtraction.
    running_total = np.concatenate(([0.0], np.cumsum(energy)))
    best_start = 0
    best_energy = -1.0
    for start in range(len(sound) - window + 1):
        window_energy = running_total[start + window] - running_total[start]
        if window_energy > best_energy:
            best_energy = window_energy
            best_start = start
    return (best_start + window / 2) * 1000 / RATE


def share_above(sound, pitch):
    """How much of the sound's energy is above 'pitch' Hz, in percent."""
    strengths = np.abs(np.fft.rfft(sound.astype(np.float64))) ** 2
    pitches = np.fft.rfftfreq(len(sound), 1 / RATE)
    return 100 * strengths[pitches > pitch].sum() / strengths.sum()


def measure(name, sound, volume):
    """Works out the numbers for the table, as a dictionary."""
    as_float = sound.astype(np.float64) / FULL_SCALE
    rms = math.sqrt((as_float ** 2).mean())
    return {
        "name": name,
        "ms": len(sound) * 1000 / RATE,
        "samples": len(sound),
        "bytes": len(sound) * 2,
        "peak": 100 * np.abs(as_float).max(),
        "rms_db": 20 * math.log10(rms),
        # The same RMS after the playback volume turns it down.
        "played_db": 20 * math.log10(rms * volume / 127),
        "volume": volume,
        "loudest_ms": loudest_window_ms(sound),
        "first": int(sound[0]),
        "last": int(sound[-1]),
        "dc": 100 * as_float.mean(),
        "high": share_above(sound, HIGHEST_PITCH),
    }


def print_table(rows):
    print("sound    length  samples  bytes  peak   RMS      as played  volume  loudest 10ms  ends    DC      above 4 kHz")
    for row in rows:
        print(f"{row['name']:<8} {row['ms']:5.1f}ms {row['samples']:7d} {row['bytes']:6d} "
              f"{row['peak']:5.1f}% {row['rms_db']:6.1f}dBFS {row['played_db']:6.1f}dBFS "
              f"{row['volume']:6d}  at {row['loudest_ms']:6.1f}ms  {row['first']},{row['last']:<4} "
              f"{row['dc']:+.3f}% {row['high']:6.2f}%")


# ---------------------------------------------------------------------------
# Checks: stop with an error if a sound is not what the menu expects.
# ---------------------------------------------------------------------------

def problems_with(row, shortest_ms, longest_ms):
    """Returns a list of everything wrong with one sound (empty if all is well)."""
    name = row["name"]
    problems = []
    if row["ms"] < shortest_ms or row["ms"] > longest_ms:
        problems.append(f"{name} is {row['ms']:.1f} ms long, it must be {shortest_ms} to {longest_ms} ms")
    if row["first"] != 0 or row["last"] != 0:
        problems.append(f"{name} does not start and end at silence")
    if abs(row["dc"]) > 0.01:
        problems.append(f"{name} has a DC offset of {row['dc']:.3f}%")
    if row["high"] > 5:
        problems.append(f"{name} has {row['high']:.1f}% of its energy above {HIGHEST_PITCH} Hz")
    if row["volume"] < 0 or row["volume"] > 127:
        problems.append(f"{name} has a playback volume of {row['volume']}, it must be 0 to 127")
    if name == "launch":
        if row["loudest_ms"] < LAUNCH_PEAK_MS - 20 or row["loudest_ms"] > LAUNCH_PEAK_MS + 20:
            problems.append(f"launch is loudest at {row['loudest_ms']:.1f} ms, it must be 680 to 720 ms")
    return problems


# ---------------------------------------------------------------------------
# Writing the files
# ---------------------------------------------------------------------------

def write_header(sounds):
    lines = []
    lines.append("// The menu's sound effects, made by tools/make_sounds.py. Do not edit by hand:")
    lines.append("// change the script and run it again.")
    lines.append("//")
    lines.append("// Each sound is 16-bit mono at 16000 samples per second. The DS sound")
    lines.append("// hardware needs the data to start on a 4-byte boundary (ALIGN(4)), and")
    lines.append("// every sound has an even number of samples (whole 4-byte pieces).")
    lines.append("#pragma once")
    lines.append("#include <nds.h>")
    lines.append("")
    lines.append(f"static const int sound_sample_rate = {RATE};")
    for name, samples, volume in sounds:
        lines.append("")
        lines.append(f"// {name}: {len(samples) * 1000 / RATE:.1f} ms, played at volume {volume} of 127")
        lines.append(f"static const u8 sound_{name}_volume = {volume};")
        lines.append(f"ALIGN(4) static const s16 sound_{name}_samples[{len(samples)}] = {{")
        # 32 numbers per line, so the file stays a reasonable size.
        for start in range(0, len(samples), 32):
            chunk = samples[start:start + 32]
            lines.append(",".join(str(int(value)) for value in chunk) + ",")
        lines.append("};")
    with open(OUT, "w") as header:
        header.write("\n".join(lines) + "\n")


def write_wav(folder, name, samples, volume):
    """Writes one sound as a .wav file, turned down by its playback volume so
    the sounds compare with each other like they will on the DSi."""
    played = np.round(samples.astype(np.float64) * volume / 127).astype("<i2")
    path = os.path.join(folder, f"{name}.wav")
    with wave.open(path, "wb") as wav_file:
        wav_file.setnchannels(1)
        wav_file.setsampwidth(2)
        wav_file.setframerate(RATE)
        wav_file.writeframes(played.tobytes())
    return path


def main():
    parser = argparse.ArgumentParser(description="Makes the menu's sound effects.")
    parser.add_argument("--wav", metavar="FOLDER", help="also write each sound as a .wav file into FOLDER")
    options = parser.parse_args()

    # Make every sound, measure it, and check it.
    made = []
    rows = []
    problems = []
    for name, make, volume, shortest_ms, longest_ms in SOUNDS:
        samples = make()
        row = measure(name, samples, volume)
        made.append((name, samples, volume))
        rows.append(row)
        problems = problems + problems_with(row, shortest_ms, longest_ms)
    print_table(rows)

    # Stop here, without writing anything, if a sound is not right.
    if problems:
        for problem in problems:
            print("ERROR:", problem)
        sys.exit(1)

    write_header(made)
    total_bytes = 0
    for row in rows:
        total_bytes = total_bytes + row["bytes"]
    print("wrote", os.path.normpath(OUT), f"({total_bytes} bytes of samples)")

    if options.wav:
        os.makedirs(options.wav, exist_ok=True)
        for name, samples, volume in made:
            print("wrote", write_wav(options.wav, name, samples, volume))


main()
