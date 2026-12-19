# Build guide: make it, understand it, explain it

## Part 1: Make it

**You need:** the Waveshare ESP32-S3-Touch-AMOLED-1.43, a USB-C *data* cable, and a computer
with [PlatformIO](https://platformio.org). No soldering: the screen, touch and motion sensors
are already on the board. These steps are for the plain **1.43**. The **1.43C** is a different board.

1. **Try the simulator.** Run `./sim/run.sh`. Drag the map, click a badge, press S.
2. **Plug in the board** and run `pio run -t upload`. This replaces whatever is on it now.
   If the upload cannot connect, hold **BOOT**, tap **RESET**, let go of BOOT, and try again.
3. **Read its messages** with `pio device monitor`. A healthy start includes:
   ```
   Display id 0x..: SH8601   (or CO5300)
   Touch: ok
   Motion: ok (id 0x05)
   ```
   It then prints its frames per second every 5 seconds. If you missed the start, tap RESET.
4. **Make it yours.** Change `HERO_NAME` in `src/config.h`, upload, and see it change.

### If something is wrong

| Problem | Try |
|---|---|
| Black screen | Read the monitor. "Out of memory" means PSRAM is off: check `memory_type = qio_opi` in `platformio.ini` |
| Picture is sideways | Set `SCREEN_ROTATION` to 90, 180 or 270. Touch turns with it |
| Picture is shifted, with a thin line at one edge | The chip was misread. Compare the display id with `columnOffset` in `src/board/display.cpp` |
| Shake is too hard or too easy | Change `SHAKE_G`: lower is more sensitive |
| Taps miss the badges | Raise `BADGE_HIT` |
| No USB port appears | Use a data cable, not a charge-only one |

## Part 2: How it works

### The big idea: a flip book
Many times a second the board repeats three steps: **read** the finger and motion, **update** the
tracker, **draw** a whole new picture. That is `loop()` in `src/main.cpp`.

### Chunky pixels on purpose
The screen is 466x466. We draw on a 233x233 canvas and show each pixel as a 2x2 block. It gives
the retro look, and there are four times fewer pixels to draw. The canvas takes 106 KB, small
enough for the chip's fast internal memory.

### Getting pixels to the glass
The panel is connected by **QSPI**: one clock wire and four data wires, so four bits move per
tick. At 40 million ticks a second, a full picture needs about 22 ms, so the limit is roughly
45 pictures a second. `display.cpp` sends it in stripes, preparing one while the last is sending.

### The map
The map is a list of shapes, not a photo. At power-on `map_view.cpp` paints them once into a big
grid with one number per pixel: 0 is water, 1 is land, and so on.

- **Filling a shape:** on each row, find where the outline crosses, then paint between each pair of crossings.
- **Streets:** draw parallel lines at an angle, but only where that district's land already is. They stop at the shore by themselves.
- **Scrolling:** nothing is redrawn. We copy a different 233x233 window from the grid.

### Soft scroll limits
The window may not leave the map. Pull past the edge and it moves only 35% as far as your finger,
then springs back, closing part of the gap each frame. A flick keeps its speed and loses 6% each
frame, so it glides to a stop.

### Tap or drag?
Both begin with a finger landing. If it moves more than 7 canvas pixels it is a drag. If it lifts
within 450 ms without moving that far, it is a tap. We then pick the nearest badge within reach,
because a fingertip is much bigger than a badge.

### Shake or knock?
The motion chip measures acceleration in **g**. We keep a slow average, which is gravity, and
subtract it to leave only your movement. One push could be a knock. Several strong pushes in
**opposite** directions within 0.9 seconds is a shake.

### Animation
The hero is a set of still frames. Most neighbouring pixels match, so we store "12 of colour 3"
instead of writing it 12 times. This is **run-length encoding**, and it shrinks the frames from
612 KB to 97 KB. The dizzy wobble slides each row sideways along a moving sine wave.

The circular wipe draws both pictures, then shows the scene inside a growing circle and the map outside it.

## Part 3: Explain it in 30 seconds

> "It's a tiny computer with a round touch screen. Many times a second it checks my finger and
> whether it's being shaken, then draws a new picture. The map is made from simple shapes, and
> scrolling just moves a window over it. Tap a badge and a flip-book animation plays. Shake it, and
> it notices the fast back-and-forth, so the hero gets dizzy."

## Part 4: Learn by changing things

Try these in the simulator, from easy to hard:

1. Make the map glide much longer (`FRICTION`).
2. Add a sighting at a place you choose (`spots`).
3. Repaint the river (`COLOURS`).
4. Give the hero a new pose in `tools/draw_hero.py`.
5. Make a double tap return to the start position (`App::tap`).
6. Draw a small city of your own in a new city file.

## Hardware notes

| Part | Chip | Pins |
|---|---|---|
| Display | SH8601 or CO5300, detected at start | CS 9, clock 10, data 11-14, reset 21, power 42 |
| Touch | FT3168, I2C address 0x38 | SDA 47, SCL 48 |
| Motion | QMI8658, I2C address 0x6B | same two wires |

Sources: [Waveshare's board page](https://docs.waveshare.com/ESP32-S3-Touch-AMOLED-1.43) and
[example code](https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-1.43).
