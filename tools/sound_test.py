#!/usr/bin/env python3
"""Helper for checking the menu's sounds in melonDS without anybody hearing them.

Nobody working on this can listen, so the sounds are checked by recording what
melonDS plays and measuring it. melonDS is sent to a private "sink" (a sound
output that goes nowhere), so nothing comes out of the computer's speakers and
the recording holds only the menu's sounds.

    python3 tools/sound_test.py quiet        run this right after starting melonDS: makes the
                                             private sink "zachjake-test" if it is missing, waits
                                             for melonDS to open its sound, and sends it there
    python3 tools/emu.py film out 3 sound    film 3 seconds with sound (see emu.py)
    python3 tools/sound_test.py list out     list every sound in that film: on which film frame
                                             it starts and ends, how long and how loud it is
    python3 tools/sound_test.py done         take the private sink away again

Needs PipeWire (pw-cli, pw-metadata) and ffmpeg, which this computer has.
"""
import subprocess
import sys
import time
import wave

import numpy as np

SINK_NAME = "zachjake-test"


def find_node(property_text):
    """The id of the first PipeWire node that has this text among its
    properties, or None. 'pw-cli ls Node' prints one "id 70, type ..." line per
    node, followed by that node's properties."""
    listing = subprocess.run(["pw-cli", "ls", "Node"], capture_output=True, text=True).stdout
    node_id = None
    for line in listing.splitlines():
        words = line.split()
        if len(words) >= 2 and words[0] == "id":
            node_id = words[1].rstrip(",")
        elif property_text in line:
            return node_id
    return None


def quiet():
    # Step 1: make the private sink, unless it is already there. "linger" keeps
    # it alive after pw-cli exits.
    if find_node('node.name = "%s"' % SINK_NAME) is None:
        subprocess.run(["pw-cli", "create-node", "adapter",
                        "{ factory.name=support.null-audio-sink node.name=%s "
                        "node.description=\"Zach Jake test sink\" media.class=Audio/Sink "
                        "audio.position=[FL FR] object.linger=true }" % SINK_NAME],
                       check=True, capture_output=True)

    # Step 2: wait (up to 5 seconds) for melonDS to open its sound, then send
    # it to the private sink. melonDS opens it within a blink of starting,
    # before the menu plays anything.
    for attempt in range(250):
        stream = find_node('application.name = "melonDS"')
        if stream is not None:
            subprocess.run(["pw-metadata", "-n", "default", stream, "target.object", SINK_NAME],
                           check=True, capture_output=True)
            print("melonDS now plays into the private sink")
            return
        time.sleep(0.02)
    sys.exit("melonDS has not opened any sound. Is it running?")


def done():
    sink = find_node('node.name = "%s"' % SINK_NAME)
    if sink is None:
        print("the private sink was already gone")
        return
    subprocess.run(["pw-cli", "destroy", sink], check=True, capture_output=True)
    print("private sink removed")


def decibels(level):
    """A sample level (0 to 32768) as dB below the loudest possible sample."""
    return 20 * np.log10(max(level, 1) / 32768)


def list_sounds(folder):
    # Step 1: read the recording (left and right mixed into one) and the note
    # that says how long after the first film frame it starts.
    recording = wave.open(folder + "/sound.wav")
    rate = recording.getframerate()
    samples = np.frombuffer(recording.readframes(recording.getnframes()), dtype=np.int16)
    samples = samples.reshape(-1, recording.getnchannels()).astype(float).mean(axis=1)
    start_seconds = float(open(folder + "/sound_start.txt").read())

    # Step 2: how loud is each 2 ms slice? A slice counts as sound when it is
    # well above silence (30 out of 32768).
    slice_length = rate // 500
    slice_count = len(samples) // slice_length
    is_loud = []
    for i in range(slice_count):
        piece = samples[i * slice_length:(i + 1) * slice_length]
        is_loud.append(np.sqrt((piece ** 2).mean()) > 30)

    def film_frame(slice_index):
        seconds = start_seconds + slice_index * slice_length / rate
        return seconds * 60 + 1      # the film's pictures are numbered from 1

    print("recording: %.2f seconds, starting at film frame %.1f" % (len(samples) / rate, film_frame(0)))

    # Step 3: one sound is a run of loud slices. A quiet gap shorter than 30 ms
    # (15 slices) does not end it: notes inside one sound have such gaps.
    found = 0
    i = 0
    while i < slice_count:
        if not is_loud[i]:
            i += 1
            continue
        first = i
        last = i
        while i < slice_count and i - last <= 15:
            if is_loud[i]:
                last = i
            i += 1
        i = last + 1
        found += 1

        # Step 4: measure it. The loudest moment is the 10 ms with the most energy.
        piece = samples[first * slice_length:(last + 1) * slice_length]
        window = rate // 100
        most_energy = 0
        loudest_slice = first
        for offset in range(0, max(1, len(piece) - window), slice_length):
            energy = (piece[offset:offset + window] ** 2).mean()
            if energy > most_energy:
                most_energy = energy
                loudest_slice = first + offset // slice_length
        peak = abs(piece).max()
        print("sound %2d: film frames %6.1f to %6.1f, %4d ms, peak %5.1f dB, average %5.1f dB, loudest at frame %6.1f"
              % (found, film_frame(first), film_frame(last + 1), (last + 1 - first) * 2, decibels(peak),
                 decibels(np.sqrt((piece ** 2).mean())), film_frame(loudest_slice)))
    if found == 0:
        print("no sound at all (loudest sample: %d)" % abs(samples).max())


command = sys.argv[1] if len(sys.argv) > 1 else ""
if command == "quiet":
    quiet()
elif command == "done":
    done()
elif command == "list" and len(sys.argv) > 2:
    list_sounds(sys.argv[2])
else:
    sys.exit(__doc__)
