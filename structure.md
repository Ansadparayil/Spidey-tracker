# Program Structure and Running the Application

Spidey-tracker is a C++/Arduino application for the Waveshare ESP32-S3-Touch-AMOLED-1.43.
The tracker logic is mostly hardware-independent. It is shared by the real board build
and the SDL desktop simulator.

## System overview

```text
                         Source/build data
assets/ + assets/sprites.json
        |
        | tools/make_sprites.py
        v
src/generated/sprites.h
        |
        v
src/app/  <---- shared core ---->  src/main.cpp
   |                                  |
   | App::frame()                     | Arduino hardware loop
   v                                  v
sim/sim_main.cpp               src/board/*
SDL desktop window              display + sensors + phone/Wi-Fi
```

## Top-level layout

```text
Spidey-tracker/
├── src/
│   ├── main.cpp              ESP32 setup and the main loop
│   ├── config.h              Text, timing, input, screen, weather, and pin constants
│   ├── app/                  Hardware-independent application logic
│   ├── board/                Board/display, sensor, and phone/Wi-Fi adapters
│   └── generated/sprites.h   Generated, packed sprite data
├── sim/
│   ├── sim_main.cpp          SDL host and test runner
│   └── run.sh                Builds and runs the simulator
├── assets/
│   ├── sprites.json          Sprite source, frame, speed, and visitor configuration
│   ├── heros/                Character sprite sheets
│   ├── logo/                 Badge artwork
│   ├── hero/                 Custom generated hero frames
│   └── custom/               Optional replacement artwork
├── tools/
│   ├── make_sprites.py       Packs artwork into the C++ sprite header
│   └── draw_hero.py          Generates built-in hero PNG frames
├── reference/                Reference art
├── docs/                     Build and documentation assets
├── platformio.ini            ESP32 build target
└── README.md                 User and editing overview
```

## Application entry and frame loop

[src/main.cpp](src/main.cpp) is the ESP32 entry point.

### `setup()`

1. Starts serial output.
2. Initializes the AMOLED display.
3. Initializes touch and accelerometer sensors.
4. Seeds random sightings and scene choices.
5. Allocates the 233 x 233 primary canvas, spare canvas, and map buffer.
   Fast internal RAM is used for the primary canvas where possible; the map uses PSRAM.
6. Restores `BACKGROUND`, `BALANCE`, and `FAHRENHEIT` settings from ESP32 `Preferences`.
7. Draws the first frame and starts the phone/Wi-Fi task.

### `loop()`

Every board iteration does the following:

1. `phoneSync(app)` exchanges settings and weather with the network task.
2. Reads accelerometer data.
3. Updates the shake detector and balance angle.
4. Reads the FT3168 touch controller.
5. Converts a physical screen tap back into canvas coordinates when balance mode turns the picture.
6. Calls `app.frame(Input, now)`.
7. Persists changed settings.
8. Sends `app.view.px` to the AMOLED through `displayShow()`.

The board is a frame renderer around a hardware-independent state machine:

```text
board sensors
  -> Input { down, x, y, shake }
  -> App::frame
  -> 233x233 RGB565 canvas
  -> display adapter
  -> 466x466 AMOLED panel
```

## Core application modules

### `src/app/app.*`

[src/app/app.h](src/app/app.h) and [src/app/app.cpp](src/app/app.cpp) contain the main
`App` state machine.

Modes are:

- `MAP`: scrolling city, sightings, badges, radar, alert card, name plate, and menu.
- `POP`: the hero swoops or drops into the selected sighting.
- `DIZZY`: the shake scene.
- `PHONE`: Wi-Fi, setup, and connection instructions.

`App::frame()` also:

- Updates new sightings.
- Processes drag, flick, release, and tap input.
- Stores the active place and sighting age.
- Runs map movement and scene timing.
- Chooses random dizzy characters and visitors.
- Draws the circle-wipe transition between scenes.
- Displays visitor/weather cards.

The application never directly calls Arduino, I2C, SPI, SDL, or Wi-Fi APIs.

### `src/app/map_view.*`

[src/app/map_view.h](src/app/map_view.h) and [src/app/map_view.cpp](src/app/map_view.cpp)
pre-render the city once at startup.

The city buffer stores one ground type per 560 x 560 map pixel. `MapView::draw()` copies
a visible 233 x 233 window. `drag()`, `release()`, `step()`, and `centreOn()` implement
dragging, flicks, edge spring-back, and radar/alert gliding.

