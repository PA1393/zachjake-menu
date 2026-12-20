# Small helper for testing the menu in melonDS without touching the real desktop.
# It presses buttons, taps the touch screen and takes screenshots on a hidden display.
#
# Start the hidden display and the emulator first (two terminals, or add & to each):
#   Xvfb :99 -screen 0 800x900x24 -ac -nolisten tcp
#   env -u WAYLAND_DISPLAY DISPLAY=:99 flatpak run --socket=x11 --nosocket=wayland \
#       --env=QT_QPA_PLATFORM=xcb net.kuribo64.melonDS "$PWD/zachjake.nds"
#
# Then:
#   python3 tools/emu.py tap 128 96      tap the touch screen at DS pixel 128,96 (do this
#                                        once first: it also puts the mouse over the window,
#                                        which is what makes key presses reach melonDS)
#   python3 tools/emu.py hover           only put the mouse over the window, without tapping.
#                                        Use this instead of 'tap' while the boot splash is
#                                        showing, because a tap skips the splash.
#   python3 tools/emu.py key Down        tap a key (X key name: Down, Return, x, z, ...)
#   python3 tools/emu.py shot out.png    save a 256x384 picture of the two DS screens
#   python3 tools/emu.py film dir 1.5    record 1.5 seconds at 60 frames a second into the
#                                        folder 'dir': one 256x384 picture per frame
#                                        (frame_001.png, ...) and top.png / bottom.png, which
#                                        show every frame of that screen side by side.
#                                        To film a button press, start the press in the
#                                        background first:
#                                          (sleep 0.3; python3 tools/emu.py key Down) &
#                                          python3 tools/emu.py film out 1.5
#   python3 tools/emu.py film dir 1.5 sound   the same, and also record what melonDS plays into
#                                        dir/sound.wav. dir/sound_start.txt then holds how many
#                                        seconds after frame_001 the first sample of sound.wav
#                                        was played (it can be a little below zero).
#                                        Run 'python3 tools/sound_test.py quiet' first: it sends
#                                        melonDS's sound to the private output this records from.
#                                        'python3 tools/sound_test.py list dir' then lists the
#                                        sounds in the film.
#   python3 tools/emu.py win             print the melonDS window position and size
import ctypes, os, subprocess, sys, time

x11 = ctypes.CDLL("libX11.so.6")
xtst = ctypes.CDLL("libXtst.so.6")
x11.XOpenDisplay.restype = ctypes.c_void_p
x11.XDefaultRootWindow.argtypes = [ctypes.c_void_p]
x11.XDefaultRootWindow.restype = ctypes.c_ulong
x11.XStringToKeysym.restype = ctypes.c_ulong
x11.XKeysymToKeycode.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
x11.XFlush.argtypes = [ctypes.c_void_p]
xtst.XTestFakeKeyEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]
xtst.XTestFakeMotionEvent.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_ulong]
xtst.XTestFakeButtonEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]

display = x11.XOpenDisplay(b":99")


class Attributes(ctypes.Structure):
    _fields_ = [("x", ctypes.c_int), ("y", ctypes.c_int), ("width", ctypes.c_int), ("height", ctypes.c_int),
                ("border_width", ctypes.c_int), ("depth", ctypes.c_int), ("visual", ctypes.c_void_p),
                ("root", ctypes.c_ulong), ("c_class", ctypes.c_int), ("bit_gravity", ctypes.c_int),
                ("win_gravity", ctypes.c_int), ("backing_store", ctypes.c_int), ("backing_planes", ctypes.c_ulong),
                ("backing_pixel", ctypes.c_ulong), ("save_under", ctypes.c_int), ("colormap", ctypes.c_ulong),
                ("map_installed", ctypes.c_int), ("map_state", ctypes.c_int), ("all_event_masks", ctypes.c_long),
                ("your_event_mask", ctypes.c_long), ("do_not_propagate_mask", ctypes.c_long),
                ("override_redirect", ctypes.c_int), ("screen", ctypes.c_void_p)]


def find_window():
    # With no window manager, the melonDS window is the biggest mapped child of the root.
    root = x11.XDefaultRootWindow(display)
    root_ret = ctypes.c_ulong()
    parent_ret = ctypes.c_ulong()
    children = ctypes.POINTER(ctypes.c_ulong)()
    count = ctypes.c_uint()
    x11.XQueryTree(ctypes.c_void_p(display), ctypes.c_ulong(root), ctypes.byref(root_ret), ctypes.byref(parent_ret),
                   ctypes.byref(children), ctypes.byref(count))
    best = None
    for i in range(count.value):
        attrs = Attributes()
        x11.XGetWindowAttributes(ctypes.c_void_p(display), ctypes.c_ulong(children[i]), ctypes.byref(attrs))
        if attrs.map_state != 2:
            continue
        if best is None or attrs.width * attrs.height > best[2] * best[3]:
            best = (attrs.x, attrs.y, attrs.width, attrs.height)
    return best


