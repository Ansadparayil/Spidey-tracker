# Radar-style compass housing

A rounded pocket-compass case for the Waveshare ESP32-S3-Touch-AMOLED-1.43 and a 1100 mAh battery. The front face is
54 mm across. The sides swell out to 68 mm around the battery, then curve back in. It is 25 mm deep.

USB-C points down. The knob on top has a hole for string or a key ring. Facing the screen, both buttons are on the
left: RST above the middle and BOOT below it.

| File | What it is |
|---|---|
| `shell.stl`, `tray.stl`, `cover.stl`, `knob.stl`, `bow.stl` | The parts to print, already turned the right way up. Sizes are in mm. The bow (the ring on top) is optional |
| `housing.blend` | The model, with a stand-in board and battery inside |
| `make_housing.py` | Builds everything above. The sizes to change are at the top |

## The battery

The bay fits the EEMB LP603449 (34.5 x 51 x 6.3 mm, 1100 mAh), with 0.8 mm spare for swelling.

- **Charging:** the board charges at 0.5 A (R23 = 360K on Waveshare's
  [schematic](https://files.waveshare.com/wiki/ESP32-S3-Touch-AMOLED-1.43/ESP32-S3-Touch-AMOLED-1.43-Schematic.pdf)),
  which is gentle for 1100 mAh.
- **Plug:** this battery has a 2.0 mm JST PH plug. The board needs a 1.25 mm one (MX1.25), so use an adapter cable or
  change the plug. Cut and join one wire at a time: the battery is always live.
- **Which wire is which:** red must go to the `+` printed next to the BAT socket. Check with a multimeter first.
- **There is no off switch.** The board runs whenever the battery is connected and charged.
- Never squeeze, bend or pierce the battery. Stop using it if it swells or gets hot.

## Print

- 0.2 mm layers or finer, 3 walls, no supports.
- Use PETG if you can: the button arms and bow need to bend, and PLA snaps more easily.
- Print the tray first. It is a quick way to check the screw holes and both buttons.
- To make the compass marks stand out, rub paint into them and wipe the surface clean.

## Put it together

You need 4 x M2x5 countersunk (flat head) screws, 3 x M2x16 pan head screws, and thin double-sided tape.

1. Push the knob out through the top of the shell from the inside. Its wide foot holds it in, so it needs no glue,
   but a small drop stops it rattling. Turn it so the hole runs left to right.
2. Without the battery, screw the board to the tray with the four M2x5 screws. The USB-C port goes at the tray's gap.
   Press RST and BOOT: both should click and spring back. Then take the board off again.
3. Pass the battery's plug through the small window in the tray and plug it into the board. The board is now live, so
   keep loose screws and tools off it.
4. Screw the board back on. The screw heads must sit just below the surface, because the battery lies on top of them.
5. Lower the board and tray into the shell, lining up the buttons and the USB-C opening. The tray rests on a step.
6. Tape the battery to the tray. Tuck the spare wire and any solder joins into the space beside it, never under it.
7. Fit the cover. Its two fingers slide in behind the buttons. It should close without force: if it does not,
   something is pinched, so open it and look.
8. Put in the three M2x16 screws from the back. They cut their own thread, so go gently and stop when snug.
9. Spring the bow's two pins into the knob's hole, or leave it off and use string or a key ring.

## If something does not fit

Change the number in `make_housing.py`, then run:

```bash
/Applications/Blender.app/Contents/MacOS/Blender -b -P housing/make_housing.py
```

| Problem | Change |
|---|---|
| Board is tight in the shell | Raise `GAP` by 0.1 |
| A button is always pressed | Raise `BUTTON_GAP` by 0.2 |
| A button does not click | Lower `BUTTON_GAP` by 0.2 |
| The buttons are too stiff | Lower `SPRING` to 1.0 |
| USB cable does not reach | Raise `USB_W` to suit your plug. `USB_H` cannot grow: the battery is right behind it |
| Different battery | Change `BATTERY`. For a wider or longer one, `CAVITY_R` must be more than half its corner-to-corner length, and `WIDEST` must stay 2.5 bigger than `CAVITY_R` |

The script checks the fit and prints `CHECK RESULT all good`, or lists what clashes. It overwrites the `.stl` files and
`housing.blend`, so save any hand edits to the model under another name.
