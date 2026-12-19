#!/bin/sh
# Builds and runs the simulator. Needs SDL2 once: brew install sdl2
set -e
here="$(cd "$(dirname "$0")" && pwd)"
mkdir -p "$here/build"
# Name the SDK's C++ headers directly: some Command Line Tools installs lose track of them.
sdk="$(xcrun --show-sdk-path)"
c++ -std=c++17 -isysroot "$sdk" -nostdinc++ -isystem "$sdk/usr/include/c++/v1" -O2 -Wall $SIM_FLAGS "$here/sim_main.cpp" "$here"/../src/app/*.cpp \
    $(sdl2-config --cflags --libs) -o "$here/build/tracker"
exec "$here/build/tracker" "$@"