### `src/app/city_midtown.h`

[src/app/city_midtown.h](src/app/city_midtown.h) contains the map data:

- Manhattan and water polygons.
- Parks, roads, tunnels, bridges, and labels.
- Sighting locations.
- Start position.
- City dimensions.

To change the city, edit this file or copy it and change the city include in
[src/app/map_view.cpp](src/app/map_view.cpp).

### `src/app/canvas.*`

[src/app/canvas.h](src/app/canvas.h) and [src/app/canvas.cpp](src/app/canvas.cpp)
implement the RGB565 drawing surface.

They provide:

- Fill, line, rectangle, panel, disc, ring, and text primitives.
- The 5 x 7 bitmap font.
- Normal and rotated sprite rendering.
- Run-length-decoded sprite rendering.
- The dizzy row-wave effect.

### Supporting application modules

- [src/app/shake.h](src/app/shake.h): recognizes opposite-direction swings as a shake.
- [src/app/balance.h](src/app/balance.h): estimates how much to rotate the whole picture.
- [src/app/weather.h](src/app/weather.h): weather values and rule-based advice text.
- [src/app/sprite.h](src/app/sprite.h): in-memory sprite data structure.
- [src/app/map_types.h](src/app/map_types.h): city, spot, road, label, and area types.

## Board adapters

### Display

[src/board/display.cpp](src/board/display.cpp) detects the SH8601 or CO5300 controller,
initializes QSPI, doubles 233 x 233 pixels to 466 x 466, and sends them in stripes.

[src/board/display.h](src/board/display.h) also exposes:

- `displayTurn()` for Balance mode.
- `displayToCanvas()` to translate rotated physical touches back into app coordinates.
- `displayBrightness()` for screen brightness.

### Sensors

[src/board/sensors.cpp](src/board/sensors.cpp) reads:

- FT3168 touch coordinates over I2C.
- QMI8658 accelerometer values over I2C.

It applies `SCREEN_ROTATION` and returns canvas-space coordinates.

### Phone and weather

[src/board/phone.cpp](src/board/phone.cpp) runs Wi-Fi, web-server, settings, geocoding,
and weather work in an ESP32 FreeRTOS task on a separate core.

It uses:

- A setup access point named `SETUP_WIFI`.
- `192.168.4.1` for first-time setup.
- `http://spidey.local` or the board IP after joining a home network.
- Open-Meteo geocoding and weather endpoints.
- A mutex and shared structures for safe communication with `App`.

The HTML/CSS/JavaScript UI is in [src/board/phone_page.h](src/board/phone_page.h).

## Configuration

[src/config.h](src/config.h) is the first place to change behavior:

| Area | Examples |
|---|---|
| Text | `HERO_NAME`, `POP_TITLE`, `DIZZY_TITLE` |
| Screen | `CANVAS`, `SCREEN_ROTATION`, `BRIGHTNESS` |
| Map input | `TAP_SLOP`, `TAP_TIME_MS`, `BADGE_HIT`, `FRICTION` |
| Sightings | `NEW_SIGHTING_MS`, `FRESH_MS`, `RECENT_MS`, `ALERT_MS` |
| Scenes | `POP_MS`, `DIZZY_MS`, `PEEK_CHANCE`, `WEATHER_MS` |
| Shake | `SHAKE_G`, `SHAKE_SWINGS`, `SHAKE_WINDOW_MS` |
| Phone | `DEVICE_NAME`, `SETUP_WIFI`, `WEATHER_EVERY_MS` |
| Hardware | LCD and I2C pins |

Other commonly edited code locations are listed in [README.md](README.md).

## How to update the menu

The menu is driven by two pieces in [src/app/app.cpp](src/app/app.cpp) and
[src/app/app.h](src/app/app.h).

### Add or remove a switch

1. Add or remove a `bool` field in `Settings` in [src/app/app.h](src/app/app.h).
2. Add or remove its label and member pointer in `MENU` in [src/app/app.cpp](src/app/app.cpp).
3. Load and save it in [src/main.cpp](src/main.cpp), then add it to
   `Settings::operator!=()` for persistent change detection.
4. If it should be available from the phone page, add the field to the phone API in
   [src/board/phone.cpp](src/board/phone.cpp) and the control in
   [src/board/phone_page.h](src/board/phone_page.h).

