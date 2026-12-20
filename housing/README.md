# Radar-style housing

A white, round case for the Waveshare ESP32-S3-Touch-AMOLED-1.43. USB-C points down, the knob is on top, and
the BOOT button is on the left (facing the screen), just below the middle.

| File | What it is |
|---|---|
| `shell.stl`, `cover.stl`, `knob.stl` | The three parts to print, already turned the right way up for the printer. Sizes are in mm |
| `housing.blend` | The model, with a stand-in board inside |
| `make_housing.py` | Builds everything above. The sizes to change are at the top |

## Print

- 0.2 mm layers or finer, 3 walls, no supports.
- Use PETG for the cover if you can: the BOOT button is a thin springy tab, and PLA snaps more easily.
- Print the cover first. It is a quick way to check the screw holes and the button.

## Put it together

You need 4 x M2x8 and 2 x M2x5 pan head screws, and a drop of glue.

1. Glue the knob into the hole on top of the shell. Wipe away any glue inside.
2. Sit the board on the cover with the USB-C port at the gap in the cover's inner ring. Fix it with the four M2x8
   screws from the back. Stop as soon as they are snug.
3. Press the BOOT button. It should click, and spring back.
4. Slide the shell over the front, lining up the BOOT slot and the USB-C opening.
5. Put the two M2x5 screws in the sides. They cut their own thread, so go gently.

The small hole on the left, above the middle, is for pressing reset (RST) with a paper clip.

## If something does not fit

Change the number in `make_housing.py`, then run:

```bash
/Applications/Blender.app/Contents/MacOS/Blender -b -P housing/make_housing.py
```

| Problem | Change |
|---|---|
| Board is tight in the shell | Raise `GAP` by 0.1 |
| BOOT is always pressed | Raise `BOOT_GAP` by 0.2 |
| BOOT does not click | Lower `BOOT_GAP` by 0.2 |
| BOOT is too stiff | Lower `BOOT_SPRING` to 0.8 |
| USB cable does not reach | Raise `USB_W` and `USB_H` to suit your plug |
| More room inside, for example for a battery | Raise `SEAT`. The four back screws must get longer by the same amount |

This overwrites the `.stl` files and `housing.blend`, so save any hand edits to the model under another name.
