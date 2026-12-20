#!/bin/bash
# Makes a small fake SD card folder (test-sd/) for trying the menu in melonDS.
# Nothing in it is a real game: one tiny free homebrew app built from the
# devkitPro examples, and empty files with made-up names for the other systems.
#
# Run from the project folder, after building zachjake.nds:
#   tools/make_test_sd.sh
set -e

SD=test-sd
SCRATCH=build/test-app

# Step 1: start from an empty folder every time.
rm -rf "$SD" "$SCRATCH"
mkdir -p "$SD/zachjake" "$SD/nds" "$SCRATCH"
mkdir -p "$SD/roms/nds" "$SD/roms/gba" "$SD/roms/snes" "$SD/roms/nes"
mkdir -p "$SD/roms/gb" "$SD/roms/gen" "$SD/roms/sms" "$SD/roms/pce"

# Step 2: the menu itself has to sit at zachjake/zachjake.nds.
cp zachjake.nds "$SD/zachjake/zachjake.nds"

# Step 3: build the "hello world" example that ships with the toolchain.
# It is a real, free homebrew app, so the menu has something it can launch.
docker run --rm -u "$(id -u):$(id -g)" -v "$PWD/$SCRATCH":/out devkitpro/devkitarm \
	bash -c "cp -r /opt/devkitpro/examples/nds/hello_world /tmp/hello && make -C /tmp/hello >/dev/null 2>&1 && cp /tmp/hello/hello.nds /out/hello_world.nds"

# Step 4: copy that app in under a few names so the DS tab has several entries.
cp "$SCRATCH/hello_world.nds" "$SD/nds/Hello World.nds"
cp "$SCRATCH/hello_world.nds" "$SD/nds/Test App Two.nds"
cp "$SCRATCH/hello_world.nds" "$SD/roms/nds/Test App Three.nds"

# Step 5: empty files with made-up names, one or two for each other system.
touch "$SD/roms/gba/Otter Kart Advance.gba"
touch "$SD/roms/gba/Moon Garden.gba"
touch "$SD/roms/snes/Castle of Socks.sfc"
touch "$SD/roms/snes/Turbo Snail.smc"
touch "$SD/roms/nes/Brick Buddies.nes"
touch "$SD/roms/gb/Pocket Pond.gb"
touch "$SD/roms/gb/Pocket Pond Color.gbc"
touch "$SD/roms/gen/Hedge Maze Dash.gen"
touch "$SD/roms/sms/Kite Quest.sms"
touch "$SD/roms/sms/Kite Quest Mini.gg"
touch "$SD/roms/pce/Star Noodle.pce"

echo "Made $SD:"
find "$SD" -type f | sort