def screens_box():
    # The two DS screens are stacked at the bottom of the window, under the menu bar.
    x, y, width, height = find_window()
    return x, y + height - 384, 256, 384


command = sys.argv[1]
if command == "win":
    print(find_window())
elif command == "shot":
    x, y, width, height = screens_box()
    # -draw_mouse 0 keeps the mouse arrow out of the picture
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "x11grab", "-draw_mouse", "0",
                    "-video_size", "%dx%d" % (width, height),
                    "-i", ":99+%d,%d" % (x, y), "-frames:v", "1", sys.argv[2]], check=True)
elif command == "film":
    x, y, width, height = screens_box()
    folder = sys.argv[2]
    seconds = sys.argv[3]
    with_sound = len(sys.argv) > 4 and sys.argv[4] == "sound"
    os.makedirs(folder, exist_ok=True)
    grab_screen = ["-f", "x11grab", "-draw_mouse", "0", "-framerate", "60",
                   "-video_size", "%dx%d" % (width, height), "-t", seconds, "-i", ":99+%d,%d" % (x, y)]
    if not with_sound:
        # Step 1: one picture per frame.
        subprocess.run(["ffmpeg", "-loglevel", "error", "-y"] + grab_screen + [folder + "/frame_%03d.png"], check=True)
    else:
        # Step 1a: film the picture and the sound into one file. Both keep the
        # computer's clock time (-copyts), which is what keeps them in step.
        movie = folder + "/film.mkv"
        grab_sound = ["-f", "pulse", "-fragment_size", "1024", "-t", seconds, "-i", "zachjake-test.monitor"]
        subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-copyts"] + grab_screen + grab_sound +
                       ["-c:v", "ffv1", "-c:a", "pcm_s16le", movie], check=True)
        # Step 1b: split it into one picture per frame and one sound file.
        subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-i", movie, "-map", "0:v",
                        "-fps_mode", "passthrough", folder + "/frame_%03d.png"], check=True)
        subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-i", movie, "-map", "0:a", folder + "/sound.wav"], check=True)
        # Step 1c: when did each one start? ffprobe prints the picture's start
        # time, then the sound's. Write down how much later the sound started.
        starts = subprocess.run(["ffprobe", "-loglevel", "error", "-show_entries", "stream=start_time",
                                 "-of", "csv=p=0", movie], check=True, capture_output=True, text=True).stdout.split()
        with open(folder + "/sound_start.txt", "w") as note:
            note.write("%.4f\n" % (float(starts[1]) - float(starts[0])))
        os.remove(movie)
    # Step 2: for each screen, all frames side by side, 6 to a row, read left to right.
    frame_count = len([name for name in os.listdir(folder) if name.startswith("frame_")])
    rows = (frame_count + 5) // 6
    for name, top_edge in (("top", 0), ("bottom", 192)):
        subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-i", folder + "/frame_%03d.png",
                        "-vf", "crop=256:192:0:%d,tile=6x%d:padding=2" % (top_edge, rows),
                        "-frames:v", "1", folder + "/" + name + ".png"], check=True)
    print("%d frames in %s" % (frame_count, folder))
elif command == "key":
    keycode = x11.XKeysymToKeycode(display, x11.XStringToKeysym(sys.argv[2].encode()))
    hold = float(sys.argv[3]) if len(sys.argv) > 3 else 0.08
    xtst.XTestFakeKeyEvent(display, keycode, 1, 0)
    x11.XFlush(display)
    time.sleep(hold)
    xtst.XTestFakeKeyEvent(display, keycode, 0, 0)
    x11.XFlush(display)
elif command == "hover":
    x, y, width, height = screens_box()
    xtst.XTestFakeMotionEvent(display, 0, x + 128, y + 192 + 96, 0)
    x11.XFlush(display)
elif command == "tap":
    x, y, width, height = screens_box()
    xtst.XTestFakeMotionEvent(display, 0, x + int(sys.argv[2]), y + 192 + int(sys.argv[3]), 0)
    xtst.XTestFakeButtonEvent(display, 1, 1, 0)
    x11.XFlush(display)
    time.sleep(0.12)
    xtst.XTestFakeButtonEvent(display, 1, 0, 0)
    x11.XFlush(display)
