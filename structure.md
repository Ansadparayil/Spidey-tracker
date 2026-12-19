# Program Structure

Spidey-tracker is a C++ application for the Waveshare ESP32-S3-Touch-AMOLED-1.43.
The core tracker is hardware-independent, while separate adapters provide the real
board and a desktop simulator.

## Top-level layout

```text
Spidey-tracker/
├── src/                 Hardware entry point and application code
│   ├── app/             Hardware-independent tracker, map, drawing, and input logic
│   ├── board/           AMOLED display and touch/accelerometer hardware adapters
│   ├── generated/       Packed sprite data generated from artwork
│   ├── config.h         Text, timing, input, screen, and pin configuration
│   └── main.cpp         ESP32 setup and the hardware frame loop
├── sim/                 SDL desktop simulator and automated checks
├── assets/              Source artwork and sprite configuration
├── tools/               Artwork and sprite-generation scripts
├── reference/           Original/reference art used for the project
├── docs/                Build and project documentation
├── platformio.ini       ESP32 PlatformIO build configuration
└── README.md            Project overview and usage
```

## Runtime structure

```text
Hardware
  ├── src/board/display.cpp  -> initialize and update the AMOLED panel
  └── src/board/sensors.cpp  -> read touch and accelerometer input
                    |
                    v
src/main.cpp
  ├── creates App and ShakeDetector
  ├── allocates canvas and map memory
  ├── loads persistent settings
  └── repeats: read input -> App::frame() -> displayShow()
                    |
                    v
src/app/App
  ├── MAP mode: map, badges, HUD, radar, menu, and sightings
  ├── POP mode: hero pop-up scene
  └── DIZZY mode: shake animation and optional visitor
```

The board entry point is [src/main.cpp](src/main.cpp). It owns hardware setup and
calls `App::frame()` once per loop. It converts board input into an `Input` structure,
passes it to the hardware-independent application, and sends the resulting 233 x 233
canvas to the display.

The simulator uses the same `App` and `MapView` code. [sim/sim_main.cpp](sim/sim_main.cpp)
provides SDL windowing and mouse/keyboard input, plus `--check` and `--shots` test modes.

## Core application

### `src/app/app.*`

[src/app/app.h](src/app/app.h) and [src/app/app.cpp](src/app/app.cpp) contain the main
`App` state machine.

Its responsibilities include:

- Tracking touch-down, drag, flick, release, and tap events.
- Switching among `MAP`, `POP`, and `DIZZY` modes.
- Managing sightings and their freshness.
- Drawing the map, badges, alert card, radar, name plate, menu, and circle-wipe scenes.
- Opening pop-up or dizzy scenes and closing them after timing or touch input.
- Reading the `Settings` value and preserving it through the board adapter.

The application does not access Arduino APIs or board hardware directly.

### `src/app/map_view.*`

[src/app/map_view.h](src/app/map_view.h) and [src/app/map_view.cpp](src/app/map_view.cpp)
manage scrolling and the static map.

At startup, `MapView::begin()` draws the complete city into a single-byte-per-pixel
buffer. Each frame, `MapView::draw()` copies only the currently visible 233 x 233
window from that buffer. Dragging, flick speed, glide-to-location, and edge rubber-band
behavior are handled by this module.

### `src/app/city_midtown.h`

[src/app/city_midtown.h](src/app/city_midtown.h) contains the Midtown Manhattan data:

- Land and water polygons.
- Parks and roads.
- Map labels.
- Sighting locations.
- The starting map position.

The city is expressed as plain geometry and data, so `MapView` remains responsible for
painting it rather than embedding map coordinates in the rendering code.

### `src/app/canvas.*`

[src/app/canvas.h](src/app/canvas.h) and [src/app/canvas.cpp](src/app/canvas.cpp) provide
the 233 x 233 RGB565 drawing surface.

They implement basic primitives:

- Fill, rectangle, horizontal line, disc, ring, and line.
- A small 5 x 7 text font.
- Panel and HUD drawing helpers.
- Run-length-encoded sprite drawing.
- Horizontal row distortion for the dizzy animation.

### `src/app/sprite.h`

[src/app/sprite.h](src/app/sprite.h) defines the packed `Sprite` structure used by the
generated sprite header. A sprite stores dimensions, frames, timing, palette, frame
offsets, and run-length-encoded pixel data.

### `src/app/shake.h`

[src/app/shake.h](src/app/shake.h) implements shake detection from accelerometer
input. It tracks the baseline gravity direction and counts strong opposite-direction
swings within `SHAKE_WINDOW_MS`.

## Board adapters

### `src/board/display.*`

[src/board/display.cpp](src/board/display.cpp) detects either the SH8601 or CO5300
AMOLED controller, initializes the QSPI display, and streams 12-row stripes from the
application canvas.

The 233 x 233 canvas is scaled to 466 x 466 by writing each source pixel twice.
The module also supports hardware rotations and display brightness.

### `src/board/sensors.*`

[src/board/sensors.cpp](src/board/sensors.cpp) communicates with the FT3168 touch
controller and QMI8658 accelerometer over I2C.

It converts raw touch coordinates into canvas coordinates and applies the configured
screen rotation. It also converts accelerometer readings to units of gravity.

## Configuration

[src/config.h](src/config.h) centralizes user-adjustable constants:

- Hero names and scene text.
- Canvas size and screen rotation.
- Brightness and board pins.
- Drag, flick, tap, and scroll behavior.
- Sighting ages and alert timing.
- Scene durations and shake sensitivity.

Pin assignments and board-specific settings are also reflected in
[platformio.ini](platformio.ini).

## Artwork and generated code

[assets/sprites.json](assets/sprites.json) lists the named sprites used by the program.
It identifies source images or sprite-sheet frames, scale, frame order, speed, and size.

[tools/make_sprites.py](tools/make_sprites.py) reads that configuration and writes
[src/generated/sprites.h](src/generated/sprites.h). The generated header contains:

- RGB565 palettes.
- Frame offsets.
- Run-length-encoded RLE data.
- `Sprite` constants such as `SPRITE_BADGE_FRESH` and `SPRITE_POP`.

The application includes this generated header and never reads source artwork at runtime.

The artwork source folders are:

- `assets/heros/` for character and visitor sprite sheets.
- `assets/logo/` for badge artwork.
- `assets/custom/` for optional replacement artwork.

`tools/draw_hero.py` is used to prepare or draw custom hero assets.

## Frame flow

Each frame follows this path:

1. The ESP32 or simulator supplies an `Input`.
2. `App::frame()` updates timing, sightings, touch state, map movement, and scene state.
3. `App` draws into `Canvas view`.
4. Map and sprite buffers are redrawn or composed into the canvas.
5. The board adapter doubles and transfers the canvas to the AMOLED.

On the board, [src/main.cpp](src/main.cpp) performs this loop continuously and optionally
persists menu settings with ESP32 `Preferences`.