Minimal switch example:

```cpp
// src/app/app.h
struct Settings {
  bool background = true;
  bool balance = false;
  bool fahrenheit = false;
  bool mySwitch = false;
};

// src/app/app.cpp
static const MenuItem MENU[] = {
  {"BACKGROUND", &Settings::background},
  {"MY SWITCH", &Settings::mySwitch},
};
```

For a menu line that opens another screen instead of toggling a value, set its
`value` pointer to `nullptr`. The `PHONE` entry uses this pattern.

### Menu behavior

Tap the name plate to open or close the drop-down menu. `App::tapMenu()` calculates
which row was tapped and either:

- Toggles `Settings` for a switch, or
- Opens `Mode::PHONE` for a `nullptr` menu item.

The menu is drawn in `App::drawMenu()`. Its row height and panel height are calculated
from `MENU_ITEMS`, `MENU_ROW`, and `MENU_H`.

### Persistent settings

The board stores settings in the ESP32 `Preferences` namespace `tracker`. On startup,
[src/main.cpp](src/main.cpp) loads each value. When `App.settings` differs from
the previous frame, each changed value is written again.

The simulator does not persist the menu; settings reset when it starts.

## Artwork and sprite generation

[assets/sprites.json](assets/sprites.json) lists sprites and their source frames.

[tools/make_sprites.py](tools/make_sprites.py) reads it and generates
[src/generated/sprites.h](src/generated/sprites.h). Generated data includes:

- RGB565 palettes.
- Frame offsets.
- Run-length-encoded pixels.
- `Sprite` constants.
- Random visitor arrays for entries with `"group": "visitors"`.

Do not edit `src/generated/sprites.h` directly.

To add or update artwork:

```bash
python3 tools/draw_hero.py       # optional: regenerate built-in hero frames
python3 tools/make_sprites.py    # pack all configured art
./sim/run.sh --check             # verify behavior
pio run -t upload                # upload to the board
```

To add a visitor, copy a `visitor_*` entry in [assets/sprites.json](assets/sprites.json),
give it a unique name, set its sheet and frames, and keep `"group": "visitors"`.
The generator automatically adds it to `VISITORS[]`.

To add a dizzy character, add its entry to `assets/sprites.json`, regenerate the sprite
header, and add `&SPRITE_<NAME>` to `DIZZY_CAST` in [src/app/app.cpp](src/app/app.cpp).

## How to run

### Desktop simulator

Install SDL2 on macOS once:

```bash
brew install sdl2
```

Run the interactive simulator:

```bash
./sim/run.sh
```

- Mouse: drag, flick, tap, and tap badges/menu rows.
- `S`: trigger a shake.
- `W`: cycle the simulator's made-up weather.
- `Esc`: close the window.

Run headless checks:

```bash
./sim/run.sh --check
```

Capture every planned simulator screen to a folder:

```bash
./sim/run.sh --shots /tmp/spidey-shots
```

The simulator compiles [sim/sim_main.cpp](sim/sim_main.cpp) together with all
[src/app/*.cpp](src/app) files. It uses the real `App`, `MapView`, drawing, and shake code;
only board hardware is replaced with SDL.

### Build and upload to the board

Install PlatformIO, connect the board with a USB-C data cable, then run:

```bash
pio run -t upload
pio device monitor
```

The build environment is [platformio.ini](platformio.ini). It uses:

- ESP32 Arduino framework.
- ESP32-S3 DevKit configuration.
- Octal PSRAM.
- 16 MB flash.
- 115200 baud serial monitoring.

The board can update settings locally through the drop-down menu or remotely through
the phone page.

## On-device menu and phone setup

1. Tap the name plate.
2. Choose `BACKGROUND`, `BALANCE`, or `PHONE`.
3. `BACKGROUND` controls whether the hero scene has a moon/skyline behind it.
4. `BALANCE` keeps the displayed picture upright as the board rotates.
5. `PHONE` shows setup instructions or the connected device address.

To connect Wi-Fi:

1. Open `PHONE` while disconnected.
2. Join the shown setup Wi-Fi and enter its password.
3. Open `192.168.4.1` or use the captive page.
4. Join a 2.4 GHz home Wi-Fi and choose a town.
5. On the same home network, open `http://spidey.local`.
