# Spidey-tracker

A pocket hero tracker for the **Waveshare ESP32-S3-Touch-AMOLED-1.43**, inspired by
the tracker screens in `reference/`. Scroll a night map of midtown Manhattan, tap a
badge to see the hero swoop in, and shake the board to make him dizzy.

The characters and badges come from the artwork in `assets/heros/` and `assets/logo/`. To try other
artwork, see [assets/custom](assets/custom/README.md).

![Simulator pictures: map, alert, tapped badge, dizzy](docs/screens.png)

| You do | It does |
|---|---|
| Drag or flick | Scrolls the map, with a soft stop at the edges |
| Tap a badge | Opens the hero animation with the place and time |
| Tap again, or wait | Closes it |
| Tap the name plate | Drops down a menu: **Background** (off = he drops in over the live map), **Balance** (keeps the picture upright as you turn it) and **Phone**. Remembered after power-off |
| Tap the alert card | Jumps to the new sighting |
| Tap the radar | Jumps to the newest sighting |
| Shake | A dizzy character picked at random, then a random visitor leans in from a random side with the weather and a tip (tap to send them away) |

Badges are red when fresh, then green, then grey. A yellow arrow on the rim points to
the newest sighting when it is off screen. Sightings are made up by the device: there is no live data behind them. The weather is real.

## Quick start

Try it on your Mac first, no board needed (`brew install sdl2` once; press **S** to shake, **W** to change the weather):

```bash
./sim/run.sh
```

Put it on the board (needs [PlatformIO](https://platformio.org), plugged in by USB-C):

```bash
pio run -t upload
```

New to this? [docs/BUILD_GUIDE.md](docs/BUILD_GUIDE.md) goes step by step and explains how it all works.

## Connect your phone

1. On the tracker, tap the name plate, then **PHONE**.
2. On your phone, join the Wi-Fi it shows, using the password on the screen.
3. The settings page may open by itself. If not, open `http://192.168.4.1` in your browser.
4. Enter your home Wi-Fi and wait for "Connected". Then search for your town and choose it.

From then on, join your home Wi-Fi and open `http://spidey.local`. The board only supports 2.4 GHz Wi-Fi.

**Good to know:** your Wi-Fi password is stored on the board, unencrypted. Anyone on your home Wi-Fi can open
the settings page, though it never shows the password. Your town's position (rounded to about 1 km) is sent to
[Open-Meteo](https://open-meteo.com), which supplies the weather. Its free service is for non-commercial use.

## 3D-printed case

A pocket-compass case to print, with room for a battery, is in [housing](housing/README.md).

## How the files connect

```
  assets/heros, logo or custom            src/app/city_midtown.h
        (pictures)                            (map data)
             |                                    |
   tools/make_sprites.py                  src/app/map_view.cpp
             |                             (draws and scrolls)
   src/generated/sprites.h                        |
             |                                    |
             +----------> src/app/app.cpp <-------+
                     (taps, sightings, scenes)
                                 |
                 +---------------+---------------+
                 |                               |
          src/main.cpp                    sim/sim_main.cpp
         (the real board)                (window on your Mac)
                 |
     +-----------+-----------+
     |                       |
src/board/display.cpp   src/board/sensors.cpp
   (AMOLED panel)        (touch and motion)
```

`src/main.cpp` also connects `src/board/phone.cpp` (Wi-Fi, weather fetch), which serves the page in
`src/board/phone_page.h`.

`src/app` never touches the hardware. It receives "finger here" or "shaken" and draws a
picture. That is why the same code runs on both the board and your Mac.

## What to edit

| I want to change... | Edit | Then |
|---|---|---|
| Text, hero name, timings, shake strength, scroll limits, brightness, rotation | `src/config.h` | upload |
| Where the hero can appear | `spots` in `src/app/city_midtown.h` | upload |
| Roads, parks, rivers, labels, start position | `src/app/city_midtown.h` | upload |
| Map colours | `COLOURS` in `src/app/map_view.cpp` | upload |
| Other colours | `namespace col` in `src/app/canvas.h` | upload |
| Name plate, radar, badges, alert card | `drawMap` and `drawHud` in `src/app/app.cpp` | upload |
| Scene backgrounds and captions | `drawPop` and `drawDizzy` in `src/app/app.cpp` | upload |
| Weather tips and what triggers them | `weatherAdvice` in `src/app/weather.h` | upload |
| The phone page | `src/board/phone_page.h` | upload |
| How Balance reacts | `src/app/balance.h` | upload |
| Switches in the drop-down menu | `Settings` in `src/app/app.h`, `MENU` in `src/app/app.cpp`, and the saving lines in `src/main.cpp` | upload |
| What a tap does | `App::tap` in `src/app/app.cpp` | upload |
| The hero, using your own art | files in `assets/custom/` | `python3 tools/make_sprites.py`, upload |
| Which sheet, poses or logo is used | `assets/sprites.json` | `python3 tools/make_sprites.py`, upload |
| Animation speed and loop point | `assets/sprites.json` | `make_sprites.py`, upload |
| How shaking is recognised | `src/app/shake.h` | upload |

Never edit `src/generated/sprites.h` by hand: `make_sprites.py` overwrites it.
The Python tools need Pillow: `pip3 install pillow`.

Before uploading, check that nothing broke:

```bash
./sim/run.sh --check
```

## Sprite sheets

The tap and shake characters are cut from the sheets in `assets/heros/` by `assets/sprites.json`:

```
"dizzy_iron": { "sheet": "heros/Iron-Spider Character Set.png", "cell": 48, "scale": 3,
                "frames": [[3,0],[4,0],[5,0],[4,0]], "fps": 7, "loop_from": 0 }
```

`frames` lists `[column, row]` on the sheet, counting from 0. To add a character to the shake:

1. Copy an entry in `assets/sprites.json` and give it a new name, such as `dizzy_extra`.
2. Run `python3 tools/make_sprites.py`.
3. Add `&SPRITE_DIZZY_EXTRA` to `DIZZY_CAST` at the top of `src/app/app.cpp`.

To add a **visitor**, copy any `visitor_...` entry in `assets/sprites.json`, give it a new name, set its
sheet and frames, and run `make_sprites.py`. Keep `"group": "visitors"`: that line is what puts it in
the random pick. No code changes are needed. `GWEN_CHANCE` in `src/config.h` sets how often the first
visitor in the list is chosen.

`PEEK_CHANCE` in `src/config.h` sets how often the visitor pops in after a shake (0 = never, 100 = always).

### Sprite credits

Kadokawa, GalacticGod, BB Entertainment, Mysterious Things, Jack Saintsworth, CallMeKerrigan,
Speculum Alloy, KerriganSaila, GreenZero, Whtdragon, Hiddenone, Random.

## Adding London later

1. Copy `src/app/city_midtown.h` to `src/app/city_london.h` and rename `namespace midtown` to `london`.
2. Replace the shapes. The Thames is easiest as the gap between a north-bank and a south-bank shape.
3. At the top of `src/app/map_view.cpp`, change the two lines under "Pick the city here".

A city can be any size of at least 233x233. A 560x560 map uses 306 KB of the board's 8 MB PSRAM.
A tool that builds these files from OpenStreetMap could come later: it would only need to
write this one kind of file. OpenStreetMap data requires the credit "© OpenStreetMap contributors".
